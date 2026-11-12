#include "tag_ch2_ros_adapter/tag_ch2_real_decision_oracle.hpp"

#include <atomic>
#include <chrono>
#include <functional>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>

namespace
{
using namespace tag_ch2;
using namespace tag_ch2::ros_adapter;
using Clock = std::chrono::steady_clock;
using Batch = frontier_exploration_ros2::msg::TagCh2FrontierBatch;
constexpr std::int64_t kSecond = 1000000000LL;
constexpr char kRevision[] = "43c2d60b926190d615670d38f7d765124f42b037";

void require(bool value, const std::string & reason)
{
  if (!value) {throw std::runtime_error(reason);}
}

nav_msgs::msg::OccupancyGrid occupancy(std::int8_t first = 0)
{
  nav_msgs::msg::OccupancyGrid value;
  value.header.frame_id = "map"; value.header.stamp.sec = 10;
  value.info.width = 30U; value.info.height = 30U; value.info.resolution = 1.0;
  value.info.origin.orientation.w = 1.0; value.data.assign(900U, 0); value.data.front() = first;
  return value;
}

nav2_msgs::msg::Costmap costmap(std::uint8_t first = 0U)
{
  nav2_msgs::msg::Costmap value;
  value.header.frame_id = "map"; value.header.stamp.sec = 10;
  value.metadata.size_x = 30U; value.metadata.size_y = 30U; value.metadata.resolution = 1.0;
  value.metadata.origin.orientation.w = 1.0; value.data.assign(900U, 0U); value.data.front() = first;
  return value;
}

Batch batch()
{
  Batch value;
  value.header.frame_id = "map"; value.header.stamp.sec = 10; value.schema_version = 2U;
  value.source_revision = kRevision; value.source_kind = "MAIN_FRONTIER_EXPLORER_POST_SUPPRESSION";
  value.session_id = "real-oracle"; value.batch_id = 1U;
  value.event_type = Batch::EVENT_NORMAL_SELECTION; value.outcome = Batch::OUTCOME_CANDIDATES_AVAILABLE;
  value.suppression_filter_executed = true; value.suppression_enabled = true;
  value.suppression_runtime_active = true; value.candidates_before_suppression = 3U;
  value.candidates_after_suppression = 3U; value.map_generation = 1U;
  value.decision_map_generation = 2U; value.costmap_generation = 3U;
  value.local_costmap_generation = 4U; value.robot_pose.position.x = 2.5;
  value.robot_pose.position.y = 2.5; value.robot_pose.orientation.w = 1.0;
  value.robot_pose_stamp.sec = 10; value.robot_pose_source = "test";
  value.parameters.schema_version = 1U; value.parameters.global_frame = "map";
  value.parameters.robot_base_frame = "base_footprint";
  value.parameters.fingerprint_fnv1a64 = formal_candidate_parameter_fingerprint(value.parameters);
  for (std::size_t index = 0U; index < 3U; ++index) {
    frontier_exploration_ros2::msg::TagCh2FrontierCandidate candidate;
    candidate.source_index = static_cast<std::uint32_t>(index);
    candidate.pre_suppression_source_index = static_cast<std::uint32_t>(index);
    candidate.centroid.x = 5.5 + 2.0 * static_cast<double>(index); candidate.centroid.y = 5.5;
    candidate.center_point = candidate.centroid; candidate.has_goal_point = true;
    candidate.goal_point = candidate.centroid; candidate.size = static_cast<std::int32_t>(5U + index);
    value.candidates.push_back(candidate);
  }
  return value;
}

PlannerConfigurationIdentity planner(const std::string & action = "/compute_path_to_pose")
{
  return {action, "NonDefaultGrid", false, "frozen-planner-config", "synthetic-test", 7U};
}

class FakeTransport final : public PlannerActionTransport
{
public:
  enum class Mode {SUCCESS, HANG};
  explicit FakeTransport(Mode mode) : mode_(mode) {}

  bool server_ready() const override {return true;}
  void send_goal(std::shared_ptr<const PlannerQueryRequest> request, std::uint64_t query_id,
    GoalResponseCallback goal, ResultCallback result) override
  {
    ++send_count; last_request = request; goal(true);
    if (mode_ == Mode::SUCCESS) {
      PlannerExecutionResult execution;
      execution.status = PlannerExecutionStatus::SUCCESS;
      execution.path_frame_id = request->start.frame_id;
      execution.path = {request->start.position,
        {request->start.position.x + 0.5, request->start.position.y + 2.0}, request->goal.position};
      execution.planner_error_code = 0; execution.planner_message = "deterministic detour";
      result(std::move(execution));
    } else {
      pending_query_id = query_id;
    }
  }
  void cancel_goal(std::uint64_t, CancelResponseCallback) override {++cancel_count;}

  Mode mode_;
  std::size_t send_count{};
  std::size_t cancel_count{};
  std::uint64_t pending_query_id{};
  std::shared_ptr<const PlannerQueryRequest> last_request;
};

struct Fixture
{
  Clock::time_point now{Clock::now()};
  std::shared_ptr<MapSnapshotStore> maps{std::make_shared<MapSnapshotStore>()};
  std::shared_ptr<FrontierBatchStore> candidates;
  RosFrozenDecisionBundle bundle;

  Fixture()
  {
    FrontierBatchAdapterConfig adapter; adapter.accepted_source_revisions = {kRevision};
    candidates = std::make_shared<FrontierBatchStore>(adapter);
    maps->receive_occupancy(occupancy(), 10 * kSecond, now);
    maps->receive_cost(costmap(), 10 * kSecond, now);
    const auto captured = maps->capture(10 * kSecond);
    require(captured.snapshot != nullptr, "fixture map capture failed");
    const auto adapted = candidates->receive(batch());
    require(adapted.batch != nullptr, "fixture candidate adaptation failed");
    JointSnapshotBuildRequest request;
    request.joint_snapshot_id = 101U; request.candidate_pool_snapshot_id = 201U;
    request.maps = captured.snapshot; request.batch = adapted.batch; request.required_source_revision = kRevision;
    request.max_candidates = 3U; request.unified_cost = {1.0, 0.0, 0.0,
      EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED, 0.0, 0.0, 1.0e-9};
    request.local_parameter_version = 9U; request.risk_configuration = {0.0, 65, {0.4, 0.2, 0.4}};
    request.map_evidence.claimed_status = SourceAssociationStatus::NOT_VERIFIED;
    FastCorridorWorkspace workspace;
    const auto snapshot = build_joint_decision_snapshot(request, workspace);
    require(snapshot.snapshot != nullptr, "fixture joint snapshot failed");
    const auto built = build_ros_frozen_decision_bundle(
      {snapshot.snapshot, 900U, 77U, 1U, 1U, planner(), now});
    require(built.bundle.has_value(), "fixture frozen bundle failed");
    bundle = *built.bundle;
  }
};

DecisionCycleConfig cycle_config()
{
  DecisionCycleConfig config;
  config.query_budget = 1U; config.dp_budget = 32U; config.phase1_alpha = 1.0;
  config.horizon = 1U; config.max_refreezes = 0U; config.prepare_duration = std::chrono::seconds(1);
  config.cycle_duration = std::chrono::seconds(2); config.cost_max_age = std::chrono::seconds(1);
  return config;
}

std::shared_ptr<RealRosDecisionOracle> make_oracle(
  Fixture & fixture, const std::shared_ptr<FakeTransport> & transport,
  std::function<void()> before_delivery = {}, const std::string & transport_action = "/compute_path_to_pose")
{
  RealRosDecisionOracleConfig config;
  config.maps = fixture.maps; config.candidates = fixture.candidates; config.initial_bundle = fixture.bundle;
  config.current_planner = fixture.bundle.planner_configuration;
  config.current_local_parameter_version = 9U; config.transport_action_name = transport_action;
  config.transport = transport; config.executor_config = {0.01, 0.01, 0.01};
  config.cost_admission = {std::chrono::seconds(1), std::nullopt};
  config.risk_admission = {std::chrono::seconds(1)};
  config.query_wait_timeout = std::chrono::milliseconds(250);
  config.cleanup_wait_timeout = std::chrono::milliseconds(250);
  config.before_result_delivery = std::move(before_delivery);
  return std::make_shared<RealRosDecisionOracle>(std::move(config));
}

DecisionResult run_with_ros(const std::shared_ptr<RealRosDecisionOracle> & oracle,
  const DecisionCycleConfig & config)
{
  DecisionResult result;
  std::exception_ptr failure;
  std::atomic<bool> done{false};
  std::thread worker([&] {
      try {result = run_decision_cycle(*oracle, config, 77U);}
      catch (...) {failure = std::current_exception();}
      done.store(true);
    });
  const auto deadline = Clock::now() + std::chrono::seconds(2);
  while (!done.load() && Clock::now() < deadline) {
    oracle->ros_tick(Clock::now());
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  if (!done.load()) {oracle->ros_request_stop();}
  while (!done.load() && Clock::now() < deadline + std::chrono::seconds(1)) {
    oracle->ros_tick(Clock::now());
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  require(done.load(), "decision worker did not terminate under bounded ROS pumping");
  worker.join();
  if (failure) {std::rethrow_exception(failure);}
  return result;
}
}  // namespace

int main()
{
  unsigned passed = 0U;
  const auto test = [&passed](const char * name, const std::function<void()> & body) {
      body(); ++passed; std::cout << "PASS " << name << '\n';
    };
  try {
    test("B1_success_admission_updates_working_matrix", []() {
      Fixture fixture; const auto transport = std::make_shared<FakeTransport>(FakeTransport::Mode::SUCCESS);
      const auto result = run_with_ros(make_oracle(fixture, transport), cycle_config());
      require(transport->send_count == 1U && transport->last_request &&
        transport->last_request->planner_id == "NonDefaultGrid" && !transport->last_request->use_start,
        "frozen non-default planner configuration was not sent");
      require(result.submitted_q == 1U && result.query_trace.size() == 1U &&
        result.query_trace.front().submitted &&
        result.query_trace.front().original_b3_status == OracleB3Status::SUCCESS &&
        result.query_trace.front().admission_kind == AdmissionKind::B3_CURRENT &&
        result.query_trace.front().admission_accepted && result.query_trace.front().cost_after &&
        result.cost_update_trace.size() == 1U &&
        result.cost_update_trace.front().cost_before != result.cost_update_trace.front().cost_after &&
        result.cost_update_trace.front().matrix_revision == 1U && result.dp_solver_count > 0U &&
        result.selection_status == DecisionSelectionStatus::ONLINE_SELECTED && result.selected_first.has_value(),
        "successful action did not enter Admission, C_work, and final DP");
    });
    test("B2_success_occupancy_change_online_estimate", []() {
      Fixture fixture; std::function<void()> mutate;
      const auto oracle = make_oracle(fixture,
        std::make_shared<FakeTransport>(FakeTransport::Mode::SUCCESS), [&] {mutate();});
      mutate = [&] {oracle->ros_receive_occupancy(occupancy(42), 10 * kSecond,
          Clock::now());};
      const auto result = run_with_ros(oracle, cycle_config());
      require(result.submitted_q == 1U && result.query_trace.size() == 1U &&
        result.query_trace.front().original_b3_status == OracleB3Status::SUCCESS &&
        result.query_trace.front().admission_kind == AdmissionKind::ONLINE_ESTIMATE &&
        result.query_trace.front().admission_accepted && result.cost_update_trace.size() == 1U &&
        result.selection_status == DecisionSelectionStatus::ONLINE_SELECTED,
        "SUCCESS plus use-time occupancy-only change was not admitted as ONLINE_ESTIMATE");
    });
    test("B3_costmap_change_hard_invalidates", []() {
      Fixture fixture; std::function<void()> mutate;
      const auto oracle = make_oracle(fixture,
        std::make_shared<FakeTransport>(FakeTransport::Mode::SUCCESS), [&] {mutate();});
      mutate = [&] {oracle->ros_receive_cost(costmap(99U), 10 * kSecond, Clock::now());};
      const auto result = run_with_ros(oracle, cycle_config());
      require(result.submitted_q == 1U && result.cost_update_trace.empty() &&
        result.stop_reason == DecisionStopReason::HARD_INVALIDATION && !result.selected_first,
        "raw Costmap change did not block online cost and final target");
    });
    test("B4_transport_endpoint_mismatch_rejects_before_send", []() {
      Fixture fixture; const auto transport = std::make_shared<FakeTransport>(FakeTransport::Mode::SUCCESS);
      const auto result = run_with_ros(make_oracle(fixture, transport, {}, "/different_action"), cycle_config());
      require(transport->send_count == 0U && result.submitted_q == 0U &&
        result.stop_reason == DecisionStopReason::ACTION_FAILURE,
        "planner endpoint mismatch attempted an action or consumed B_q");
    });
    test("B5_unconfirmed_cleanup_is_terminal", []() {
      Fixture fixture; const auto transport = std::make_shared<FakeTransport>(FakeTransport::Mode::HANG);
      const auto result = run_with_ros(make_oracle(fixture, transport), cycle_config());
      require(transport->send_count == 1U && transport->cancel_count == 1U && result.submitted_q == 1U &&
        result.selection_status == DecisionSelectionStatus::QUERY_CLEANUP_UNCONFIRMED &&
        result.stop_reason == DecisionStopReason::CLEANUP_UNCONFIRMED && !result.selected_first,
        "unconfirmed cleanup did not remain terminal and non-dispatchable");
    });
    test("B6_same_context_budget_is_not_reissued", []() {
      Fixture fixture; std::function<void()> mutate;
      const auto transport = std::make_shared<FakeTransport>(FakeTransport::Mode::SUCCESS);
      const auto oracle = make_oracle(fixture, transport, [&] {mutate();});
      mutate = [&] {oracle->ros_receive_occupancy(occupancy(7), 10 * kSecond, Clock::now());};
      const auto result = run_with_ros(oracle, cycle_config());
      require(transport->send_count == 1U && result.submitted_q == 1U &&
        result.phase1_used == 1U && result.refreeze_count == 0U,
        "occupancy update created a new logical decision budget");
    });
    test("B7_stop_drains_undispatched_command", []() {
      Fixture fixture; const auto transport = std::make_shared<FakeTransport>(FakeTransport::Mode::SUCCESS);
      const auto oracle = make_oracle(fixture, transport);
      std::optional<OracleQueryResponse> response;
      std::thread worker([&] {
        response = oracle->submit_query({0U, 1U}, fixture.bundle.source_identity, Clock::now());
      });
      const auto deadline = Clock::now() + std::chrono::milliseconds(250);
      while (oracle->ros_idle() && Clock::now() < deadline) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
      }
      require(!oracle->ros_idle(), "query was not actually queued before stop");
      oracle->ros_request_stop();
      worker.join();
      require(response && response->state == OracleQueryState::NOT_SUBMITTED &&
        !response->query_submitted && transport->send_count == 0U && oracle->ros_idle(),
        "stop did not notify and drain the undispatched query without a submission");
    });
  } catch (const std::exception & error) {
    std::cerr << "FAIL after " << passed << " cases: " << error.what() << '\n';
    return 1;
  }
  require(passed == 7U, "not all RealRosDecisionOracle cases ran");
  std::cout << "RealRosDecisionOracle tests passed: 7/7\n";
  return 0;
}
