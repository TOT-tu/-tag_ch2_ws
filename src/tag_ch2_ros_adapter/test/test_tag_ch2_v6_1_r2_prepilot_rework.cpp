#include "tag_ch2_ros_adapter/tag_ch2_decision_ros_bridge.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_planner_action_executor.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_query_configuration.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_real_decision_oracle.hpp"

#include <atomic>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <future>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>
#include <rclcpp/rclcpp.hpp>
#include <rosgraph_msgs/msg/clock.hpp>

#include "frontier_exploration_ros2/frontier_candidate_export_ros.hpp"
#include "frontier_exploration_ros2/frontier_explorer_core.hpp"
#include "frontier_exploration_ros2/frontier_selection_policy.hpp"

namespace tag_ch2::ros_adapter
{
std::function<void(std::size_t)> tag_ch2_test_before_currency_observation()
{
  return {};
}
std::function<void()> tag_ch2_test_before_initial_freeze()
{
  return {};
}
std::function<void(const std::shared_ptr<MapSnapshotStore> &)>
tag_ch2_test_before_initial_currency_observation()
{
  return {};
}
std::shared_ptr<rclcpp::Node> tag_ch2_test_make_online_decision_node(
  const rclcpp::NodeOptions & options);
void tag_ch2_test_set_planner_transport_factory(
  std::function<std::shared_ptr<PlannerActionTransport>()> factory);
void tag_ch2_test_set_before_finalize_publish(
  std::function<bool(std::uint64_t)> hook);
}  // namespace tag_ch2::ros_adapter

namespace
{
using namespace std::chrono_literals;
using namespace tag_ch2;
using namespace tag_ch2::ros_adapter;
using BatchMsg = frontier_exploration_ros2::msg::TagCh2FrontierBatch;
using CancelMsg = frontier_exploration_ros2::msg::TagCh2DecisionCancel;
using RequestMsg = frontier_exploration_ros2::msg::TagCh2DecisionRequest;
using ResultMsg = frontier_exploration_ros2::msg::TagCh2DecisionResult;

const std::string kRevision(40, 'b');
constexpr std::int64_t kSec = 1000000000LL;

nav_msgs::msg::OccupancyGrid make_occ(
  std::uint32_t w = 200U, std::uint32_t h = 200U, double res = 0.05,
  double ox = 0.0, double oy = 0.0, std::int8_t first = 0, const std::string & frame = "map")
{
  nav_msgs::msg::OccupancyGrid msg;
  msg.header.frame_id = frame;
  msg.header.stamp.sec = 10;
  msg.info.width = w;
  msg.info.height = h;
  msg.info.resolution = static_cast<float>(res);
  msg.info.origin.position.x = ox;
  msg.info.origin.position.y = oy;
  msg.info.origin.orientation.w = 1.0;
  msg.data.assign(static_cast<std::size_t>(w) * h, 0);
  msg.data.front() = first;
  return msg;
}

nav2_msgs::msg::Costmap make_cost(
  std::uint32_t w = 200U, std::uint32_t h = 200U, double res = 0.05,
  double ox = 0.0, double oy = 0.0, std::uint8_t first = 0U, const std::string & frame = "map")
{
  nav2_msgs::msg::Costmap msg;
  msg.header.frame_id = frame;
  msg.header.stamp.sec = 10;
  msg.metadata.size_x = w;
  msg.metadata.size_y = h;
  msg.metadata.resolution = static_cast<float>(res);
  msg.metadata.origin.position.x = ox;
  msg.metadata.origin.position.y = oy;
  msg.metadata.origin.orientation.w = 1.0;
  msg.data.assign(static_cast<std::size_t>(w) * h, 0U);
  msg.data.front() = first;
  return msg;
}

BatchMsg make_batch(std::size_t m = 2U, std::uint64_t batch_id = 1U, double offset_x = 0.0)
{
  BatchMsg b;
  b.header.frame_id = "map";
  b.header.stamp.sec = 10;
  b.schema_version = 2U;
  b.source_revision = kRevision;
  b.source_kind = "MAIN_FRONTIER_EXPLORER_POST_SUPPRESSION";
  b.session_id = "r2-rework-session";
  b.batch_id = batch_id;
  b.event_type = BatchMsg::EVENT_NORMAL_SELECTION;
  b.outcome = BatchMsg::OUTCOME_CANDIDATES_AVAILABLE;
  b.suppression_filter_executed = true;
  b.suppression_enabled = true;
  b.suppression_runtime_active = true;
  b.candidates_before_suppression = static_cast<std::uint32_t>(m);
  b.candidates_after_suppression = static_cast<std::uint32_t>(m);
  b.map_generation = 1U;
  b.decision_map_generation = 2U;
  b.costmap_generation = 3U;
  b.local_costmap_generation = 4U;
  b.robot_pose.position.x = 1.5;
  b.robot_pose.position.y = 1.5;
  b.robot_pose.orientation.w = 1.0;
  b.robot_pose_stamp.sec = 10;
  b.robot_pose_source = "test";
  b.parameters.schema_version = 1U;
  b.parameters.global_frame = "map";
  b.parameters.robot_base_frame = "base_footprint";
  b.parameters.fingerprint_fnv1a64 = formal_candidate_parameter_fingerprint(b.parameters);
  for (std::size_t i = 0U; i < m; ++i) {
    frontier_exploration_ros2::msg::TagCh2FrontierCandidate c;
    c.source_index = static_cast<std::uint32_t>(i);
    c.pre_suppression_source_index = static_cast<std::uint32_t>(i);
    c.centroid.x = 3.0 + offset_x + 1.2 * static_cast<double>(i);
    c.centroid.y = 2.0 + 0.5 * static_cast<double>(i % 2U);
    c.center_point = c.centroid;
    c.has_goal_point = true;
    c.goal_point = c.centroid;
    c.size = static_cast<std::int32_t>(5U + i);
    b.candidates.push_back(c);
  }
  return b;
}

PlannerConfigurationIdentity make_planner()
{
  return {"/compute_path_to_pose", "GridBased", true, "cfg-r2", "test", 1U};
}

RequestMsg make_request(const BatchMsg & batch, std::uint64_t dec_id)
{
  RequestMsg req;
  req.session_id = batch.session_id;
  req.decision_id = dec_id;
  req.batch_id = batch.batch_id;
  req.source_revision = batch.source_revision;
  req.robot_pose = batch.robot_pose;
  req.batch = batch;
  req.candidates = batch.candidates;
  req.parameter_fingerprint = batch.parameters.fingerprint_fnv1a64;
  req.request_mode = RequestMsg::REQUEST_MODE_REFINEMENT;
  for (const auto & c : batch.candidates) {
    req.source_indices.push_back(c.source_index);
  }
  return req;
}

struct BundleSetup
{
  std::shared_ptr<MapSnapshotStore> maps{std::make_shared<MapSnapshotStore>(FreshnessPolicy{})};
  std::shared_ptr<FrontierBatchStore> candidates;
  std::optional<RosFrozenDecisionBundle> bundle;
  BatchMsg batch;

  explicit BundleSetup(
    std::size_t m, std::uint64_t batch_id, std::uint64_t dec_id,
    FastCorridorWorkspace * ws_ptr = nullptr)
  {
    FastCorridorWorkspace local_ws;
    FastCorridorWorkspace * ws = ws_ptr ? ws_ptr : &local_ws;
    FrontierBatchAdapterConfig fc;
    fc.accepted_source_revisions = {kRevision};
    candidates = std::make_shared<FrontierBatchStore>(fc);
    maps->receive_occupancy(make_occ(), 10 * kSec, std::chrono::steady_clock::now());
    maps->receive_cost(make_cost(), 10 * kSec, std::chrono::steady_clock::now());
    const auto cap = maps->capture(10 * kSec);
    assert(cap.snapshot != nullptr);
    batch = make_batch(m, batch_id);
    const auto adapted = candidates->receive(batch);
    assert(adapted.batch != nullptr);
    const auto frozen_cfg = make_frozen_query_configuration(QueryConfigurationValues{});
    JointSnapshotBuildRequest jreq;
    jreq.joint_snapshot_id = batch_id;
    jreq.candidate_pool_snapshot_id = batch_id;
    jreq.maps = cap.snapshot;
    jreq.batch = adapted.batch;
    jreq.required_source_revision = kRevision;
    jreq.max_candidates = m;
    jreq.unified_cost = frozen_cfg.unified_cost;
    jreq.risk_configuration = frozen_cfg.risk_configuration;
    jreq.local_parameter_version = 1U;
    jreq.map_evidence.claimed_status = SourceAssociationStatus::NOT_VERIFIED;
    const auto built = build_joint_decision_snapshot(jreq, *ws);
    assert(built.snapshot != nullptr);
    RosFrozenDecisionRequest freq;
    freq.joint_snapshot = built.snapshot;
    freq.run_id = 1U;
    freq.decision_id = dec_id;
    freq.freeze_id = batch_id;
    freq.planning_horizon = 8U;
    freq.planner = make_planner();
    freq.frozen_at = std::chrono::steady_clock::now();
    const auto built_bundle = build_ros_frozen_decision_bundle(freq);
    assert(built_bundle.bundle.has_value());
    bundle = *built_bundle.bundle;
  }
};

class R2ControlledTransport final : public PlannerActionTransport
{
public:
  enum class Mode
  {
    NORMAL_SUCCESS,
    LATE_SERVER_READY,
    INFLIGHT_CANCEL_CONFIRMED,
    INFLIGHT_CANCEL_NO_TERMINAL
  };

  Mode mode{Mode::NORMAL_SUCCESS};
  std::atomic<bool> ready{true};
  std::atomic<std::size_t> server_checks{0U};
  std::atomic<std::size_t> sent_count{0U};
  std::atomic<std::size_t> cancel_count{0U};
  std::function<void(std::size_t, std::uint64_t)> on_after_send;
  std::function<double(const PlannerQueryRequest &)> custom_length_fn;
  std::vector<std::pair<Point2d, Point2d>> sent_endpoints;
  std::mutex mu;
  std::optional<std::pair<std::uint64_t, ResultCallback>> held_result;

  static PlannerExecutionResult make_ok_result(
    const std::shared_ptr<const PlannerQueryRequest> & req, double desired_length)
  {
    PlannerExecutionResult ok;
    ok.status = PlannerExecutionStatus::SUCCESS;
    ok.raw_action_terminal = "SUCCEEDED";
    ok.planner_error_code = 0;
    ok.path_frame_id = req->start.frame_id;
    const Point2d & a = req->start.position;
    const Point2d & b = req->goal.position;
    const double dx = b.x - a.x;
    const double dy = b.y - a.y;
    const double chord = std::hypot(dx, dy);
    if (desired_length <= chord + 1.0e-6 || chord <= 1.0e-9) {
      ok.path = {a, b};
    } else {
      const double h = 0.5 * std::sqrt(desired_length * desired_length - chord * chord);
      const double nx = -dy / chord;
      const double ny = dx / chord;
      ok.path = {a, Point2d{0.5 * (a.x + b.x) + h * nx, 0.5 * (a.y + b.y) + h * ny}, b};
    }
    return ok;
  }

  bool server_ready() const override
  {
    const_cast<std::atomic<std::size_t> &>(server_checks).fetch_add(1U);
    return ready.load();
  }

  void send_goal(
    std::shared_ptr<const PlannerQueryRequest> req, std::uint64_t qid,
    GoalResponseCallback goal_cb, ResultCallback res_cb) override
  {
    const auto idx = sent_count.fetch_add(1U) + 1U;
    {
      std::lock_guard<std::mutex> lock(mu);
      sent_endpoints.emplace_back(req->start.position, req->goal.position);
    }
    goal_cb(true);
    if (mode == Mode::INFLIGHT_CANCEL_CONFIRMED || mode == Mode::INFLIGHT_CANCEL_NO_TERMINAL) {
      std::lock_guard<std::mutex> lock(mu);
      held_result = std::make_pair(qid, std::move(res_cb));
      return;
    }
    const double len = custom_length_fn ? custom_length_fn(*req) : 4.0;
    res_cb(make_ok_result(req, len));
    if (on_after_send) {on_after_send(idx, qid);}
  }

  void cancel_goal(std::uint64_t qid, CancelResponseCallback cancel_cb) override
  {
    cancel_count.fetch_add(1U);
    cancel_cb(true);
    if (mode == Mode::INFLIGHT_CANCEL_CONFIRMED) {
      std::optional<std::pair<std::uint64_t, ResultCallback>> cb;
      {
        std::lock_guard<std::mutex> lock(mu);
        cb.swap(held_result);
      }
      if (cb && cb->first == qid) {
        PlannerExecutionResult canceled;
        canceled.status = PlannerExecutionStatus::CANCELED;
        canceled.raw_action_terminal = "CANCELED";
        cb->second(canceled);
      }
    }
  }
};

void test_r04_oracle_executor_controllable_clock()
{
  const auto base_t = std::chrono::steady_clock::now() + 20ms;

  // Case 1A: Enqueued before deadline, server becomes ready AFTER deadline -> 0 sent, 0 budget, CLEAN
  {
    BundleSetup setup(2U, 10U, 10U);
    auto tr = std::make_shared<R2ControlledTransport>();
    tr->mode = R2ControlledTransport::Mode::LATE_SERVER_READY;
    tr->ready.store(false);
    auto counter = std::make_shared<std::atomic<std::size_t>>(0U);
    std::atomic<std::int64_t> fake_ns{
      std::chrono::duration_cast<std::chrono::nanoseconds>(base_t.time_since_epoch()).count()};
    const auto deadline = base_t + 50ms;

    RealRosDecisionOracleConfig cfg;
    cfg.maps = setup.maps;
    cfg.candidates = setup.candidates;
    cfg.initial_bundle = *setup.bundle;
    cfg.current_planner = make_planner();
    cfg.current_local_parameter_version = 1U;
    cfg.transport_action_name = "/compute_path_to_pose";
    cfg.transport = tr;
    cfg.required_source_revision = kRevision;
    cfg.max_candidates = 2U;
    cfg.max_candidate_map_time_delta_ns = 100LL * kSec;
    cfg.executor_config.server_wait_seconds = 1.0;
    cfg.executor_config.query_seconds = 1.0;
    cfg.executor_config.cleanup_seconds = 0.05;
    cfg.executor_config.submission_counter = counter;
    cfg.executor_config.submission_limit = 20U;
    cfg.query_wait_timeout = 2s;
    cfg.cleanup_wait_timeout = 200ms;
    cfg.decision_deadline = deadline;
    cfg.cost_admission.decision_deadline = deadline;
    cfg.rolling_planner_matrix_enabled = true;
    cfg.full_plancost_rolling_decision_enabled = true;
    cfg.full_plancost_independent_enabled = true;
    cfg.cost_admission.rolling_planner_matrix_enabled = true;
    cfg.clock_now = [&]() {return SteadyTimePoint(std::chrono::nanoseconds(fake_ns.load()));};

    RealRosDecisionOracle oracle(cfg);
    DecisionCycleConfig dc;
    dc.query_selection_policy = QuerySelectionPolicy::FULL_PLANCOST_DA_DIRECTION_V1;
    dc.full_plancost_rolling_decision = true;
    dc.horizon = 8U;
    dc.decision_deadline = deadline;
    std::promise<DecisionResult> promise;
    auto fut = promise.get_future();
    std::thread worker([&]() {
      promise.set_value(run_full_plancost_rolling_decision(oracle, dc, 10U));
    });
    bool bumped_past_deadline = false;
    while (fut.wait_for(2ms) != std::future_status::ready) {
      if (!bumped_past_deadline && tr->server_checks.load() >= 1U) {
        // Now past deadline AND server becomes ready at the same moment!
        fake_ns.store(std::chrono::duration_cast<std::chrono::nanoseconds>(
          (deadline + 10ms).time_since_epoch()).count());
        tr->ready.store(true);
        bumped_past_deadline = true;
      }
      oracle.ros_tick(SteadyTimePoint(std::chrono::nanoseconds(fake_ns.load())));
    }
    const auto res = fut.get();
    assert(bumped_past_deadline);
    assert(tr->sent_count.load() == 0U);
    assert(counter->load() == 0U);
    assert(res.submitted_q == 0U);
    assert(res.not_submitted_query_count >= 1U);
    assert(res.full_plancost_status == FullPlancostDecisionStatus::PLANNER_TEMPORARY_FAILURE);
    assert(oracle.confirm_cleanup(deadline + 20ms));
    oracle.ros_shutdown();
    worker.join();
  }

  // Case 1B: In-flight goal expires past deadline -> cancel_goal sent -> trusted CANCELED within cleanup
  {
    BundleSetup setup(2U, 11U, 11U);
    auto tr = std::make_shared<R2ControlledTransport>();
    tr->mode = R2ControlledTransport::Mode::INFLIGHT_CANCEL_CONFIRMED;
    auto counter = std::make_shared<std::atomic<std::size_t>>(0U);
    std::atomic<std::int64_t> fake_ns{
      std::chrono::duration_cast<std::chrono::nanoseconds>(base_t.time_since_epoch()).count()};
    const auto deadline = base_t + 50ms;

    RealRosDecisionOracleConfig cfg;
    cfg.maps = setup.maps;
    cfg.candidates = setup.candidates;
    cfg.initial_bundle = *setup.bundle;
    cfg.current_planner = make_planner();
    cfg.current_local_parameter_version = 1U;
    cfg.transport_action_name = "/compute_path_to_pose";
    cfg.transport = tr;
    cfg.required_source_revision = kRevision;
    cfg.max_candidates = 2U;
    cfg.max_candidate_map_time_delta_ns = 100LL * kSec;
    cfg.executor_config.server_wait_seconds = 1.0;
    cfg.executor_config.query_seconds = 5.0;  // much larger than decision_deadline!
    cfg.executor_config.cleanup_seconds = 0.1;
    cfg.executor_config.submission_counter = counter;
    cfg.executor_config.submission_limit = 20U;
    cfg.query_wait_timeout = 2s;
    cfg.cleanup_wait_timeout = 200ms;
    cfg.decision_deadline = deadline;
    cfg.cost_admission.decision_deadline = deadline;
    cfg.rolling_planner_matrix_enabled = true;
    cfg.full_plancost_rolling_decision_enabled = true;
    cfg.full_plancost_independent_enabled = true;
    cfg.cost_admission.rolling_planner_matrix_enabled = true;
    cfg.clock_now = [&]() {return SteadyTimePoint(std::chrono::nanoseconds(fake_ns.load()));};

    RealRosDecisionOracle oracle(cfg);
    DecisionCycleConfig dc;
    dc.query_selection_policy = QuerySelectionPolicy::FULL_PLANCOST_DA_DIRECTION_V1;
    dc.full_plancost_rolling_decision = true;
    dc.horizon = 8U;
    dc.decision_deadline = deadline;
    std::promise<DecisionResult> promise;
    auto fut = promise.get_future();
    std::thread worker([&]() {
      promise.set_value(run_full_plancost_rolling_decision(oracle, dc, 11U));
    });
    bool expired_fired = false;
    while (fut.wait_for(2ms) != std::future_status::ready) {
      if (!expired_fired && tr->sent_count.load() == 1U) {
        fake_ns.store(std::chrono::duration_cast<std::chrono::nanoseconds>(
          (deadline + 5ms).time_since_epoch()).count());
        expired_fired = true;
      }
      oracle.ros_tick(SteadyTimePoint(std::chrono::nanoseconds(fake_ns.load())));
    }
    const auto res = fut.get();
    assert(expired_fired);
    assert(tr->sent_count.load() == 1U);
    assert(tr->cancel_count.load() == 1U);
    assert(counter->load() == 1U);
    assert(res.submitted_q == 1U);
    assert(res.full_plancost_status == FullPlancostDecisionStatus::PLANNER_TEMPORARY_FAILURE);
    assert(res.selection_status != DecisionSelectionStatus::QUERY_CLEANUP_UNCONFIRMED);
    assert(oracle.confirm_cleanup(deadline + 50ms));
    oracle.ros_shutdown();
    worker.join();
  }

  // Case 1C: In-flight goal expires past deadline -> cancel_goal sent -> NO terminal -> SAFETY_BLOCKED
  {
    BundleSetup setup(2U, 12U, 12U);
    auto tr = std::make_shared<R2ControlledTransport>();
    tr->mode = R2ControlledTransport::Mode::INFLIGHT_CANCEL_NO_TERMINAL;
    auto counter = std::make_shared<std::atomic<std::size_t>>(0U);
    std::atomic<std::int64_t> fake_ns{
      std::chrono::duration_cast<std::chrono::nanoseconds>(base_t.time_since_epoch()).count()};
    const auto deadline = base_t + 50ms;

    RealRosDecisionOracleConfig cfg;
    cfg.maps = setup.maps;
    cfg.candidates = setup.candidates;
    cfg.initial_bundle = *setup.bundle;
    cfg.current_planner = make_planner();
    cfg.current_local_parameter_version = 1U;
    cfg.transport_action_name = "/compute_path_to_pose";
    cfg.transport = tr;
    cfg.required_source_revision = kRevision;
    cfg.max_candidates = 2U;
    cfg.max_candidate_map_time_delta_ns = 100LL * kSec;
    cfg.executor_config.server_wait_seconds = 1.0;
    cfg.executor_config.query_seconds = 5.0;
    cfg.executor_config.cleanup_seconds = 0.04;
    cfg.executor_config.submission_counter = counter;
    cfg.executor_config.submission_limit = 20U;
    cfg.query_wait_timeout = 2s;
    cfg.cleanup_wait_timeout = 200ms;
    cfg.decision_deadline = deadline;
    cfg.cost_admission.decision_deadline = deadline;
    cfg.rolling_planner_matrix_enabled = true;
    cfg.full_plancost_rolling_decision_enabled = true;
    cfg.full_plancost_independent_enabled = true;
    cfg.cost_admission.rolling_planner_matrix_enabled = true;
    cfg.clock_now = [&]() {return SteadyTimePoint(std::chrono::nanoseconds(fake_ns.load()));};

    RealRosDecisionOracle oracle(cfg);
    DecisionCycleConfig dc;
    dc.query_selection_policy = QuerySelectionPolicy::FULL_PLANCOST_DA_DIRECTION_V1;
    dc.full_plancost_rolling_decision = true;
    dc.horizon = 8U;
    dc.decision_deadline = deadline;
    std::promise<DecisionResult> promise;
    auto fut = promise.get_future();
    std::thread worker([&]() {
      promise.set_value(run_full_plancost_rolling_decision(oracle, dc, 12U));
    });
    int phase = 0;
    while (fut.wait_for(2ms) != std::future_status::ready) {
      if (phase == 0 && tr->sent_count.load() == 1U) {
        fake_ns.store(std::chrono::duration_cast<std::chrono::nanoseconds>(
          (deadline + 5ms).time_since_epoch()).count());
        phase = 1;
      } else if (phase == 1 && tr->cancel_count.load() >= 1U) {
        // Advance beyond cleanup_seconds=0.04 without terminal result
        fake_ns.store(std::chrono::duration_cast<std::chrono::nanoseconds>(
          (deadline + 80ms).time_since_epoch()).count());
        phase = 2;
      }
      oracle.ros_tick(SteadyTimePoint(std::chrono::nanoseconds(fake_ns.load())));
    }
    const auto res = fut.get();
    assert(res.full_plancost_status == FullPlancostDecisionStatus::SAFETY_BLOCKED);
    assert(res.selection_status == DecisionSelectionStatus::QUERY_CLEANUP_UNCONFIRMED);
    assert(!oracle.confirm_cleanup(deadline + 120ms));
    // Verify subsequent query attempt is blocked with 0 extra sends
    const auto blocked = oracle.submit_query({0U, 2U}, cfg.initial_bundle.source_identity, base_t);
    assert(!blocked.query_submitted);
    assert(tr->sent_count.load() == 1U);
    oracle.ros_shutdown();
    worker.join();
  }

  // Case 1D: Normal on-time completion -> DECISION_SELECTED, submitted_q == M^2
  {
    BundleSetup setup(2U, 13U, 13U);
    auto tr = std::make_shared<R2ControlledTransport>();
    tr->mode = R2ControlledTransport::Mode::NORMAL_SUCCESS;
    auto counter = std::make_shared<std::atomic<std::size_t>>(0U);
    const auto deadline = std::chrono::steady_clock::now() + 5s;

    RealRosDecisionOracleConfig cfg;
    cfg.maps = setup.maps;
    cfg.candidates = setup.candidates;
    cfg.initial_bundle = *setup.bundle;
    cfg.current_planner = make_planner();
    cfg.current_local_parameter_version = 1U;
    cfg.transport_action_name = "/compute_path_to_pose";
    cfg.transport = tr;
    cfg.required_source_revision = kRevision;
    cfg.max_candidates = 2U;
    cfg.max_candidate_map_time_delta_ns = 100LL * kSec;
    cfg.executor_config.server_wait_seconds = 1.0;
    cfg.executor_config.query_seconds = 1.0;
    cfg.executor_config.cleanup_seconds = 0.1;
    cfg.executor_config.submission_counter = counter;
    cfg.executor_config.submission_limit = 20U;
    cfg.query_wait_timeout = 2s;
    cfg.cleanup_wait_timeout = 200ms;
    cfg.decision_deadline = deadline;
    cfg.cost_admission.decision_deadline = deadline;
    cfg.rolling_planner_matrix_enabled = true;
    cfg.full_plancost_rolling_decision_enabled = true;
    cfg.full_plancost_independent_enabled = true;
    cfg.cost_admission.rolling_planner_matrix_enabled = true;

    RealRosDecisionOracle oracle(cfg);
    DecisionCycleConfig dc;
    dc.query_selection_policy = QuerySelectionPolicy::FULL_PLANCOST_DA_DIRECTION_V1;
    dc.full_plancost_rolling_decision = true;
    dc.horizon = 8U;
    dc.decision_deadline = deadline;
    std::promise<DecisionResult> promise;
    auto fut = promise.get_future();
    std::thread worker([&]() {
      promise.set_value(run_full_plancost_rolling_decision(oracle, dc, 13U));
    });
    while (fut.wait_for(2ms) != std::future_status::ready) {
      oracle.ros_tick(std::chrono::steady_clock::now());
    }
    const auto res = fut.get();
    assert(res.full_plancost_status == FullPlancostDecisionStatus::DECISION_SELECTED);
    assert(res.submitted_q == 4U);
    assert(tr->sent_count.load() == 4U);
    assert(counter->load() == 4U);
    oracle.ros_shutdown();
    worker.join();
  }
}

void run_node_post_dp_publish_case(
  const std::string & case_name,
  double cycle_duration_s,
  std::uint64_t decision_id,
  std::uint8_t expected_full_status,
  bool expect_publish_rejected,
  std::size_t expected_discarded,
  bool expect_goal,
  const std::function<void(
    rclcpp::Publisher<CancelMsg>::SharedPtr,
    rclcpp::Publisher<nav2_msgs::msg::Costmap>::SharedPtr,
    const RequestMsg &,
    std::function<void(std::chrono::milliseconds)>)> & inject_between_dp_and_publish)
{
  const auto tmp_dir = std::filesystem::temp_directory_path() / ("tag_ch2_r2_pub_" + case_name);
  std::error_code ec;
  std::filesystem::remove_all(tmp_dir, ec);
  std::filesystem::create_directories(tmp_dir, ec);

  auto transport = std::make_shared<R2ControlledTransport>();
  transport->mode = R2ControlledTransport::Mode::NORMAL_SUCCESS;
  tag_ch2_test_set_planner_transport_factory([transport]() {return transport;});

  std::atomic<bool> hold_finalize{true};
  std::atomic<bool> finalize_hook_reached{false};
  tag_ch2_test_set_before_finalize_publish([&](std::uint64_t dec_id) {
    if (dec_id == decision_id) {
      finalize_hook_reached.store(true);
      return !hold_finalize.load();
    }
    return true;
  });

  rclcpp::NodeOptions opts;
  opts.parameter_overrides({
    rclcpp::Parameter("use_sim_time", true),
    rclcpp::Parameter("required_source_revision", kRevision),
    rclcpp::Parameter("output_directory", tmp_dir.string()),
    rclcpp::Parameter("tag_ch2_selection_strategy", "FULL_PLANCOST_DA_DIRECTION_V1"),
    rclcpp::Parameter("max_candidates", 2),
    rclcpp::Parameter("planning_horizon", 8),
    rclcpp::Parameter("distance_weight", 1.0),
    rclcpp::Parameter("sensor_range_m", 0.0),
    rclcpp::Parameter("gain_exponent", 0.0),
    rclcpp::Parameter("relative_cost_slack", 0.10),
    rclcpp::Parameter("orientation_weight", 0.20),
    rclcpp::Parameter("prepare_timeout_s", 0.30),
    rclcpp::Parameter("decision_cycle_duration_s", cycle_duration_s),
    rclcpp::Parameter("server_wait_timeout_s", 1.0),
    rclcpp::Parameter("query_deadline_s", 2.0),
    rclcpp::Parameter("cleanup_timeout_s", 0.5),
    rclcpp::Parameter("full_plancost_episode_query_budget", 100),
  });
  auto node = tag_ch2_test_make_online_decision_node(opts);
  auto client = std::make_shared<rclcpp::Node>("r2_pub_client_" + case_name);
  auto qos = rclcpp::QoS(10).reliable().durability_volatile();
  auto req_pub = client->create_publisher<RequestMsg>("/explore/tag_ch2/decision_request", qos);
  auto cancel_pub = client->create_publisher<CancelMsg>("/explore/tag_ch2/decision_cancel", qos);
  auto batch_pub = client->create_publisher<BatchMsg>("/explore/tag_ch2/frontier_batch", qos);
  auto clock_pub = client->create_publisher<rosgraph_msgs::msg::Clock>("/clock", rclcpp::ClockQoS());
  auto occ_pub = client->create_publisher<nav_msgs::msg::OccupancyGrid>(
    "/map", rclcpp::QoS(10).reliable().transient_local());
  auto cost_pub = client->create_publisher<nav2_msgs::msg::Costmap>(
    "/global_costmap/costmap_raw", rclcpp::QoS(10).reliable());

  std::vector<ResultMsg> results;
  auto res_sub = client->create_subscription<ResultMsg>(
    "/explore/tag_ch2/decision_result", qos,
    [&](ResultMsg::ConstSharedPtr m) {results.push_back(*m);});

  rclcpp::executors::SingleThreadedExecutor exec;
  exec.add_node(node);
  exec.add_node(client);

  auto spin_for = [&](std::chrono::milliseconds dur) {
    const auto end = std::chrono::steady_clock::now() + dur;
    while (std::chrono::steady_clock::now() < end) {
      exec.spin_some(5ms);
      std::this_thread::sleep_for(5ms);
    }
  };

  rosgraph_msgs::msg::Clock sim_clock;
  sim_clock.clock.sec = 10;
  for (int i = 0; i < 10 && node->get_clock()->now().seconds() < 9.5; ++i) {
    clock_pub->publish(sim_clock);
    exec.spin_some(5ms);
    std::this_thread::sleep_for(5ms);
  }
  occ_pub->publish(make_occ());
  cost_pub->publish(make_cost());
  auto b0 = make_batch(2U, 100U, 0.0);
  b0.robot_pose.position.x = 1.0;
  auto b = make_batch(2U, decision_id, 0.0);
  b.robot_pose.position.x = 1.5;

  // Send two sequential requests so motion_heading has valid previous pose on `decision_id`
  batch_pub->publish(b0);
  spin_for(30ms);
  hold_finalize.store(false);
  req_pub->publish(make_request(b0, 100U));
  const auto w0_end = std::chrono::steady_clock::now() + 2000ms;
  while (results.size() < 1U && std::chrono::steady_clock::now() < w0_end) {
    exec.spin_some(5ms);
    std::this_thread::sleep_for(5ms);
  }
  assert(results.size() == 1U);
  assert(results.back().full_plancost_status == ResultMsg::FULL_STATUS_DECISION_SELECTED);

  // Now test target decision `decision_id` holding just before publish
  hold_finalize.store(true);
  finalize_hook_reached.store(false);
  occ_pub->publish(make_occ());
  cost_pub->publish(make_cost());
  batch_pub->publish(b);
  spin_for(30ms);
  const auto req = make_request(b, decision_id);
  req_pub->publish(req);
  const auto hook_end = std::chrono::steady_clock::now() + 3000ms;
  while (!finalize_hook_reached.load() && std::chrono::steady_clock::now() < hook_end) {
    exec.spin_some(5ms);
    std::this_thread::sleep_for(5ms);
  }
  assert(finalize_hook_reached.load());

  inject_between_dp_and_publish(cancel_pub, cost_pub, req, spin_for);

  hold_finalize.store(false);
  const auto res_end = std::chrono::steady_clock::now() + 2000ms;
  while (results.size() < 2U && std::chrono::steady_clock::now() < res_end) {
    exec.spin_some(5ms);
    std::this_thread::sleep_for(5ms);
  }
  assert(results.size() == 2U);
  const auto & msg = results.back();
  assert(msg.decision_id == decision_id);
  assert(msg.full_plancost_status == expected_full_status);
  if (expect_goal) {
    assert(msg.status == ResultMsg::STATUS_ONLINE_SELECTED);
    assert(msg.selected_goal.header.frame_id == "map");
    assert(!msg.selected_sequence.empty());
  } else {
    assert(msg.status != ResultMsg::STATUS_ONLINE_SELECTED);
    assert(msg.selected_goal.header.frame_id.empty());
    assert(msg.selected_sequence.empty());
  }

  nlohmann::json dec_json;
  nlohmann::json trace_json;
  std::ifstream(tmp_dir / ("decision_" + std::to_string(decision_id) + ".json")) >> dec_json;
  std::ifstream(tmp_dir / ("decision_" + std::to_string(decision_id) + "_traces.json")) >> trace_json;
  assert(dec_json.at("core_selected").get<bool>() == true);
  assert(dec_json.at("publish_stage_rejected").get<bool>() == expect_publish_rejected);
  assert(dec_json.at("published_full_plancost_status").get<std::uint8_t>() == expected_full_status);
  assert(dec_json.at("discarded_query_count").get<std::size_t>() == expected_discarded);
  assert(trace_json.at("core_selected").get<bool>() == true);
  assert(trace_json.at("publish_stage_rejected").get<bool>() == expect_publish_rejected);
  assert(trace_json.at("published_full_plancost_status").get<std::uint8_t>() == expected_full_status);
  assert(trace_json.at("discarded_query_count").get<std::size_t>() == expected_discarded);
  if (expect_goal) {
    assert(trace_json.at("motion_heading_valid").get<bool>() == true);
    assert(!trace_json.at("first_goal_scores").empty());
  }

  tag_ch2_test_set_before_finalize_publish({});
  tag_ch2_test_set_planner_transport_factory({});
  std::filesystem::remove_all(tmp_dir, ec);
}

void test_r04_online_node_post_dp_publish_gates()
{
  // Case 2A: Deadline expired after DP and before publish
  run_node_post_dp_publish_case(
    "case2a_deadline", 0.60, 201U,
    ResultMsg::FULL_STATUS_PLANNER_TEMPORARY_FAILURE, true, 4U, false,
    [](auto, auto, const RequestMsg &, auto spin_for) {
      spin_for(700ms);
    });

  // Case 2B: DecisionCancel arrived after DP and before publish
  run_node_post_dp_publish_case(
    "case2b_cancel", 4.0, 202U,
    ResultMsg::FULL_STATUS_PLANNER_TEMPORARY_FAILURE, true, 4U, false,
    [](auto cancel_pub, auto, const RequestMsg & req, auto spin_for) {
      CancelMsg c;
      c.session_id = req.session_id;
      c.decision_id = req.decision_id;
      c.batch_id = req.batch_id;
      cancel_pub->publish(c);
      spin_for(60ms);
    });

  // Case 2C: Costmap geometry resized after DP and before publish
  run_node_post_dp_publish_case(
    "case2c_geometry", 4.0, 203U,
    ResultMsg::FULL_STATUS_MAP_REBUILD_REQUIRED, true, 4U, false,
    [](auto, auto cost_pub, const RequestMsg &, auto spin_for) {
      cost_pub->publish(make_cost(220U, 200U, 0.05, 0.0, 0.0, 7U));
      spin_for(60ms);
    });

  // Case 2D: Costmap content-only update after DP and before publish -> allowed!
  run_node_post_dp_publish_case(
    "case2d_content", 4.0, 204U,
    ResultMsg::FULL_STATUS_DECISION_SELECTED, false, 0U, true,
    [](auto, auto cost_pub, const RequestMsg &, auto spin_for) {
      cost_pub->publish(make_cost(200U, 200U, 0.05, 0.0, 0.0, 77U));
      spin_for(60ms);
    });
}

void test_r03_b07_real_explorer_online_node_closed_loop()
{
  const auto tmp_dir = std::filesystem::temp_directory_path() / "tag_ch2_r2_b07_closed_loop";
  std::error_code ec;
  std::filesystem::remove_all(tmp_dir, ec);
  std::filesystem::create_directories(tmp_dir, ec);

  auto transport = std::make_shared<R2ControlledTransport>();
  transport->mode = R2ControlledTransport::Mode::NORMAL_SUCCESS;
  // Return distinct lengths per round so Round 2 chooses a distinct best candidate!
  std::atomic<bool> round2_phase{false};
  transport->custom_length_fn = [&](const PlannerQueryRequest & req) {
      if (!round2_phase.load()) {return 4.0;}
      // In Round 2, give targets further x larger length so closest re-ordered target wins clearly
      return 3.0 + std::abs(req.goal.position.x - req.start.position.x);
    };
  tag_ch2_test_set_planner_transport_factory([transport]() {return transport;});
  tag_ch2_test_set_before_finalize_publish({});

  rclcpp::NodeOptions opts;
  opts.parameter_overrides({
    rclcpp::Parameter("use_sim_time", true),
    rclcpp::Parameter("required_source_revision", kRevision),
    rclcpp::Parameter("output_directory", tmp_dir.string()),
    rclcpp::Parameter("tag_ch2_selection_strategy", "FULL_PLANCOST_DA_DIRECTION_V1"),
    rclcpp::Parameter("max_candidates", 4),
    rclcpp::Parameter("planning_horizon", 8),
    rclcpp::Parameter("distance_weight", 1.0),
    rclcpp::Parameter("sensor_range_m", 0.0),
    rclcpp::Parameter("gain_exponent", 0.0),
    rclcpp::Parameter("relative_cost_slack", 0.10),
    rclcpp::Parameter("path_tangent", true),
    rclcpp::Parameter("reverse_guard", true),
    rclcpp::Parameter("orientation_weight", 0.20),
    rclcpp::Parameter("prepare_timeout_s", 1.0),
    rclcpp::Parameter("decision_cycle_duration_s", 10.0),
    rclcpp::Parameter("server_wait_timeout_s", 1.0),
    rclcpp::Parameter("query_deadline_s", 2.0),
    rclcpp::Parameter("cleanup_timeout_s", 0.5),
    rclcpp::Parameter("full_plancost_episode_query_budget", 50),
  });
  auto node = tag_ch2_test_make_online_decision_node(opts);
  auto client = std::make_shared<rclcpp::Node>("r2_b07_explorer_client");
  auto qos = rclcpp::QoS(10).reliable().durability_volatile();
  auto req_pub = client->create_publisher<RequestMsg>("/explore/tag_ch2/decision_request", qos);
  auto batch_pub = client->create_publisher<BatchMsg>("/explore/tag_ch2/frontier_batch", qos);
  auto clock_pub = client->create_publisher<rosgraph_msgs::msg::Clock>("/clock", rclcpp::ClockQoS());
  auto occ_pub = client->create_publisher<nav_msgs::msg::OccupancyGrid>(
    "/map", rclcpp::QoS(10).reliable().transient_local());
  auto cost_pub = client->create_publisher<nav2_msgs::msg::Costmap>(
    "/global_costmap/costmap_raw", rclcpp::QoS(10).reliable());

  std::vector<ResultMsg> published_results;
  auto res_sub = client->create_subscription<ResultMsg>(
    "/explore/tag_ch2/decision_result", qos,
    [&](ResultMsg::ConstSharedPtr m) {published_results.push_back(*m);});

  rclcpp::executors::SingleThreadedExecutor exec;
  exec.add_node(node);
  exec.add_node(client);

  rosgraph_msgs::msg::Clock sim_clock;
  sim_clock.clock.sec = 10;
  for (int i = 0; i < 10 && node->get_clock()->now().seconds() < 9.5; ++i) {
    clock_pub->publish(sim_clock);
    exec.spin_some(5ms);
    std::this_thread::sleep_for(5ms);
  }
  occ_pub->publish(make_occ());
  cost_pub->publish(make_cost());
  for (int i = 0; i < 6; ++i) {
    exec.spin_some(5ms);
    std::this_thread::sleep_for(5ms);
  }

  // On 11th transport send_goal, publish real resized Costmap over /global_costmap/costmap_raw!
  std::atomic<bool> resize_injected{false};
  transport->on_after_send = [&](std::size_t count, std::uint64_t) {
      if (count == 11U && !resize_injected.exchange(true)) {
        cost_pub->publish(make_cost(220U, 200U, 0.05, 0.0, 0.0, 3U));
      }
    };

  // Construct REAL FrontierExplorerCore wired to publish REAL batches and REAL requests
  frontier_exploration_ros2::FrontierExplorerCoreParams eparams;
  eparams.global_frame = "map";
  eparams.robot_base_frame = "base_footprint";
  eparams.tag_ch2_decision_mode = "tag_ch2_refinement";
  eparams.tag_ch2_selection_strategy = "FULL_PLANCOST_DA_DIRECTION_V1";
  eparams.tag_ch2_baseline_fallback_enabled = false;
  eparams.tag_ch2_candidate_export_enabled = true;
  eparams.tag_ch2_candidate_export_session_id = "r2-b07-closed-loop";
  eparams.frontier_suppression_enabled = true;
  eparams.frontier_map_optimization_enabled = false;
  eparams.frontier_selection_min_distance = 0.0;
  eparams.post_goal_settle_enabled = false;
  eparams.return_to_start_on_complete = false;
  eparams.escape_enabled = false;

  struct WorldState
  {
    double rx{1.5};
    double ry{1.5};
    std::vector<frontier_exploration_ros2::FrontierCandidate> frontiers;
  } world;
  world.frontiers.resize(4U);
  for (std::size_t i = 0U; i < 4U; ++i) {
    world.frontiers[i].centroid = {3.0 + 1.2 * static_cast<double>(i), 2.0 + 0.4 * (i % 2U)};
    world.frontiers[i].center_point = world.frontiers[i].centroid;
    world.frontiers[i].goal_point = world.frontiers[i].centroid;
    world.frontiers[i].size = static_cast<int>(10U + i);
    world.frontiers[i].center_cell = {static_cast<int>(10U + i), 5};
  }

  std::vector<BatchMsg> exported_batches;
  std::vector<RequestMsg> sent_requests;
  std::map<std::uint64_t, BatchMsg> batch_by_decision;
  std::map<std::uint64_t, std::vector<std::uint32_t>> expected_indices_by_decision;
  std::vector<frontier_exploration_ros2::GoalDispatchRequest> dispatches;
  bool timer_scheduled = false;
  bool batch_invalidated = false;

  frontier_exploration_ros2::FrontierExplorerCoreCallbacks ecb;
  ecb.steady_now_ns = []() {return 1'000'000'000LL;};
  ecb.now_ns = []() {return 10 * kSec;};
  ecb.get_current_pose = [&]() {
      geometry_msgs::msg::Pose p;
      p.position.x = world.rx;
      p.position.y = world.ry;
      p.orientation.w = 1.0;
      return std::optional<geometry_msgs::msg::Pose>{p};
    };
  ecb.wait_for_action_server = [](double) {return true;};
  ecb.frontier_search = [&](
    const geometry_msgs::msg::Pose &, const frontier_exploration_ros2::OccupancyGrid2d &,
    const frontier_exploration_ros2::OccupancyGrid2d &,
    const std::optional<frontier_exploration_ros2::OccupancyGrid2d> &, double, bool) {
      frontier_exploration_ros2::FrontierSearchResult sr;
      sr.frontiers = world.frontiers;
      return sr;
    };
  ecb.publish_frontier_markers = [](const frontier_exploration_ros2::FrontierSequence &) {};
  ecb.publish_selected_frontier_pose = [](const geometry_msgs::msg::PoseStamped &) {};
  ecb.publish_optimized_map = [](const nav_msgs::msg::OccupancyGrid &) {};
  ecb.publish_candidate_batch = [&](const frontier_exploration_ros2::FrontierDecisionBatchObservation & obs) {
      auto msg = frontier_exploration_ros2::to_ros_message(obs, kRevision);
      exported_batches.push_back(msg);
      batch_pub->publish(msg);
    };
  ecb.request_tag_ch2_decision = [&](
    std::uint64_t dec_id, const geometry_msgs::msg::Pose & pose,
    const frontier_exploration_ros2::FrontierSequence & seq) {
      assert(!exported_batches.empty());
      const auto & batch = exported_batches.back();
      RequestMsg req;
      req.session_id = batch.session_id;
      req.decision_id = dec_id;
      req.batch_id = batch.batch_id;
      req.source_revision = batch.source_revision;
      req.parameter_fingerprint = batch.parameters.fingerprint_fnv1a64;
      req.robot_pose = pose;
      req.batch = batch;
      req.candidates = batch.candidates;
      for (const auto & frontier : seq) {
        std::optional<std::uint32_t> matched;
        for (const auto & cand : batch.candidates) {
          const bool same_cell = cand.center_cell_x == frontier.center_cell.first &&
            cand.center_cell_y == frontier.center_cell.second;
          const bool same_goal = !frontier.goal_point ||
            (cand.has_goal_point &&
            std::abs(cand.goal_point.x - frontier.goal_point->first) < 1.0e-6 &&
            std::abs(cand.goal_point.y - frontier.goal_point->second) < 1.0e-6);
          if (same_cell && same_goal) {
            matched = cand.source_index;
            break;
          }
        }
        assert(matched.has_value());
        req.source_indices.push_back(*matched);
      }
      req.request_mode = RequestMsg::REQUEST_MODE_REFINEMENT;
      batch_by_decision[dec_id] = batch;
      expected_indices_by_decision[dec_id] = req.source_indices;
      sent_requests.push_back(req);
      req_pub->publish(req);
      return true;
    };
  ecb.publish_tag_ch2_decision_cancel = [](std::uint8_t, const std::string &) {};
  ecb.invalidate_tag_ch2_exported_batch = [&]() {batch_invalidated = true;};
  ecb.schedule_tag_ch2_recovery_timer = [&](std::chrono::milliseconds) {timer_scheduled = true;};
  ecb.dispatch_goal_request = [&](const frontier_exploration_ros2::GoalDispatchRequest & d) {
      dispatches.push_back(d);
    };
  ecb.log_info = [](const std::string &) {};
  ecb.log_warn = [](const std::string &) {};
  ecb.log_error = [](const std::string &) {};
  eparams.tag_ch2_selection_policy =
    std::make_shared<frontier_exploration_ros2::TagCh2SelectionPolicy>(ecb.request_tag_ch2_decision);

  frontier_exploration_ros2::FrontierExplorerCore explorer(eparams, ecb);
  const auto occ1 = make_occ(200U, 200U, 0.05);
  explorer.map = frontier_exploration_ros2::OccupancyGrid2d(occ1);
  explorer.decision_map = frontier_exploration_ros2::OccupancyGrid2d(occ1);
  explorer.costmap = frontier_exploration_ros2::OccupancyGrid2d(occ1);
  explorer.local_costmap = frontier_exploration_ros2::OccupancyGrid2d(occ1);
  explorer.exploration_enabled = true;

  // Step 1: Explorer exports batch 1 & sends real request 1 to OnlineDecisionNode
  explorer.try_send_next_goal();
  assert(exported_batches.size() == 1U);
  assert(sent_requests.size() == 1U);
  const auto dec1_id = sent_requests.back().decision_id;
  const auto batch1 = exported_batches.back();

  const auto r1_end = std::chrono::steady_clock::now() + 5000ms;
  while (published_results.size() < 1U && std::chrono::steady_clock::now() < r1_end) {
    exec.spin_some(5ms);
    std::this_thread::sleep_for(5ms);
  }
  assert(published_results.size() == 1U);
  const auto res1_msg = published_results.back();
  assert(res1_msg.decision_id == dec1_id);
  assert(res1_msg.batch_id == batch1.batch_id);
  assert(res1_msg.full_plancost_status == ResultMsg::FULL_STATUS_MAP_REBUILD_REQUIRED);
  assert(res1_msg.query_cleanup_confirmed);
  assert(res1_msg.submitted_queries == 11U);
  assert(transport->sent_count.load() == 11U);

  // Feed Round 1 MAP_REBUILD_REQUIRED into real Explorer -> no dispatch, batch invalidated, timer scheduled
  explorer.handle_tag_ch2_decision_result(
    res1_msg, batch1, expected_indices_by_decision[dec1_id], false);
  assert(dispatches.empty());
  assert(timer_scheduled && batch_invalidated);
  // Stale policy completion for dec1_id must be rejected after rebuild clears waiting decision
  assert(!eparams.tag_ch2_selection_policy->complete_selection(
    dec1_id, 0U, "ONLINE_SELECTED", "stale", std::nullopt, 0U));

  // Step 2: Update external synthetic map, robot pose, and reordered/shifted candidates BEFORE Round 2!
  round2_phase.store(true);
  occ_pub->publish(make_occ(220U, 200U, 0.05, 0.0, 0.0, 4));
  cost_pub->publish(make_cost(220U, 200U, 0.05, 0.0, 0.0, 9U));
  for (int i = 0; i < 6; ++i) {
    exec.spin_some(5ms);
    std::this_thread::sleep_for(5ms);
  }
  const auto occ2 = make_occ(220U, 200U, 0.05, 0.0, 0.0, 4);
  explorer.map = frontier_exploration_ros2::OccupancyGrid2d(occ2);
  explorer.decision_map = frontier_exploration_ros2::OccupancyGrid2d(occ2);
  explorer.costmap = frontier_exploration_ros2::OccupancyGrid2d(occ2);
  explorer.local_costmap = frontier_exploration_ros2::OccupancyGrid2d(occ2);
  world.rx = 2.5;
  world.ry = 1.5;
  world.frontiers.clear();
  // Shifted & re-ordered candidates: closest goal to (2.5,1.5) is placed at index 2 ((3.8, 1.5))
  const std::vector<Point2d> new_goals{{8.5, 2.0}, {7.0, 2.5}, {3.8, 1.5}, {6.0, 1.0}};
  for (std::size_t i = 0U; i < 4U; ++i) {
    frontier_exploration_ros2::FrontierCandidate fc;
    fc.centroid = {new_goals[i].x, new_goals[i].y};
    fc.center_point = fc.centroid;
    fc.goal_point = std::make_pair(new_goals[i].x, new_goals[i].y);
    fc.size = static_cast<int>(15U + i);
    fc.center_cell = {static_cast<int>(20U + i), static_cast<int>(8U + i)};
    world.frontiers.push_back(fc);
  }

  explorer.set_tag_ch2_recovery_waiting(false);
  explorer.try_send_next_goal();
  assert(exported_batches.size() == 2U);
  assert(sent_requests.size() == 2U);
  const auto & batch2 = exported_batches.back();
  const auto & req2 = sent_requests.back();
  const auto dec2_id = req2.decision_id;
  assert(dec2_id != dec1_id);
  assert(batch2.batch_id != batch1.batch_id);
  assert(req2.robot_pose.position.x == 2.5);
  assert(req2.candidates.size() == 4U);

  const auto r2_end = std::chrono::steady_clock::now() + 5000ms;
  while (published_results.size() < 2U && std::chrono::steady_clock::now() < r2_end) {
    exec.spin_some(5ms);
    std::this_thread::sleep_for(5ms);
  }
  assert(published_results.size() == 2U);
  const auto res2_msg = published_results.back();
  assert(res2_msg.decision_id == dec2_id);
  assert(res2_msg.batch_id == batch2.batch_id);
  assert(res2_msg.full_plancost_status == ResultMsg::FULL_STATUS_DECISION_SELECTED);
  assert(res2_msg.submitted_queries == 16U);
  assert(transport->sent_count.load() == 27U);

  // Valid Round 2 result bound to genuine batch2 -> enters simulated dispatch ONLY for new goal!
  explorer.handle_tag_ch2_decision_result(res2_msg, batch2, expected_indices_by_decision[dec2_id], false);
  assert(dispatches.size() == 1U);
  assert(dispatches.front().tag_ch2_decision_id == dec2_id);
  assert(dispatches.front().tag_ch2_batch_id == batch2.batch_id);
  assert(std::abs(dispatches.front().goal_pose.pose.position.x - res2_msg.selected_goal.pose.position.x) < 1.0e-6);
  assert(std::abs(dispatches.front().goal_pose.pose.position.y - res2_msg.selected_goal.pose.position.y) < 1.0e-6);

  // Negative counterexamples on an active waiting Round-2 explorer:
  // Counterexample A (stale batch_id) & Counterexample B (endpoint mismatch) -> both rejected (0 dispatch)!
  {
    std::vector<frontier_exploration_ros2::GoalDispatchRequest> neg_dispatches;
    std::vector<std::uint64_t> neg_dec_ids;
    std::vector<BatchMsg> neg_batches;
    auto neg_ecb = ecb;
    neg_ecb.publish_candidate_batch = [&](const frontier_exploration_ros2::FrontierDecisionBatchObservation & obs) {
        neg_batches.push_back(frontier_exploration_ros2::to_ros_message(obs, kRevision));
      };
    neg_ecb.request_tag_ch2_decision = [&](
      std::uint64_t dec_id, const geometry_msgs::msg::Pose &,
      const frontier_exploration_ros2::FrontierSequence &) {
        neg_dec_ids.push_back(dec_id);
        return true;
      };
    neg_ecb.dispatch_goal_request = [&](const frontier_exploration_ros2::GoalDispatchRequest & d) {
        neg_dispatches.push_back(d);
      };
    auto neg_params = eparams;
    neg_params.tag_ch2_selection_policy =
      std::make_shared<frontier_exploration_ros2::TagCh2SelectionPolicy>(neg_ecb.request_tag_ch2_decision);
    frontier_exploration_ros2::FrontierExplorerCore neg_explorer(neg_params, neg_ecb);
    neg_explorer.map = explorer.map;
    neg_explorer.decision_map = explorer.decision_map;
    neg_explorer.costmap = explorer.costmap;
    neg_explorer.local_costmap = explorer.local_costmap;
    neg_explorer.exploration_enabled = true;
    neg_explorer.try_send_next_goal();
    assert(neg_dec_ids.size() == 1U && neg_batches.size() == 1U);

    // Counterexample A: stale batch1 (wrong batch_id relative to active neg_batches.back())
    auto stale_res = res2_msg;
    stale_res.decision_id = neg_dec_ids.back();
    stale_res.batch_id = neg_batches.back().batch_id;
    neg_explorer.handle_tag_ch2_decision_result(
      stale_res, batch1, expected_indices_by_decision[dec2_id], false);
    assert(neg_dispatches.empty());

    // Counterexample B: matching batch_id & decision_id, tampered endpoint
    auto tampered_batch2 = neg_batches.back();
    assert(stale_res.selected_source_index < tampered_batch2.candidates.size());
    tampered_batch2.candidates[stale_res.selected_source_index].goal_point.x += 2.0;
    neg_explorer.handle_tag_ch2_decision_result(
      stale_res, tampered_batch2, expected_indices_by_decision[dec2_id], false);
    assert(neg_dispatches.empty());
    assert(!neg_explorer.tag_ch2_waiting_decision());
    assert(neg_explorer.tag_ch2_recovery_failure_count() >= 1U);
  }

  // Read back BOTH audit JSONs & trace JSONs and reconcile with Transport records (11 discarded + 16 valid = 27)
  nlohmann::json d1_json, d1_tr, d2_json, d2_tr;
  std::ifstream(tmp_dir / ("decision_" + std::to_string(dec1_id) + ".json")) >> d1_json;
  std::ifstream(tmp_dir / ("decision_" + std::to_string(dec1_id) + "_traces.json")) >> d1_tr;
  std::ifstream(tmp_dir / ("decision_" + std::to_string(dec2_id) + ".json")) >> d2_json;
  std::ifstream(tmp_dir / ("decision_" + std::to_string(dec2_id) + "_traces.json")) >> d2_tr;

  assert(d1_json.at("batch_id").get<std::uint64_t>() == batch1.batch_id);
  assert(d1_json.at("submitted_queries").get<std::size_t>() == 11U);
  assert(d1_json.at("discarded_query_count").get<std::size_t>() == 11U);
  assert(d1_json.at("episode_cumulative_query_count").get<std::size_t>() == 11U);
  assert(d1_tr.at("discarded_query_count").get<std::size_t>() == 11U);
  std::size_t submitted_trace_count_d1 = 0U;
  for (const auto & entry : d1_tr.at("query_trace")) {
    if (entry.at("submitted").get<bool>()) {
      ++submitted_trace_count_d1;
    }
  }
  assert(submitted_trace_count_d1 == 11U);
  assert(d1_tr.at("query_trace").size() <= 12U);

  assert(d2_json.at("batch_id").get<std::uint64_t>() == batch2.batch_id);
  assert(d2_json.at("submitted_queries").get<std::size_t>() == 16U);
  assert(d2_json.at("discarded_query_count").get<std::size_t>() == 0U);
  assert(d2_json.at("episode_cumulative_query_count").get<std::size_t>() == 27U);
  assert(d2_json.at("configured_horizon").get<std::size_t>() == 8U);
  assert(d2_json.at("effective_horizon").get<std::size_t>() == 4U);
  assert(d2_tr.at("expected_relation_count").get<std::size_t>() == 16U);
  assert(d2_tr.at("resolved_relation_count").get<std::size_t>() == 16U);
  assert(d2_tr.at("query_trace").size() == 16U);
  for (const auto * trace : {&d1_tr, &d2_tr}) {
    for (const auto & q : trace->at("query_trace")) {
      if (!q.at("submitted").get<bool>()) {
        assert(q.at("submitted_at_offset_ns").is_null());
        continue;
      }
      const auto start = q.at("submitted_at_offset_ns").get<int64_t>();
      const auto end = q.at("completed_at_offset_ns").get<int64_t>();
      const auto used = q.at("used_at_offset_ns").get<int64_t>();
      assert(start >= 0 && start <= end && end <= used);
    }
  }
  assert(d2_tr.at("motion_heading_valid").get<bool>() == true);
  assert(d2_tr.at("motion_heading_source").get<std::string>() ==
    "REQUEST_ROBOT_POSE_HISTORY_MAP_FRAME");
  assert(std::abs(d2_tr.at("motion_heading_rad").get<double>()) < 1.0e-6);
  assert(d2_tr.at("first_goal_scores").size() == 4U);
  size_t paths=0, used_tangents=0;
  for (const auto & q : d2_tr.at("query_trace")) {
    if (q.at("source").get<int>()==0) {
      assert(q.at("first_metre").size()>=2); ++paths;
    } else {assert(q.at("first_metre").empty());}
  }
  for (const auto & score : d2_tr.at("first_goal_scores")) {
    if (score.at("tangent_used").get<bool>()) {++used_tangents;}
  }
  assert(paths==4 && used_tangents>0);

  tag_ch2_test_set_before_finalize_publish({});
  tag_ch2_test_set_planner_transport_factory({});
  std::filesystem::remove_all(tmp_dir, ec);
}
}  // namespace

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  test_r04_oracle_executor_controllable_clock();
  test_r04_online_node_post_dp_publish_gates();
  test_r03_b07_real_explorer_online_node_closed_loop();
  rclcpp::shutdown();
  std::cout << "PASS test_tag_ch2_v6_1_r2_prepilot_rework (R04+R03/B07)\n";
  return 0;
}
