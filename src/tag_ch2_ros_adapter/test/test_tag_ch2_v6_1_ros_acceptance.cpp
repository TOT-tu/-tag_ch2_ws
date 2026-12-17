#include "tag_ch2_ros_adapter/tag_ch2_decision_ros_bridge.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_real_decision_oracle.hpp"

#include <algorithm>
#include <atomic>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iostream>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace
{
using namespace tag_ch2;
using namespace tag_ch2::ros_adapter;
using Clock = std::chrono::steady_clock;
using Batch = frontier_exploration_ros2::msg::TagCh2FrontierBatch;
using RequestMsg = frontier_exploration_ros2::msg::TagCh2DecisionRequest;
using ResultMsg = frontier_exploration_ros2::msg::TagCh2DecisionResult;
constexpr std::int64_t kSecond = 1000000000LL;
constexpr char kRevision[] = "812757efbc79af5e1ede90ccce2f382302d0fc47";

nav_msgs::msg::OccupancyGrid make_occ(
  std::uint32_t w = 30U, std::uint32_t h = 30U, double res = 1.0,
  double ox = 0.0, double oy = 0.0, double yaw = 0.0,
  const std::string & frame = "map", std::int8_t first = 0)
{
  nav_msgs::msg::OccupancyGrid msg;
  msg.header.frame_id = frame;
  msg.header.stamp.sec = 10;
  msg.info.width = w;
  msg.info.height = h;
  msg.info.resolution = static_cast<float>(res);
  msg.info.origin.position.x = ox;
  msg.info.origin.position.y = oy;
  msg.info.origin.orientation.z = std::sin(0.5 * yaw);
  msg.info.origin.orientation.w = std::cos(0.5 * yaw);
  msg.data.assign(static_cast<std::size_t>(w) * h, 0);
  msg.data.front() = first;
  return msg;
}

nav2_msgs::msg::Costmap make_cost(
  std::uint32_t w = 30U, std::uint32_t h = 30U, double res = 1.0,
  double ox = 0.0, double oy = 0.0, double yaw = 0.0,
  const std::string & frame = "map", std::uint8_t first = 0U)
{
  nav2_msgs::msg::Costmap msg;
  msg.header.frame_id = frame;
  msg.header.stamp.sec = 10;
  msg.metadata.size_x = w;
  msg.metadata.size_y = h;
  msg.metadata.resolution = static_cast<float>(res);
  msg.metadata.origin.position.x = ox;
  msg.metadata.origin.position.y = oy;
  msg.metadata.origin.orientation.z = std::sin(0.5 * yaw);
  msg.metadata.origin.orientation.w = std::cos(0.5 * yaw);
  msg.data.assign(static_cast<std::size_t>(w) * h, 0U);
  msg.data.front() = first;
  return msg;
}

Batch make_batch(std::size_t m = 3U, std::uint64_t batch_id = 1U, bool valid_goal = true)
{
  Batch b;
  b.header.frame_id = "map";
  b.header.stamp.sec = 10;
  b.schema_version = 2U;
  b.source_revision = kRevision;
  b.source_kind = "MAIN_FRONTIER_EXPLORER_POST_SUPPRESSION";
  b.session_id = "ros-v6-1-session";
  b.batch_id = batch_id;
  b.event_type = Batch::EVENT_NORMAL_SELECTION;
  b.outcome = Batch::OUTCOME_CANDIDATES_AVAILABLE;
  b.suppression_filter_executed = true;
  b.suppression_enabled = true;
  b.suppression_runtime_active = true;
  b.candidates_before_suppression = static_cast<std::uint32_t>(m);
  b.candidates_after_suppression = static_cast<std::uint32_t>(m);
  b.map_generation = 1U;
  b.decision_map_generation = 2U;
  b.costmap_generation = 3U;
  b.local_costmap_generation = 4U;
  b.robot_pose.position.x = 2.5;
  b.robot_pose.position.y = 2.5;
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
    c.centroid.x = 5.5 + 2.0 * static_cast<double>(i);
    c.centroid.y = 5.5;
    c.center_point = c.centroid;
    c.has_goal_point = valid_goal;
    c.goal_point = c.centroid;
    c.size = static_cast<std::int32_t>(5U + i);
    b.candidates.push_back(c);
  }
  return b;
}

PlannerConfigurationIdentity make_planner()
{
  return {"/compute_path_to_pose", "GridBased", true, "cfg-v6-1", "test", 7U};
}

class ScriptedTransport final : public PlannerActionTransport
{
public:
  enum class Behavior
  {
    SUCCESS,
    NO_VALID_PATH_208,
    PLANNER_FAILURE,
    CANCEL_WITH_TERMINAL_ON_CANCEL,
    THROW_ON_SEND,
    HANG_FOREVER,
    HANG_CANCEL_ACCEPTED_NO_TERMINAL,
    LATE_CALLBACK_ON_OLD_QUERY,
    INVALID_EMPTY_PATH
  };

  explicit ScriptedTransport(Behavior b = Behavior::SUCCESS) : default_behavior_(b) {}

  bool server_ready() const override {return true;}

  void send_goal(
    std::shared_ptr<const PlannerQueryRequest> request, std::uint64_t query_id,
    GoalResponseCallback goal, ResultCallback result) override
  {
    ++send_count;
    last_query_id = query_id;
    last_request = request;
    Behavior b = behaviors.empty() ? default_behavior_ : behaviors.front();
    if (!behaviors.empty()) {behaviors.erase(behaviors.begin());}

    if (b == Behavior::THROW_ON_SEND) {
      throw std::runtime_error("simulated uncertain submission failure");
    }
    if (b == Behavior::CANCEL_WITH_TERMINAL_ON_CANCEL) {
      goal(true);
      pending_result_[query_id] = std::move(result);
      pending_request_[query_id] = request;
      return;
    }
    if (b == Behavior::HANG_FOREVER) {
      goal(true);
      return;
    }
    if (b == Behavior::HANG_CANCEL_ACCEPTED_NO_TERMINAL) {
      goal(true);
      accept_cancel_only_.insert(query_id);
      return;
    }
    if (b == Behavior::LATE_CALLBACK_ON_OLD_QUERY) {
      goal(true);
      stale_result_ = result;
      PlannerExecutionResult exec;
      exec.status = PlannerExecutionStatus::SUCCESS;
      exec.path_frame_id = request->start.frame_id;
      exec.path = {request->start.position, request->goal.position};
      exec.raw_action_terminal = "SUCCEEDED";
      result(exec);
      // Immediately fire a duplicate late callback with the same query_id
      result(exec);
      return;
    }

    goal(true);
    PlannerExecutionResult exec;
    exec.path_frame_id = request->start.frame_id;
    if (b == Behavior::SUCCESS) {
      exec.status = PlannerExecutionStatus::SUCCESS;
      exec.path = {request->start.position,
        {0.5 * (request->start.position.x + request->goal.position.x),
          0.5 * (request->start.position.y + request->goal.position.y) + 0.5},
        request->goal.position};
      exec.raw_action_terminal = "SUCCEEDED";
    } else if (b == Behavior::NO_VALID_PATH_208) {
      exec.status = PlannerExecutionStatus::NO_VALID_PATH;
      exec.planner_error_code = 208;
      exec.raw_action_terminal = "ABORTED";
      exec.planner_message = "No valid path";
    } else if (b == Behavior::INVALID_EMPTY_PATH) {
      exec.status = PlannerExecutionStatus::SUCCESS;
      exec.path.clear();
      exec.raw_action_terminal = "SUCCEEDED";
    } else {
      exec.status = PlannerExecutionStatus::PLANNER_FAILURE;
      exec.planner_error_code = 201;
      exec.raw_action_terminal = "ABORTED";
    }
    if (on_before_result) {on_before_result(send_count);}
    result(std::move(exec));
  }

  void cancel_goal(std::uint64_t query_id, CancelResponseCallback response) override
  {
    ++cancel_count;
    if (accept_cancel_only_.count(query_id)) {
      response(true);
      return;
    }
    auto it = pending_result_.find(query_id);
    if (it != pending_result_.end()) {
      response(true);
      auto cb = std::move(it->second);
      pending_result_.erase(it);
      PlannerExecutionResult exec;
      exec.status = PlannerExecutionStatus::CANCELED;
      exec.raw_action_terminal = "CANCELED";
      cb(std::move(exec));
      return;
    }
    response(false);
  }

  Behavior default_behavior_;
  std::vector<Behavior> behaviors;
  std::size_t send_count{};
  std::size_t cancel_count{};
  std::uint64_t last_query_id{};
  std::shared_ptr<const PlannerQueryRequest> last_request;
  std::function<void(std::size_t)> on_before_result;
  ResultCallback stale_result_;
  std::map<std::uint64_t, ResultCallback> pending_result_;
  std::map<std::uint64_t, std::shared_ptr<const PlannerQueryRequest>> pending_request_;
  std::set<std::uint64_t> accept_cancel_only_;
};

struct RosFixture
{
  Clock::time_point now{Clock::now()};
  std::shared_ptr<MapSnapshotStore> maps{std::make_shared<MapSnapshotStore>(FreshnessPolicy{})};
  std::shared_ptr<FrontierBatchStore> candidates;
  RosFrozenDecisionBundle bundle;

  explicit RosFixture(std::size_t m = 3U, std::uint64_t batch_id = 1U)
  {
    FrontierBatchAdapterConfig adapter;
    adapter.accepted_source_revisions = {kRevision};
    candidates = std::make_shared<FrontierBatchStore>(adapter);
    maps->receive_occupancy(make_occ(), 10 * kSecond, now);
    maps->receive_cost(make_cost(), 10 * kSecond, now);
    const auto cap = maps->capture(10 * kSecond);
    assert(cap.snapshot != nullptr);
    const auto adapted = candidates->receive(make_batch(m, batch_id));
    assert(adapted.batch != nullptr);
    JointSnapshotBuildRequest req;
    req.joint_snapshot_id = 101U;
    req.candidate_pool_snapshot_id = 201U;
    req.maps = cap.snapshot;
    req.batch = adapted.batch;
    req.required_source_revision = kRevision;
    req.max_candidates = m;
    req.unified_cost = {1.0, 0.0, 0.0, EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED, 0.0, 0.0, 1.0e-9};
    req.local_parameter_version = 9U;
    req.risk_configuration = {0.0, 65, {0.4, 0.2, 0.4}};
    req.map_evidence.claimed_status = SourceAssociationStatus::NOT_VERIFIED;
    FastCorridorWorkspace ws;
    const auto joint = build_joint_decision_snapshot(req, ws);
    assert(joint.snapshot != nullptr);
    const auto built = build_ros_frozen_decision_bundle(
      {joint.snapshot, 900U, 77U, 1U, 8U, make_planner(), now});
    assert(built.bundle.has_value());
    bundle = *built.bundle;
  }
};

std::shared_ptr<RealRosDecisionOracle> make_oracle(
  RosFixture & f, const std::shared_ptr<ScriptedTransport> & transport,
  double query_sec = 0.05, double cleanup_sec = 0.05,
  std::shared_ptr<std::atomic<std::size_t>> counter = nullptr,
  std::size_t limit = 100U)
{
  RealRosDecisionOracleConfig cfg;
  cfg.maps = f.maps;
  cfg.candidates = f.candidates;
  cfg.initial_bundle = f.bundle;
  cfg.current_planner = f.bundle.planner_configuration;
  cfg.current_local_parameter_version = 9U;
  cfg.transport_action_name = "/compute_path_to_pose";
  cfg.transport = transport;
  cfg.executor_config.server_wait_seconds = 0.05;
  cfg.executor_config.query_seconds = query_sec;
  cfg.executor_config.cleanup_seconds = cleanup_sec;
  cfg.executor_config.submission_counter = counter;
  cfg.executor_config.submission_limit = limit;
  cfg.cost_admission = {std::chrono::seconds(2), std::nullopt};
  cfg.risk_admission = {std::chrono::seconds(2)};
  cfg.query_wait_timeout = std::chrono::milliseconds(250);
  cfg.cleanup_wait_timeout = std::chrono::milliseconds(250);
  cfg.rolling_planner_matrix_enabled = true;
  cfg.full_plancost_rolling_decision_enabled = true;
  cfg.full_plancost_independent_enabled = true;
  return std::make_shared<RealRosDecisionOracle>(std::move(cfg));
}

DecisionResult run_ros(
  const std::shared_ptr<RealRosDecisionOracle> & oracle,
  std::size_t horizon = 8U)
{
  DecisionCycleConfig cfg;
  cfg.horizon = horizon;
  cfg.query_budget = 3U;
  cfg.dp_budget = 32U;
  cfg.cycle_duration = std::chrono::seconds(5);
  cfg.cost_max_age = std::chrono::seconds(2);
  cfg.full_plancost_rolling_decision = true;
  cfg.query_selection_policy = QuerySelectionPolicy::FULL_PLANCOST_DA_DIRECTION_V1;
  DecisionResult result;
  std::atomic<bool> done{false};
  std::thread worker([&]() {
      result = run_full_plancost_rolling_decision(*oracle, cfg, 77U);
      done.store(true);
    });
  const auto deadline = Clock::now() + std::chrono::seconds(5);
  while (!done.load() && Clock::now() < deadline) {
    oracle->ros_tick(Clock::now());
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  oracle->ros_request_stop();
  oracle->ros_tick(Clock::now());
  worker.join();
  return result;
}

void run_ros_a_group()
{
  auto classify_from_stores = [](
    std::function<void(RosFixture &)> mutate) -> RollingMapChangeDetail {
      RosFixture f(2U);
      mutate(f);
      const auto obs = observe_full_currency(
        *f.bundle.joint_snapshot, *f.maps, *f.candidates, 9U,
        f.bundle.planner_configuration, f.bundle.planner_configuration);
      const auto validity = to_rolling_decision_validity(obs);
      return validity.classify_detail();
    };

  // A01..A15 via real MapSnapshotStore -> observe_full_currency -> to_rolling_decision_validity
  assert(classify_from_stores([](RosFixture &) {}).classification == RollingMapChange::NO_CHANGE);
  assert(classify_from_stores([](RosFixture & f) {
    f.maps->receive_cost(make_cost(30U, 30U, 1.0, 0.0, 0.0, 0.0, "map", 99U), 11 * kSecond, Clock::now());
  }).classification == RollingMapChange::CONTENT_UPDATED);
  assert(classify_from_stores([](RosFixture & f) {
    f.maps->receive_occupancy(make_occ(30U, 30U, 1.0, 0.0, 0.0, 0.0, "map", 100), 11 * kSecond, Clock::now());
  }).classification == RollingMapChange::CONTENT_UPDATED);
  {
    const auto d = classify_from_stores([](RosFixture & f) {
        f.maps->receive_cost(make_cost(30U, 30U, 1.0, 0.0, 0.0, 0.0, "map", 99U), 11 * kSecond, Clock::now());
        f.maps->receive_occupancy(make_occ(30U, 30U, 1.0, 0.0, 0.0, 0.0, "map", 100), 11 * kSecond, Clock::now());
      });
    assert(d.classification == RollingMapChange::CONTENT_UPDATED &&
      d.occupancy_content_changed && d.cost_content_changed);
  }
  assert(classify_from_stores([](RosFixture & f) {
    f.maps->receive_cost(make_cost(32U, 30U), 11 * kSecond, Clock::now());
  }).classification == RollingMapChange::GEOMETRY_REBUILD_REQUIRED);
  assert(classify_from_stores([](RosFixture & f) {
    f.maps->receive_cost(make_cost(30U, 35U), 11 * kSecond, Clock::now());
  }).classification == RollingMapChange::GEOMETRY_REBUILD_REQUIRED);
  assert(classify_from_stores([](RosFixture & f) {
    f.maps->receive_occupancy(make_occ(40U, 40U), 11 * kSecond, Clock::now());
  }).classification == RollingMapChange::GEOMETRY_REBUILD_REQUIRED);
  assert(classify_from_stores([](RosFixture & f) {
    f.maps->receive_cost(make_cost(30U, 30U, 0.5), 11 * kSecond, Clock::now());
  }).classification == RollingMapChange::GEOMETRY_REBUILD_REQUIRED);
  assert(classify_from_stores([](RosFixture & f) {
    f.maps->receive_cost(make_cost(30U, 30U, 1.0, 2.0, -1.0), 11 * kSecond, Clock::now());
  }).classification == RollingMapChange::GEOMETRY_REBUILD_REQUIRED);
  assert(classify_from_stores([](RosFixture & f) {
    f.maps->receive_cost(make_cost(30U, 30U, 1.0, 0.0, 0.0, 0.3), 11 * kSecond, Clock::now());
  }).classification == RollingMapChange::GEOMETRY_REBUILD_REQUIRED);
  {
    const auto d = classify_from_stores([](RosFixture & f) {
        f.maps->receive_cost(make_cost(30U, 30U, 1.0, 0.0, 0.0, 0.0, "odom"), 11 * kSecond, Clock::now());
      });
    assert(d.classification == RollingMapChange::FRAME_OR_EPOCH_INVALID &&
      d.frame_mismatch && !d.cost_geometry_changed);
  }
  assert(classify_from_stores([](RosFixture & f) {
    f.maps->notify_time_reset();
    f.maps->receive_occupancy(make_occ(), 1 * kSecond, Clock::now());
    f.maps->receive_cost(make_cost(), 1 * kSecond, Clock::now());
  }).classification == RollingMapChange::FRAME_OR_EPOCH_INVALID);
  assert(classify_from_stores([](RosFixture & f) {
    f.maps->notify_time_reset();
  }).classification == RollingMapChange::SOURCE_INVALID);
  {
    const auto d = classify_from_stores([](RosFixture & f) {
        f.maps->receive_cost(make_cost(31U, 30U, 1.0, 0.0, 0.0, 0.0, "map", 99U), 11 * kSecond, Clock::now());
      });
    assert(d.classification == RollingMapChange::GEOMETRY_REBUILD_REQUIRED &&
      d.cost_geometry_changed && d.cost_content_changed);
  }
  {
    const auto d = classify_from_stores([](RosFixture & f) {
        f.maps->notify_time_reset();
        f.maps->receive_occupancy(make_occ(35U, 30U), 1 * kSecond, Clock::now());
        f.maps->receive_cost(make_cost(), 1 * kSecond, Clock::now());
      });
    assert(d.classification == RollingMapChange::FRAME_OR_EPOCH_INVALID &&
      d.occupancy_geometry_changed && d.epoch_mismatch);
  }

  // A16: Last planner query (#9 for M=3) triggers costmap resize before completion -> MAP_REBUILD_REQUIRED
  {
    RosFixture f(3U);
    auto transport = std::make_shared<ScriptedTransport>(ScriptedTransport::Behavior::SUCCESS);
    transport->on_before_result = [&](std::size_t count) {
        if (count == 9U) {
          f.maps->receive_cost(make_cost(33U, 30U), 12 * kSecond, Clock::now());
        }
      };
    auto oracle = make_oracle(f, transport);
    const auto res = run_ros(oracle);
    assert(res.full_plancost_status == FullPlancostDecisionStatus::MAP_REBUILD_REQUIRED);
    assert(res.selection_status == DecisionSelectionStatus::RESTART_REQUIRED);
    assert(!res.selected_first.has_value());
  }
}

void run_ros_c_group()
{
  // C01: Normal ROS oracle execution (M=3 -> 9 queries)
  {
    RosFixture f(3U);
    auto transport = std::make_shared<ScriptedTransport>(ScriptedTransport::Behavior::SUCCESS);
    auto oracle = make_oracle(f, transport);
    const auto res = run_ros(oracle);
    assert(res.full_plancost_status == FullPlancostDecisionStatus::DECISION_SELECTED);
    assert(res.selection_status == DecisionSelectionStatus::ONLINE_SELECTED);
    assert(res.submitted_q == 9U);
  }
  // C02: Explicit 208 NO_VALID_PATH -> TRUSTED_UNREACHABLE -> NO_SAFE_TARGET when all unreachable
  {
    RosFixture f(2U);
    auto transport = std::make_shared<ScriptedTransport>(ScriptedTransport::Behavior::NO_VALID_PATH_208);
    auto oracle = make_oracle(f, transport);
    const auto res = run_ros(oracle);
    assert(res.full_plancost_status == FullPlancostDecisionStatus::NO_SAFE_TARGET);
  }
  // C03: Ordinary planner failure -> UNKNOWN -> PARTIAL_MATRIX_UNUSABLE
  {
    RosFixture f(2U);
    auto transport = std::make_shared<ScriptedTransport>(ScriptedTransport::Behavior::PLANNER_FAILURE);
    auto oracle = make_oracle(f, transport);
    const auto res = run_ros(oracle);
    assert(res.full_plancost_status == FullPlancostDecisionStatus::PARTIAL_MATRIX_UNUSABLE);
  }
  // C04 & C08: Planner timeout -> cancel accepted + terminal CANCELED received before cleanup deadline -> cleanup confirmed
  {
    RosFixture f(2U);
    auto transport = std::make_shared<ScriptedTransport>(
      ScriptedTransport::Behavior::CANCEL_WITH_TERMINAL_ON_CANCEL);
    auto oracle = make_oracle(f, transport, 0.02, 0.15);
    const auto res = run_ros(oracle);
    assert(transport->cancel_count >= 1U);
    assert(res.full_plancost_status == FullPlancostDecisionStatus::PARTIAL_MATRIX_UNUSABLE);
    assert(res.selection_status != DecisionSelectionStatus::QUERY_CLEANUP_UNCONFIRMED);
  }
  // C05 & C15: Submission uncertain -> cleanup unconfirmed -> SAFETY_BLOCKED, blocks further submissions
  {
    RosFixture f(2U);
    auto transport = std::make_shared<ScriptedTransport>(ScriptedTransport::Behavior::THROW_ON_SEND);
    auto oracle = make_oracle(f, transport, 0.02, 0.02);
    const auto res = run_ros(oracle);
    assert(res.full_plancost_status == FullPlancostDecisionStatus::SAFETY_BLOCKED);
    assert(res.selection_status == DecisionSelectionStatus::QUERY_CLEANUP_UNCONFIRMED);
    assert(transport->send_count == 1U);
    assert(!oracle->confirm_cleanup(Clock::now() + std::chrono::milliseconds(10)));
  }
  // C06 & C09: Goal accepted, terminal never arrives -> cleanup timeout -> SAFETY_BLOCKED
  {
    RosFixture f(2U);
    auto transport = std::make_shared<ScriptedTransport>(ScriptedTransport::Behavior::HANG_FOREVER);
    auto oracle = make_oracle(f, transport, 0.02, 0.02);
    const auto res = run_ros(oracle);
    assert(res.full_plancost_status == FullPlancostDecisionStatus::SAFETY_BLOCKED);
    assert(res.selection_status == DecisionSelectionStatus::QUERY_CLEANUP_UNCONFIRMED);
  }
  // C07: Cancel accepted, terminal still never arrives -> cleanup unconfirmed -> SAFETY_BLOCKED
  {
    RosFixture f(2U);
    auto transport = std::make_shared<ScriptedTransport>(
      ScriptedTransport::Behavior::HANG_CANCEL_ACCEPTED_NO_TERMINAL);
    auto oracle = make_oracle(f, transport, 0.02, 0.02);
    const auto res = run_ros(oracle);
    assert(transport->cancel_count >= 1U);
    assert(res.full_plancost_status == FullPlancostDecisionStatus::SAFETY_BLOCKED);
    assert(res.selection_status == DecisionSelectionStatus::QUERY_CLEANUP_UNCONFIRMED);
  }
  // C10: Late callback on old query ignored cleanly
  {
    RosFixture f(2U);
    auto transport = std::make_shared<ScriptedTransport>(
      ScriptedTransport::Behavior::LATE_CALLBACK_ON_OLD_QUERY);
    auto oracle = make_oracle(f, transport);
    const auto res = run_ros(oracle);
    assert(res.full_plancost_status == FullPlancostDecisionStatus::DECISION_SELECTED);
    assert(res.submitted_q == 4U);
  }
  // C11 & C12: Request/Observation identity & endpoint mismatch
  {
    RosFixture f(2U);
    const auto req = build_frozen_planner_query(f.bundle, f.bundle.source_identity, {0U, 1U});
    assert(req.request.has_value());
    PlannerExecutionResult exec;
    exec.status = PlannerExecutionStatus::SUCCESS;
    exec.path_frame_id = "map";
    exec.path = {req.request->start.position, req.request->goal.position};
    exec.raw_action_terminal = "SUCCEEDED";
    CurrencyGatedPlannerResult gated;
    gated.result = adapt_planner_execution_result(*req.request, exec);
    gated.diagnostic_refined_cost = gated.result.refined_cost;
    gated.current_refined_cost = gated.result.refined_cost;
    gated.refined = true;
    FullCurrencyObservation ok_obs;
    ok_obs.status = FullCurrencyStatus::CURRENT;
    FrozenDecisionIdentity mismatched_id;
    mismatched_id.run_id = f.bundle.source_identity.run_id;
    mismatched_id.decision_id = f.bundle.source_identity.decision_id;
    mismatched_id.freeze_id = f.bundle.source_identity.freeze_id;
    mismatched_id.joint_snapshot_id = req.request->identity.joint_snapshot_id;
    mismatched_id.candidate_pool_snapshot_id = req.request->identity.candidate_pool_snapshot_id;
    mismatched_id.map_snapshot_id = req.request->identity.map_snapshot_id;
    mismatched_id.map_epoch = req.request->identity.map_epoch;
    mismatched_id.occupancy_content_version = req.request->identity.occupancy_content_version;
    mismatched_id.cost_content_version = req.request->identity.cost_content_version;
    mismatched_id.candidate_session_id = req.request->identity.candidate_session_id;
    mismatched_id.candidate_batch_id = req.request->identity.candidate_batch_id;
    mismatched_id.source_revision = req.request->identity.source_revision;
    mismatched_id.explorer_parameter_fingerprint = req.request->identity.parameter_fingerprint;
    mismatched_id.local_parameter_version = req.request->identity.local_parameter_version;
    mismatched_id.source_node_id = req.request->identity.source_node_id;
    mismatched_id.target_node_id = req.request->identity.target_node_id;
    mismatched_id.start = req.request->start.position;
    mismatched_id.goal = {999.0, 999.0};  // C12 wrong endpoint!
    mismatched_id.frame_id = "map";
    mismatched_id.planner = f.bundle.planner_configuration;
    const auto obs = build_planner_observation(
      *req.request, exec, gated, Clock::now(), Clock::now(), Clock::now(),
      mismatched_id, f.bundle.planner_configuration, ok_obs, ok_obs, ok_obs,
      CleanupStatus::CONFIRMED, true);
    assert(!obs.identity_compatible);
  }
  // C13: Invalid empty path on SUCCESS -> UNKNOWN -> PARTIAL_MATRIX_UNUSABLE
  {
    RosFixture f(2U);
    auto transport = std::make_shared<ScriptedTransport>(
      ScriptedTransport::Behavior::INVALID_EMPTY_PATH);
    auto oracle = make_oracle(f, transport);
    const auto res = run_ros(oracle);
    assert(res.full_plancost_status == FullPlancostDecisionStatus::PARTIAL_MATRIX_UNUSABLE);
  }
  // C14: Frame change after query 1 -> SAFETY_BLOCKED
  {
    RosFixture f(2U);
    auto transport = std::make_shared<ScriptedTransport>(ScriptedTransport::Behavior::SUCCESS);
    transport->on_before_result = [&](std::size_t count) {
        if (count == 1U) {
          f.maps->receive_cost(make_cost(30U, 30U, 1.0, 0.0, 0.0, 0.0, "odom"), 12 * kSecond, Clock::now());
        }
      };
    auto oracle = make_oracle(f, transport);
    const auto res = run_ros(oracle);
    assert(res.full_plancost_status == FullPlancostDecisionStatus::SAFETY_BLOCKED);
  }
}

void run_ros_d_group()
{
  RosFixture f(3U, 42U);
  RequestMsg req;
  req.session_id = "ros-v6-1-session";
  req.decision_id = 77U;
  req.batch_id = 42U;
  req.source_revision = kRevision;
  req.batch = make_batch(3U, 42U);
  req.parameter_fingerprint = req.batch.parameters.fingerprint_fnv1a64;
  req.source_indices = {0U, 1U, 2U};
  req.request_mode = RequestMsg::REQUEST_MODE_REFINEMENT;

  const auto first_cid = f.bundle.joint_snapshot->candidate_pool()->candidates().front().candidate_id;

  // D01: Normal typed result population
  {
    DecisionResult dr;
    dr.decision_id = 77U;
    dr.source_identity = f.bundle.source_identity;
    dr.selection_status = DecisionSelectionStatus::ONLINE_SELECTED;
    dr.stop_reason = DecisionStopReason::COMPLETED;
    dr.terminal_stage = DecisionTerminalStage::COMPLETED;
    dr.full_plancost_status = FullPlancostDecisionStatus::DECISION_SELECTED;
    dr.selected_first = first_cid;
    dr.selected_sequence = {first_cid};
    dr.effective_horizon = 1U;
    dr.solved_horizon = 1U;
    dr.submitted_q = 9U;
    const auto msg = populate_tag_ch2_decision_result_message(req, dr, "", f.bundle, true, true);
    assert(msg.status == ResultMsg::STATUS_ONLINE_SELECTED);
    assert(msg.full_plancost_status == ResultMsg::FULL_STATUS_DECISION_SELECTED);
    assert(msg.query_cleanup_confirmed);
    assert(msg.selected_source_index == 0U);
    assert(msg.selected_sequence_index == 0U);
    assert(msg.selected_goal.header.frame_id == "map");
    assert(msg.selected_goal.pose.position.x == 5.5);
  }

  // D11 & D12: Misleading reason keywords cannot override typed full_plancost_status
  {
    DecisionResult dr;
    dr.decision_id = 77U;
    dr.selection_status = DecisionSelectionStatus::NO_VALID_DECISION;
    dr.stop_reason = DecisionStopReason::HARD_INVALIDATION;
    dr.terminal_stage = DecisionTerminalStage::QUERY_SELECTION;
    dr.full_plancost_status = FullPlancostDecisionStatus::PARTIAL_MATRIX_UNUSABLE;
    dr.reason = "DECISION_SELECTED:MAP_REBUILD_REQUIRED:ONLINE_SELECTED:SAFETY_BLOCKED";
    const auto msg = populate_tag_ch2_decision_result_message(req, dr, "", f.bundle, true, true);
    assert(msg.full_plancost_status == ResultMsg::FULL_STATUS_PARTIAL_MATRIX_UNUSABLE);
    assert(msg.decision_reason_code == ResultMsg::REASON_PARTIAL_MATRIX_UNUSABLE);
    assert(!msg.recoverable_raw_cost_change);
  }

  // D13: Core claims DECISION_SELECTED, but ROS candidate resolution fails (or missing goal_point) -> SAFETY_BLOCKED!
  {
    DecisionResult dr;
    dr.decision_id = 77U;
    dr.selection_status = DecisionSelectionStatus::ONLINE_SELECTED;
    dr.stop_reason = DecisionStopReason::COMPLETED;
    dr.terminal_stage = DecisionTerminalStage::COMPLETED;
    dr.full_plancost_status = FullPlancostDecisionStatus::DECISION_SELECTED;
    dr.selected_first = 99999U;  // invalid candidate_id not in frozen pool
    const auto msg = populate_tag_ch2_decision_result_message(req, dr, "", f.bundle, true, true);
    assert(msg.status == ResultMsg::STATUS_NO_VALID_DECISION);
    assert(msg.full_plancost_status == ResultMsg::FULL_STATUS_SAFETY_BLOCKED);
    assert(msg.selected_goal.header.frame_id.empty());
  }
  {
    DecisionResult dr;
    dr.decision_id = 77U;
    dr.selection_status = DecisionSelectionStatus::ONLINE_SELECTED;
    dr.stop_reason = DecisionStopReason::COMPLETED;
    dr.terminal_stage = DecisionTerminalStage::COMPLETED;
    dr.full_plancost_status = FullPlancostDecisionStatus::DECISION_SELECTED;
    dr.selected_first = first_cid;
    auto bad_req = req;
    bad_req.batch.candidates.front().has_goal_point = false;
    const auto msg = populate_tag_ch2_decision_result_message(bad_req, dr, "", f.bundle, true, true);
    assert(msg.status == ResultMsg::STATUS_NO_VALID_DECISION);
    assert(msg.full_plancost_status == ResultMsg::FULL_STATUS_SAFETY_BLOCKED);
  }

  // C16: Unconfirmed cleanup -> query_cleanup_confirmed=false and FULL_STATUS_SAFETY_BLOCKED
  {
    DecisionResult dr;
    dr.decision_id = 77U;
    dr.selection_status = DecisionSelectionStatus::QUERY_CLEANUP_UNCONFIRMED;
    dr.stop_reason = DecisionStopReason::CLEANUP_UNCONFIRMED;
    dr.full_plancost_status = FullPlancostDecisionStatus::SAFETY_BLOCKED;
    const auto msg = populate_tag_ch2_decision_result_message(req, dr, "", f.bundle, false, true);
    assert(!msg.query_cleanup_confirmed);
    assert(msg.full_plancost_status == ResultMsg::FULL_STATUS_SAFETY_BLOCKED);
  }
}
}  // namespace

int main()
{
  run_ros_a_group();
  run_ros_c_group();
  run_ros_d_group();
  std::cout << "PASS tag_ch2_v6_1_ros_acceptance (ROS A01-A16, C01-C16, D01/D11-D13)\n";
  return 0;
}
