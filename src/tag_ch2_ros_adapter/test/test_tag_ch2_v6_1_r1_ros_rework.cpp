#include "tag_ch2_ros_adapter/tag_ch2_decision_ros_bridge.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_planner_action_executor.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_query_configuration.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_real_decision_oracle.hpp"

#include <atomic>
#include <cassert>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <future>
#include <iostream>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include <nlohmann/json.hpp>
#include <rclcpp/rclcpp.hpp>
#include <rosgraph_msgs/msg/clock.hpp>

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
}  // namespace tag_ch2::ros_adapter

namespace
{
using namespace std::chrono_literals;
using namespace tag_ch2;
using namespace tag_ch2::ros_adapter;
using BatchMsg = frontier_exploration_ros2::msg::TagCh2FrontierBatch;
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

BatchMsg make_batch(std::size_t m = 4U, std::uint64_t batch_id = 1U, double offset_x = 0.0)
{
  BatchMsg b;
  b.header.frame_id = "map";
  b.header.stamp.sec = 10;
  b.schema_version = 2U;
  b.source_revision = kRevision;
  b.source_kind = "MAIN_FRONTIER_EXPLORER_POST_SUPPRESSION";
  b.session_id = "r1-rework-session";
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
  return {"/compute_path_to_pose", "GridBased", true, "cfg-r1", "test", 1U};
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
    std::size_t m = 4U, std::uint64_t batch_id = 1U, std::uint64_t dec_id = 1U,
    double offset_x = 0.0, FastCorridorWorkspace * workspace = nullptr)
  {
    FastCorridorWorkspace local_ws;
    auto * ws = workspace ? workspace : &local_ws;
    FrontierBatchAdapterConfig adapter;
    adapter.accepted_source_revisions = {kRevision};
    candidates = std::make_shared<FrontierBatchStore>(adapter);
    maps->receive_occupancy(make_occ(), 10 * kSec, std::chrono::steady_clock::now());
    maps->receive_cost(make_cost(), 10 * kSec, std::chrono::steady_clock::now());
    const auto cap = maps->capture(10 * kSec);
    assert(cap.snapshot != nullptr);
    batch = make_batch(m, batch_id, offset_x);
    const auto adapted = candidates->receive(batch);
    assert(adapted.batch != nullptr);
    JointSnapshotBuildRequest jreq;
    jreq.joint_snapshot_id = batch_id;
    jreq.candidate_pool_snapshot_id = batch_id;
    jreq.maps = cap.snapshot;
    jreq.batch = adapted.batch;
    jreq.required_source_revision = kRevision;
    jreq.max_candidates = m;
    const auto frozen_cfg = make_frozen_query_configuration(QueryConfigurationValues{});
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

class ReworkTransport final : public PlannerActionTransport
{
public:
  enum class Mode
  {
    SUCCESS,
    SERVER_NEVER_READY,
    SYNC_CANCEL_ON_REQUEST,
    CANCEL_NO_TERMINAL,
    LATE_CALLBACK_THEN_SUCCESS,
    SLEEP_THEN_SUCCESS,
    THROW_ON_SEND
  };

  Mode mode{Mode::SUCCESS};
  double path_step{0.5};
  std::chrono::milliseconds sleep_per_query{0ms};
  std::atomic<std::size_t> sent_count{0U};
  std::atomic<std::size_t> server_checks{0U};
  std::function<void(std::size_t, std::uint64_t)> on_after_send;
  std::mutex mu;
  std::optional<std::pair<std::uint64_t, ResultCallback>> held_result;
  std::vector<std::thread> threads;

  ~ReworkTransport() override
  {
    for (auto & t : threads) {
      if (t.joinable()) {t.join();}
    }
  }

  bool server_ready() const override
  {
    const_cast<std::atomic<std::size_t> &>(server_checks).fetch_add(1U);
    return mode != Mode::SERVER_NEVER_READY;
  }

  static PlannerExecutionResult make_success_result(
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
      const Point2d mid{0.5 * (a.x + b.x) + h * nx, 0.5 * (a.y + b.y) + h * ny};
      ok.path = {a, mid, b};
    }
    return ok;
  }

  void send_goal(
    std::shared_ptr<const PlannerQueryRequest> req, std::uint64_t qid,
    GoalResponseCallback goal_cb, ResultCallback res_cb) override
  {
    if (mode == Mode::THROW_ON_SEND) {
      throw std::runtime_error("transport send failure");
    }
    const auto count = sent_count.fetch_add(1U) + 1U;
    if (mode == Mode::SYNC_CANCEL_ON_REQUEST || mode == Mode::CANCEL_NO_TERMINAL) {
      goal_cb(true);
      std::lock_guard<std::mutex> lock(mu);
      held_result = std::make_pair(qid, std::move(res_cb));
      return;
    }
    if (mode == Mode::LATE_CALLBACK_THEN_SUCCESS && count == 1U) {
      goal_cb(true);
      const auto ok = make_success_result(req, path_step * static_cast<double>(count));
      res_cb(ok);
      // Deliver duplicate late callback on the same already-completed qid!
      res_cb(ok);
      return;
    }
    if (mode == Mode::SLEEP_THEN_SUCCESS) {
      threads.emplace_back([this, req, qid, count, goal_cb = std::move(goal_cb), res_cb = std::move(res_cb)]() mutable {
        goal_cb(true);
        std::this_thread::sleep_for(sleep_per_query);
        res_cb(make_success_result(req, path_step));
      });
      return;
    }
    goal_cb(true);
    res_cb(make_success_result(req, path_step));
    if (on_after_send) {on_after_send(count, qid);}
  }

  void cancel_goal(std::uint64_t qid, CancelResponseCallback cancel_cb) override
  {
    cancel_cb(true);
    if (mode == Mode::SYNC_CANCEL_ON_REQUEST) {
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

RealRosDecisionOracleConfig make_oracle_cfg(
  BundleSetup & setup,
  std::shared_ptr<ReworkTransport> transport,
  std::shared_ptr<std::atomic<std::size_t>> counter,
  std::size_t limit)
{
  RealRosDecisionOracleConfig cfg;
  cfg.maps = setup.maps;
  cfg.candidates = setup.candidates;
  cfg.initial_bundle = *setup.bundle;
  cfg.current_planner = make_planner();
  cfg.current_local_parameter_version = 1U;
  cfg.transport_action_name = "/compute_path_to_pose";
  cfg.transport = std::move(transport);
  cfg.required_source_revision = kRevision;
  cfg.max_candidates = setup.batch.candidates.size();
  cfg.max_candidate_map_time_delta_ns = 100LL * kSec;
  cfg.executor_config.server_wait_seconds = 1.0;
  cfg.executor_config.query_seconds = 1.0;
  cfg.executor_config.cleanup_seconds = 0.25;
  cfg.executor_config.submission_counter = std::move(counter);
  cfg.executor_config.submission_limit = limit;
  cfg.query_wait_timeout = 2s;
  cfg.cleanup_wait_timeout = 1s;
  cfg.full_plancost_rolling_decision_enabled = true;
  cfg.rolling_planner_matrix_enabled = true;
  cfg.full_plancost_independent_enabled = true;
  cfg.cost_admission.rolling_planner_matrix_enabled = true;
  return cfg;
}

DecisionResult run_with_ros_driver(
  RealRosDecisionOracle & oracle,
  const DecisionCycleConfig & dc,
  std::uint64_t decision_id,
  const std::function<void()> & mid_hook = {})
{
  std::promise<DecisionResult> promise;
  auto future = promise.get_future();
  std::thread worker([&]() {
    promise.set_value(run_full_plancost_rolling_decision(oracle, dc, decision_id));
  });
  while (future.wait_for(2ms) != std::future_status::ready) {
    oracle.ros_tick(std::chrono::steady_clock::now());
    if (mid_hook) {mid_hook();}
  }
  oracle.ros_request_stop();
  oracle.ros_tick(std::chrono::steady_clock::now());
  worker.join();
  auto res = future.get();
  return res;
}

void test_r02_deadlock_and_lifecycle()
{
  // 1. Re-entrant mutex deadlock fix: WAITING_FOR_SERVER -> ros_request_stop -> ros_tick
  {
    BundleSetup setup(2U, 10U, 1U);
    auto transport = std::make_shared<ReworkTransport>();
    transport->mode = ReworkTransport::Mode::SERVER_NEVER_READY;
    auto counter = std::make_shared<std::atomic<std::size_t>>(0U);
    RealRosDecisionOracle oracle(make_oracle_cfg(setup, transport, counter, 100U));
    DecisionCycleConfig dc;
    dc.query_selection_policy = QuerySelectionPolicy::FULL_PLANCOST_DA_DIRECTION_V1;
    dc.full_plancost_rolling_decision = true;
    dc.horizon = 8U;
    dc.cycle_duration = 5s;

    std::atomic<bool> stop_sent{false};
    const auto res = run_with_ros_driver(oracle, dc, 1U, [&]() {
      if (!stop_sent.load() && transport->server_checks.load() >= 2U) {
        stop_sent.store(true);
        oracle.ros_request_stop();
      }
    });
    assert(stop_sent.load());
    assert(transport->sent_count.load() == 0U);
    assert(res.submitted_q == 0U);
    assert(!res.selected_first.has_value());
    assert(oracle.ros_idle());
  }

  // 2. Sync cancel callback when goal was accepted
  {
    BundleSetup setup(2U, 11U, 2U);
    auto transport = std::make_shared<ReworkTransport>();
    transport->mode = ReworkTransport::Mode::SYNC_CANCEL_ON_REQUEST;
    auto counter = std::make_shared<std::atomic<std::size_t>>(0U);
    auto cfg = make_oracle_cfg(setup, transport, counter, 100U);
    cfg.executor_config.query_seconds = 0.05;
    RealRosDecisionOracle oracle(cfg);
    DecisionCycleConfig dc;
    dc.query_selection_policy = QuerySelectionPolicy::FULL_PLANCOST_DA_DIRECTION_V1;
    dc.full_plancost_rolling_decision = true;
    dc.horizon = 8U;
    dc.cycle_duration = 5s;
    const auto res = run_with_ros_driver(oracle, dc, 2U);
    assert(res.full_plancost_status == FullPlancostDecisionStatus::PARTIAL_MATRIX_UNUSABLE);
    assert(res.selection_status != DecisionSelectionStatus::QUERY_CLEANUP_UNCONFIRMED);
    assert(oracle.ros_idle());
  }

  // 3. Cancel accepted but terminal never arrives -> SAFETY_BLOCKED + subsequent query blocked
  {
    BundleSetup setup(2U, 12U, 3U);
    auto transport = std::make_shared<ReworkTransport>();
    transport->mode = ReworkTransport::Mode::CANCEL_NO_TERMINAL;
    auto counter = std::make_shared<std::atomic<std::size_t>>(0U);
    auto cfg = make_oracle_cfg(setup, transport, counter, 100U);
    cfg.executor_config.query_seconds = 0.04;
    cfg.executor_config.cleanup_seconds = 0.04;
    RealRosDecisionOracle oracle(cfg);
    DecisionCycleConfig dc;
    dc.query_selection_policy = QuerySelectionPolicy::FULL_PLANCOST_DA_DIRECTION_V1;
    dc.full_plancost_rolling_decision = true;
    dc.horizon = 8U;
    dc.cycle_duration = 5s;
    const auto res = run_with_ros_driver(oracle, dc, 3U);
    assert(res.full_plancost_status == FullPlancostDecisionStatus::SAFETY_BLOCKED);
    assert(res.selection_status == DecisionSelectionStatus::QUERY_CLEANUP_UNCONFIRMED);
    assert(transport->sent_count.load() == 1U);
    const auto extra = oracle.submit_query({0U, 1U}, setup.bundle->source_identity, oracle.now());
    assert(!extra.query_submitted);
  }

  // 4. Late duplicate callback on finished query ignored cleanly
  {
    BundleSetup setup(2U, 13U, 4U);
    auto transport = std::make_shared<ReworkTransport>();
    transport->mode = ReworkTransport::Mode::LATE_CALLBACK_THEN_SUCCESS;
    auto counter = std::make_shared<std::atomic<std::size_t>>(0U);
    RealRosDecisionOracle oracle(make_oracle_cfg(setup, transport, counter, 100U));
    DecisionCycleConfig dc;
    dc.query_selection_policy = QuerySelectionPolicy::FULL_PLANCOST_DA_DIRECTION_V1;
    dc.full_plancost_rolling_decision = true;
    dc.horizon = 8U;
    dc.cycle_duration = 5s;
    const auto res = run_with_ros_driver(oracle, dc, 4U);
    assert(res.full_plancost_status == FullPlancostDecisionStatus::DECISION_SELECTED);
    assert(res.submitted_q == 4U);
    assert(transport->sent_count.load() == 4U);
  }
}

void test_r03_cross_decision_b07_and_b17()
{
  // End-to-end B07: Decision 1 resizes costmap after 11 submissions -> MAP_REBUILD_REQUIRED (11 discarded),
  // Explorer recovers with fresh batch & pose -> Decision 2 completes 16 valid relations (11 + 16 = 27).
  {
    FastCorridorWorkspace ws;
    BundleSetup setup1(4U, 1U, 1U, 0.0, &ws);
    auto transport1 = std::make_shared<ReworkTransport>();
    transport1->path_step = 1.0;
    auto episode_counter = std::make_shared<std::atomic<std::size_t>>(0U);
    transport1->on_after_send = [&](std::size_t count, std::uint64_t) {
      if (count == 11U) {
        // Trigger real geometry change in MapSnapshotStore!
        setup1.maps->receive_cost(make_cost(220U, 200U, 0.05, 0.0, 0.0, 3U), 11 * kSec,
          std::chrono::steady_clock::now());
      }
    };
    RealRosDecisionOracle oracle1(make_oracle_cfg(setup1, transport1, episode_counter, 50U));
    DecisionCycleConfig dc;
    dc.query_selection_policy = QuerySelectionPolicy::FULL_PLANCOST_DA_DIRECTION_V1;
    dc.full_plancost_rolling_decision = true;
    dc.horizon = 8U;
    dc.cycle_duration = 5s;
    const auto res1 = run_with_ros_driver(oracle1, dc, 1U);
    assert(res1.full_plancost_status == FullPlancostDecisionStatus::MAP_REBUILD_REQUIRED);
    assert(res1.submitted_q == 11U);
    assert(res1.discarded_query_count == 11U);
    assert(res1.episode_cumulative_query_count == 11U);
    assert(episode_counter->load() == 11U);
    assert(transport1->sent_count.load() == 11U);
    assert(!res1.selected_first.has_value());

    const auto msg1 = populate_tag_ch2_decision_result_message(
      make_request(setup1.batch, 1U), res1, "", setup1.bundle, oracle1.ros_idle(), true);
    assert(msg1.full_plancost_status == ResultMsg::FULL_STATUS_MAP_REBUILD_REQUIRED);
    assert(msg1.query_cleanup_confirmed);
    assert(msg1.submitted_queries == 11U);
    assert(msg1.selected_sequence.empty());

    // Wire into real FrontierExplorerCore (NO mocked decision acceptance) and verify bounded rebuild recovery
    frontier_exploration_ros2::FrontierExplorerCoreParams eparams;
    eparams.tag_ch2_decision_mode = "tag_ch2_refinement";
    eparams.tag_ch2_selection_strategy = "FULL_PLANCOST_DA_DIRECTION_V1";
    eparams.tag_ch2_baseline_fallback_enabled = false;
    eparams.tag_ch2_candidate_export_enabled = true;
    eparams.tag_ch2_candidate_export_session_id = setup1.batch.session_id;
    eparams.frontier_map_optimization_enabled = false;
    eparams.frontier_selection_min_distance = 0.0;
    eparams.post_goal_settle_enabled = false;
    eparams.return_to_start_on_complete = false;
    eparams.escape_enabled = false;
    frontier_exploration_ros2::FrontierExplorerCoreCallbacks ecb;
    bool timer_scheduled = false;
    bool batch_invalidated = false;
    std::vector<std::uint64_t> explorer_dec_ids;
    ecb.steady_now_ns = []() {return 1'000'000'000LL;};
    ecb.now_ns = []() {return 10 * kSec;};
    ecb.get_current_pose = []() {
      geometry_msgs::msg::Pose p;
      p.position.x = 1.5;
      p.position.y = 1.5;
      p.orientation.w = 1.0;
      return std::optional<geometry_msgs::msg::Pose>{p};
    };
    ecb.wait_for_action_server = [](double) {return true;};
    ecb.frontier_search = [&](
      const geometry_msgs::msg::Pose &, const frontier_exploration_ros2::OccupancyGrid2d &,
      const frontier_exploration_ros2::OccupancyGrid2d &,
      const std::optional<frontier_exploration_ros2::OccupancyGrid2d> &, double, bool) {
        frontier_exploration_ros2::FrontierSearchResult sr;
        for (const auto & c : setup1.batch.candidates) {
          frontier_exploration_ros2::FrontierCandidate fc;
          fc.centroid = {c.centroid.x, c.centroid.y};
          fc.center_point = {c.center_point.x, c.center_point.y};
          fc.goal_point = std::make_pair(c.goal_point.x, c.goal_point.y);
          fc.size = c.size;
          fc.center_cell = {static_cast<int>(c.source_index + 1U), 2};
          sr.frontiers.push_back(fc);
        }
        return sr;
      };
    ecb.publish_frontier_markers = [](const frontier_exploration_ros2::FrontierSequence &) {};
    ecb.publish_selected_frontier_pose = [](const geometry_msgs::msg::PoseStamped &) {};
    ecb.publish_optimized_map = [](const nav_msgs::msg::OccupancyGrid &) {};
    ecb.publish_candidate_batch = [](const frontier_exploration_ros2::FrontierDecisionBatchObservation &) {};
    ecb.request_tag_ch2_decision = [&](
      std::uint64_t dec_id, const geometry_msgs::msg::Pose &,
      const frontier_exploration_ros2::FrontierSequence &) {
        explorer_dec_ids.push_back(dec_id);
        return true;
      };
    ecb.publish_tag_ch2_decision_cancel = [](std::uint8_t, const std::string &) {};
    ecb.invalidate_tag_ch2_exported_batch = [&]() {batch_invalidated = true;};
    ecb.schedule_tag_ch2_recovery_timer = [&](std::chrono::milliseconds) {timer_scheduled = true;};
    ecb.log_info = [](const std::string &) {};
    ecb.log_warn = [](const std::string &) {};
    ecb.log_error = [](const std::string &) {};
    eparams.tag_ch2_selection_policy =
      std::make_shared<frontier_exploration_ros2::TagCh2SelectionPolicy>(ecb.request_tag_ch2_decision);
    frontier_exploration_ros2::FrontierExplorerCore explorer(eparams, ecb);
    nav_msgs::msg::OccupancyGrid grid = make_occ(20U, 20U, 0.5);
    explorer.map = frontier_exploration_ros2::OccupancyGrid2d(grid);
    explorer.decision_map = frontier_exploration_ros2::OccupancyGrid2d(grid);
    explorer.costmap = frontier_exploration_ros2::OccupancyGrid2d(grid);
    explorer.local_costmap = frontier_exploration_ros2::OccupancyGrid2d(grid);
    explorer.exploration_enabled = true;
    explorer.try_send_next_goal();
    assert(explorer_dec_ids.size() == 1U && explorer_dec_ids.back() == 1U);
    std::vector<std::uint32_t> expected_idx{0U, 1U, 2U, 3U};
    explorer.handle_tag_ch2_decision_result(msg1, setup1.batch, expected_idx, false);
    assert(timer_scheduled && batch_invalidated);
    explorer.set_tag_ch2_recovery_waiting(false);
    explorer.try_send_next_goal();
    assert(explorer_dec_ids.size() == 2U && explorer_dec_ids.back() == 2U);

    // Decision 2 after rebuild with distinct costs (8.0m) sharing the exact same episode_counter
    BundleSetup setup2(4U, 2U, 2U, 1.0, &ws);
    auto transport2 = std::make_shared<ReworkTransport>();
    transport2->path_step = 8.0;
    RealRosDecisionOracle oracle2(make_oracle_cfg(setup2, transport2, episode_counter, 50U));
    const auto res2 = run_with_ros_driver(oracle2, dc, 2U);
    assert(res2.full_plancost_status == FullPlancostDecisionStatus::DECISION_SELECTED);
    assert(res2.submitted_q == 16U);
    assert(res2.resolved_relation_count == 16U);
    assert(res2.episode_cumulative_query_count == 27U);
    assert(episode_counter->load() == 27U);
    assert(transport1->sent_count.load() + transport2->sent_count.load() == 27U);
    for (const auto & tr : res2.query_trace) {
      assert(tr.submitted);
      assert(tr.physical_path_length_m.has_value());
      assert(std::abs(*tr.physical_path_length_m - 8.0) < 1.0e-6);
    }
  }

  // V6.16: the last complete M=2 matrix must fit before any submission.
  for (const auto used : {446U, 447U}) {
    BundleSetup setup(2U, 3U, 3U);
    auto transport = std::make_shared<ReworkTransport>();
    auto counter = std::make_shared<std::atomic<std::size_t>>(used);
    RealRosDecisionOracle oracle(make_oracle_cfg(setup, transport, counter, 450U));
    DecisionCycleConfig dc;
    dc.query_selection_policy = QuerySelectionPolicy::FULL_PLANCOST_DA_DIRECTION_V1;
    dc.full_plancost_rolling_decision = true;
    dc.horizon = 3U;
    dc.cycle_duration = 5s;
    const auto res = run_with_ros_driver(oracle, dc, 3U);
    const auto expected = used == 446U ? 4U : 0U;
    assert(res.submitted_q == expected && transport->sent_count.load() == expected);
    assert(counter->load() == used + expected);
    const auto msg = populate_tag_ch2_decision_result_message(
      make_request(setup.batch, 3U), res, "", setup.bundle, oracle.ros_idle(), true);
    assert(msg.query_cleanup_confirmed);
    assert(msg.full_plancost_status == (expected ? ResultMsg::FULL_STATUS_DECISION_SELECTED :
      ResultMsg::FULL_STATUS_RESOURCE_EXHAUSTED));
  }

  // End-to-end B17: Limit = 20, used = 11 -> Decision 2 needs 16 -> rejected BEFORE submit!
  {
    FastCorridorWorkspace ws;
    BundleSetup setup2(4U, 3U, 3U, 0.0, &ws);
    auto transport = std::make_shared<ReworkTransport>();
    auto episode_counter = std::make_shared<std::atomic<std::size_t>>(11U);
    RealRosDecisionOracle oracle(make_oracle_cfg(setup2, transport, episode_counter, 20U));
    DecisionCycleConfig dc;
    dc.query_selection_policy = QuerySelectionPolicy::FULL_PLANCOST_DA_DIRECTION_V1;
    dc.full_plancost_rolling_decision = true;
    dc.horizon = 8U;
    dc.cycle_duration = 5s;
    const auto res = run_with_ros_driver(oracle, dc, 3U);
    assert(res.full_plancost_status == FullPlancostDecisionStatus::RESOURCE_EXHAUSTED);
    assert(res.submitted_q == 0U);
    assert(transport->sent_count.load() == 0U);
    assert(episode_counter->load() == 11U);
    assert(!res.selected_first.has_value());
    const auto msg = populate_tag_ch2_decision_result_message(
      make_request(setup2.batch, 3U), res, "", setup2.bundle, oracle.ros_idle(), true);
    assert(msg.full_plancost_status == ResultMsg::FULL_STATUS_RESOURCE_EXHAUSTED);
    assert(msg.query_cleanup_confirmed);
  }

  // Exact fit positive case: limit = 27, used = 11 -> Decision 2 (16) succeeds
  {
    FastCorridorWorkspace ws;
    BundleSetup setup_fit(4U, 4U, 4U, 0.0, &ws);
    auto transport = std::make_shared<ReworkTransport>();
    auto episode_counter = std::make_shared<std::atomic<std::size_t>>(11U);
    RealRosDecisionOracle oracle(make_oracle_cfg(setup_fit, transport, episode_counter, 27U));
    DecisionCycleConfig dc;
    dc.query_selection_policy = QuerySelectionPolicy::FULL_PLANCOST_DA_DIRECTION_V1;
    dc.full_plancost_rolling_decision = true;
    dc.horizon = 8U;
    dc.cycle_duration = 5s;
    const auto res = run_with_ros_driver(oracle, dc, 4U);
    assert(res.full_plancost_status == FullPlancostDecisionStatus::DECISION_SELECTED);
    assert(res.submitted_q == 16U);
    assert(episode_counter->load() == 27U);
  }

  // Server unavailable timeout -> not_submitted_query_count > 0, trace.submitted == false
  {
    BundleSetup setup_unavail(2U, 5U, 5U);
    auto transport = std::make_shared<ReworkTransport>();
    transport->mode = ReworkTransport::Mode::SERVER_NEVER_READY;
    auto counter = std::make_shared<std::atomic<std::size_t>>(0U);
    auto cfg = make_oracle_cfg(setup_unavail, transport, counter, 20U);
    cfg.executor_config.server_wait_seconds = 0.03;
    RealRosDecisionOracle oracle(cfg);
    DecisionCycleConfig dc;
    dc.query_selection_policy = QuerySelectionPolicy::FULL_PLANCOST_DA_DIRECTION_V1;
    dc.full_plancost_rolling_decision = true;
    dc.horizon = 8U;
    dc.cycle_duration = 5s;
    const auto res = run_with_ros_driver(oracle, dc, 5U);
    assert(res.full_plancost_status == FullPlancostDecisionStatus::PARTIAL_MATRIX_UNUSABLE);
    assert(res.submitted_q == 0U);
    assert(res.not_submitted_query_count >= 1U);
    assert(!res.query_trace.empty() && !res.query_trace.front().submitted);
  }

  // Uncertain submission -> submission_uncertain_query_count == 1, SAFETY_BLOCKED
  {
    BundleSetup setup_unc(2U, 6U, 6U);
    auto transport = std::make_shared<ReworkTransport>();
    transport->mode = ReworkTransport::Mode::THROW_ON_SEND;
    auto counter = std::make_shared<std::atomic<std::size_t>>(0U);
    auto cfg = make_oracle_cfg(setup_unc, transport, counter, 20U);
    cfg.executor_config.query_seconds = 0.03;
    cfg.executor_config.cleanup_seconds = 0.03;
    RealRosDecisionOracle oracle(cfg);
    DecisionCycleConfig dc;
    dc.query_selection_policy = QuerySelectionPolicy::FULL_PLANCOST_DA_DIRECTION_V1;
    dc.full_plancost_rolling_decision = true;
    dc.horizon = 8U;
    dc.cycle_duration = 5s;
    const auto res = run_with_ros_driver(oracle, dc, 6U);
    assert(res.full_plancost_status == FullPlancostDecisionStatus::SAFETY_BLOCKED);
    assert(res.submission_uncertain_query_count == 1U);
    assert(res.selection_status == DecisionSelectionStatus::QUERY_CLEANUP_UNCONFIRMED);
  }
}

void test_r04_and_r05_bridge_and_oracle_identity()
{
  // R04 through RealRosDecisionOracle: cumulative decision deadline expires
  {
    BundleSetup setup(3U, 20U, 20U);  // 9 relations
    auto transport = std::make_shared<ReworkTransport>();
    transport->mode = ReworkTransport::Mode::SLEEP_THEN_SUCCESS;
    transport->sleep_per_query = 25ms;
    auto counter = std::make_shared<std::atomic<std::size_t>>(0U);
    RealRosDecisionOracle oracle(make_oracle_cfg(setup, transport, counter, 100U));
    DecisionCycleConfig dc;
    dc.query_selection_policy = QuerySelectionPolicy::FULL_PLANCOST_DA_DIRECTION_V1;
    dc.full_plancost_rolling_decision = true;
    dc.horizon = 8U;
    dc.cycle_duration = 60ms;
    const auto res = run_with_ros_driver(oracle, dc, 20U);
    assert(res.full_plancost_status == FullPlancostDecisionStatus::PLANNER_TEMPORARY_FAILURE);
    assert(transport->sent_count.load() < 9U);
    assert(!res.selected_first.has_value());
  }

  // R05: Bridge isolation checks (each negative gate triggers SAFETY_BLOCKED independently)
  {
    BundleSetup setup(3U, 30U, 30U);
    const auto & pool = *setup.bundle->joint_snapshot->candidate_pool();
    const auto cid0 = pool.candidates()[0].candidate_id;
    const auto cid1 = pool.candidates()[1].candidate_id;
    const auto cid2 = pool.candidates()[2].candidate_id;

    auto make_ok_dr = [&]() {
      DecisionResult dr;
      dr.decision_id = 30U;
      dr.source_identity = setup.bundle->source_identity;
      dr.selection_status = DecisionSelectionStatus::ONLINE_SELECTED;
      dr.stop_reason = DecisionStopReason::COMPLETED;
      dr.terminal_stage = DecisionTerminalStage::COMPLETED;
      dr.full_plancost_status = FullPlancostDecisionStatus::DECISION_SELECTED;
      dr.selected_first = cid0;
      dr.selected_sequence = {cid0, cid1, cid2};
      dr.effective_horizon = 3U;
      dr.submitted_q = 9U;
      return dr;
    };

    const auto req = make_request(setup.batch, 30U);
    // Positive sanity check
    const auto ok_msg = populate_tag_ch2_decision_result_message(
      req, make_ok_dr(), "", setup.bundle, true, true);
    assert(ok_msg.full_plancost_status == ResultMsg::FULL_STATUS_DECISION_SELECTED);
    assert(ok_msg.selected_sequence.size() == 3U);

    // 1. Mismatched decision_id on DecisionResult
    auto bad_dec = make_ok_dr();
    bad_dec.decision_id = 999U;
    const auto m1 = populate_tag_ch2_decision_result_message(
      req, bad_dec, "", setup.bundle, true, true);
    assert(m1.full_plancost_status == ResultMsg::FULL_STATUS_SAFETY_BLOCKED);
    assert(m1.selected_sequence.empty());

    // 2. Mismatched frozen snapshot identity on DecisionResult
    auto bad_src = make_ok_dr();
    bad_src.source_identity.freeze_id = 999U;
    const auto m2 = populate_tag_ch2_decision_result_message(
      req, bad_src, "", setup.bundle, true, true);
    assert(m2.full_plancost_status == ResultMsg::FULL_STATUS_SAFETY_BLOCKED);

    // 3. Same index but different endpoint between pool and request.batch
    auto bad_batch_req = req;
    bad_batch_req.batch.candidates[0].goal_point.x += 5.0;
    const auto m3 = populate_tag_ch2_decision_result_message(
      bad_batch_req, make_ok_dr(), "", setup.bundle, true, true);
    assert(m3.full_plancost_status == ResultMsg::FULL_STATUS_SAFETY_BLOCKED);

    // 4. Valid selected_first, invalid/duplicate sequence item
    auto bad_seq = make_ok_dr();
    bad_seq.selected_sequence = {cid0, cid0, cid2};
    const auto m4 = populate_tag_ch2_decision_result_message(
      req, bad_seq, "", setup.bundle, true, true);
    assert(m4.full_plancost_status == ResultMsg::FULL_STATUS_SAFETY_BLOCKED);
    assert(m4.selected_sequence.empty());
  }

  // R07: Audit fields verified with real valid motion heading and invalid heading via RealRosDecisionOracle
  {
    BundleSetup setup(3U, 40U, 40U);
    auto transport = std::make_shared<ReworkTransport>();
    auto counter = std::make_shared<std::atomic<std::size_t>>(0U);
    auto cfg = make_oracle_cfg(setup, transport, counter, 50U);
    cfg.motion_heading_provider = []() {
      return MotionHeadingObservation{0.75, true, "REQUEST_ROBOT_POSE_HISTORY_MAP_FRAME", 0.05};
    };
    RealRosDecisionOracle oracle(cfg);
    DecisionCycleConfig dc;
    dc.query_selection_policy = QuerySelectionPolicy::FULL_PLANCOST_DA_DIRECTION_V1;
    dc.full_plancost_rolling_decision = true;
    dc.horizon = 8U;
    dc.cycle_duration = 5s;
    const auto res = run_with_ros_driver(oracle, dc, 40U);
    assert(res.full_plancost_status == FullPlancostDecisionStatus::DECISION_SELECTED);
    assert(res.motion_heading.valid);
    assert(std::abs(res.motion_heading.heading_rad - 0.75) < 1.0e-9);
    assert(res.motion_heading.source == "REQUEST_ROBOT_POSE_HISTORY_MAP_FRAME");
    assert(res.effective_horizon == 3U && res.configured_horizon == 8U);
  }
}

void test_r06_and_r07_online_node_audit_readback()
{
  const auto tmp_dir = std::filesystem::temp_directory_path() / "tag_ch2_v6_1_r1_node_test";
  std::error_code ec;
  std::filesystem::remove_all(tmp_dir, ec);
  std::filesystem::create_directories(tmp_dir, ec);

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
    rclcpp::Parameter("orientation_weight", 0.20),
    rclcpp::Parameter("prepare_timeout_s", 0.06),
    rclcpp::Parameter("server_wait_timeout_s", 0.05),
    rclcpp::Parameter("full_plancost_episode_query_budget", 2400),
  });
  auto node = tag_ch2_test_make_online_decision_node(opts);
  auto client_node = std::make_shared<rclcpp::Node>("r1_test_client");
  auto qos = rclcpp::QoS(10).reliable().durability_volatile();
  auto req_pub = client_node->create_publisher<RequestMsg>("/explore/tag_ch2/decision_request", qos);
  auto batch_pub = client_node->create_publisher<BatchMsg>("/explore/tag_ch2/frontier_batch", qos);
  auto clock_pub = client_node->create_publisher<rosgraph_msgs::msg::Clock>("/clock", rclcpp::ClockQoS());
  auto occ_pub = client_node->create_publisher<nav_msgs::msg::OccupancyGrid>(
    "/map", rclcpp::QoS(10).reliable().transient_local());
  auto cost_pub = client_node->create_publisher<nav2_msgs::msg::Costmap>(
    "/global_costmap/costmap_raw", rclcpp::QoS(10).reliable());

  std::vector<ResultMsg> results;
  auto res_sub = client_node->create_subscription<ResultMsg>(
    "/explore/tag_ch2/decision_result", qos,
    [&](ResultMsg::ConstSharedPtr m) {results.push_back(*m);});

  rclcpp::executors::SingleThreadedExecutor exec;
  exec.add_node(node);
  exec.add_node(client_node);

  auto spin_until = [&](std::size_t expected_count, std::chrono::milliseconds timeout) {
    const auto end = std::chrono::steady_clock::now() + timeout;
    while (results.size() < expected_count && std::chrono::steady_clock::now() < end) {
      exec.spin_some(5ms);
      std::this_thread::sleep_for(5ms);
    }
  };

  // Case 1 (R06): Reject REQUEST_MODE_BASELINE_FALLBACK via typed gate
  const auto b1 = make_batch(3U, 101U);
  auto r_fb = make_request(b1, 101U);
  r_fb.request_mode = RequestMsg::REQUEST_MODE_BASELINE_FALLBACK;
  req_pub->publish(r_fb);
  spin_until(1U, 1000ms);
  assert(results.size() == 1U);
  assert(results.back().full_plancost_status == ResultMsg::FULL_STATUS_SAFETY_BLOCKED);

  // Case 2 (R06): Missing map across prepare_timeout_s timer ticks -> FULL_STATUS_PLANNER_TEMPORARY_FAILURE
  auto r_no_map = make_request(b1, 102U);
  req_pub->publish(r_no_map);
  spin_until(2U, 1500ms);
  assert(results.size() == 2U);
  assert(results.back().full_plancost_status == ResultMsg::FULL_STATUS_PLANNER_TEMPORARY_FAILURE);
  assert(results.back().status == ResultMsg::STATUS_NO_VALID_DECISION);

  // Case 3 (R03 + R07): Publish sim clock (sec=10), valid map + batch -> node attempts decision without Planner server ->
  // audits not_submitted_query_count > 0, submitted_queries == 0, motion_heading fields written cleanly
  rosgraph_msgs::msg::Clock sim_clock;
  sim_clock.clock.sec = 10;
  sim_clock.clock.nanosec = 0U;
  for (int i = 0; i < 10 && node->get_clock()->now().seconds() < 9.5; ++i) {
    clock_pub->publish(sim_clock);
    exec.spin_some(5ms);
    std::this_thread::sleep_for(5ms);
  }
  occ_pub->publish(make_occ());
  cost_pub->publish(make_cost());
  auto b2 = make_batch(3U, 103U);
  b2.robot_pose.position.x = 2.0;  // shifted pose vs r_no_map (1.5, 1.5) -> valid motion heading
  batch_pub->publish(b2);
  for (int i = 0; i < 10; ++i) {
    clock_pub->publish(sim_clock);
    exec.spin_some(5ms);
    std::this_thread::sleep_for(5ms);
  }
  req_pub->publish(make_request(b2, 103U));
  spin_until(3U, 3000ms);
  assert(results.size() == 3U);
  assert(results.back().full_plancost_status == ResultMsg::FULL_STATUS_PARTIAL_MATRIX_UNUSABLE);

  // Parse non-empty audit JSON & trace JSON produced by OnlineDecisionNode (valid heading)
  const auto dec_json_path = tmp_dir / "decision_103.json";
  const auto trace_json_path = tmp_dir / "decision_103_traces.json";
  assert(std::filesystem::exists(dec_json_path));
  assert(std::filesystem::exists(trace_json_path));
  nlohmann::json dec_json;
  nlohmann::json trace_json;
  std::ifstream(dec_json_path) >> dec_json;
  std::ifstream(trace_json_path) >> trace_json;
  assert(dec_json.at("submitted_queries").get<std::size_t>() == 0U);
  assert(dec_json.at("not_submitted_query_count").get<std::size_t>() >= 1U);
  assert(dec_json.at("configured_horizon").get<std::size_t>() == 8U);
  assert(dec_json.at("batch_horizon_cap").get<std::size_t>() == 3U);
  assert(dec_json.at("solved_horizon").is_null());
  assert(dec_json.at("effective_horizon").get<std::size_t>() == 0U);
  assert(trace_json.at("submitted_q").get<std::size_t>() == 0U);
  assert(trace_json.at("not_submitted_query_count").get<std::size_t>() >= 1U);
  assert(trace_json.at("motion_heading_valid").get<bool>() == true);
  assert(trace_json.at("motion_heading_source").get<std::string>() ==
    "REQUEST_ROBOT_POSE_HISTORY_MAP_FRAME");
  assert(std::abs(trace_json.at("motion_heading_rad").get<double>()) < 1.0e-6);

  // Case 4 (R07): Identical pose on consecutive decision yields invalid heading in trace JSON
  occ_pub->publish(make_occ());
  cost_pub->publish(make_cost());
  auto b3 = make_batch(3U, 104U);
  b3.robot_pose.position.x = 2.0;  // zero displacement vs b2 -> invalid motion heading
  batch_pub->publish(b3);
  for (int i = 0; i < 6; ++i) {
    exec.spin_some(5ms);
    std::this_thread::sleep_for(5ms);
  }
  req_pub->publish(make_request(b3, 104U));
  spin_until(4U, 3000ms);
  assert(results.size() == 4U);
  nlohmann::json trace_json_invalid;
  std::ifstream(tmp_dir / "decision_104_traces.json") >> trace_json_invalid;
  assert(trace_json_invalid.at("motion_heading_valid").get<bool>() == false);
  assert(trace_json_invalid.at("motion_heading_source").get<std::string>() ==
    "REQUEST_ROBOT_POSE_HISTORY_ZERO_DISPLACEMENT");

  std::filesystem::remove_all(tmp_dir, ec);
}
}  // namespace

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  test_r02_deadlock_and_lifecycle();
  test_r03_cross_decision_b07_and_b17();
  test_r04_and_r05_bridge_and_oracle_identity();
  test_r06_and_r07_online_node_audit_readback();
  rclcpp::shutdown();
  std::cout << "PASS test_tag_ch2_v6_1_r1_ros_rework (R02-R07)\n";
  return 0;
}
