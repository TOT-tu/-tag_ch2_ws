#include "tag_ch2_ros_adapter/tag_ch2_real_decision_oracle.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_real_decision_probe_support.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <functional>
#include <fstream>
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

void write_json_file(const std::string & path, const std::string & json)
{
  std::ofstream out(path, std::ios::trunc);
  require(out.good(), "failed to open JSON evidence file: " + path);
  out << json << '\n';
  require(out.good(), "failed to write JSON evidence file: " + path);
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

Batch batch(std::size_t candidate_count = 3U)
{
  Batch value;
  value.header.frame_id = "map"; value.header.stamp.sec = 10; value.schema_version = 2U;
  value.source_revision = kRevision; value.source_kind = "MAIN_FRONTIER_EXPLORER_POST_SUPPRESSION";
  value.session_id = "real-oracle"; value.batch_id = 1U;
  value.event_type = Batch::EVENT_NORMAL_SELECTION; value.outcome = Batch::OUTCOME_CANDIDATES_AVAILABLE;
  value.suppression_filter_executed = true; value.suppression_enabled = true;
  value.suppression_runtime_active = true;
  value.candidates_before_suppression = static_cast<std::uint32_t>(candidate_count);
  value.candidates_after_suppression = static_cast<std::uint32_t>(candidate_count); value.map_generation = 1U;
  value.decision_map_generation = 2U; value.costmap_generation = 3U;
  value.local_costmap_generation = 4U; value.robot_pose.position.x = 2.5;
  value.robot_pose.position.y = 2.5; value.robot_pose.orientation.w = 1.0;
  value.robot_pose_stamp.sec = 10; value.robot_pose_source = "test";
  value.parameters.schema_version = 1U; value.parameters.global_frame = "map";
  value.parameters.robot_base_frame = "base_footprint";
  value.parameters.fingerprint_fnv1a64 = formal_candidate_parameter_fingerprint(value.parameters);
  for (std::size_t index = 0U; index < candidate_count; ++index) {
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
  enum class Mode {SUCCESS, FAILURE, NO_VALID_PATH_208, NO_VALID_PATH_ZERO, HANG, DELAY};
  explicit FakeTransport(Mode mode) : mode_(mode) {}

  bool server_ready() const override {return true;}
  void send_goal(std::shared_ptr<const PlannerQueryRequest> request, std::uint64_t query_id,
    GoalResponseCallback goal, ResultCallback result) override
  {
    ++send_count; sent_query_ids.push_back(query_id);
    ++active_count; max_active_count = std::max(max_active_count, active_count);
    last_request = request; goal(true);
    if (mode_ == Mode::SUCCESS || mode_ == Mode::FAILURE ||
      mode_ == Mode::NO_VALID_PATH_208 || mode_ == Mode::NO_VALID_PATH_ZERO) {
      PlannerExecutionResult execution;
      execution.status = mode_ == Mode::SUCCESS ? PlannerExecutionStatus::SUCCESS :
        (mode_ == Mode::FAILURE ? PlannerExecutionStatus::PLANNER_FAILURE :
        PlannerExecutionStatus::NO_VALID_PATH);
      execution.path_frame_id = request->start.frame_id;
      if (mode_ == Mode::SUCCESS) {
        execution.path = {request->start.position,
          {request->start.position.x + 0.5, request->start.position.y + detour_y}, request->goal.position};
      }
      if (mode_ != Mode::SUCCESS) {execution.path.clear();}
      execution.planner_error_code = mode_ == Mode::NO_VALID_PATH_208 ? 208 : 0;
      execution.raw_action_terminal = mode_ == Mode::NO_VALID_PATH_208 ||
        mode_ == Mode::NO_VALID_PATH_ZERO ? "ABORTED" : "";
      execution.planner_message = mode_ == Mode::NO_VALID_PATH_208 ||
        mode_ == Mode::NO_VALID_PATH_ZERO ?
        "No valid path" : "deterministic detour";
      result(std::move(execution));
      --active_count;
    } else if (mode_ == Mode::DELAY) {
      pending_result = std::move(result);
      pending_request = request;
      pending_query_id = query_id;
    } else {
      pending_query_id = query_id;
    }
  }
  void release_delayed()
  {
    if (!pending_result) {return;}
    const auto completed_id = pending_query_id;
    PlannerExecutionResult execution;
    execution.status = PlannerExecutionStatus::SUCCESS;
    execution.path_frame_id = pending_request->start.frame_id;
    execution.path = {pending_request->start.position,
      {pending_request->start.position.x + 0.5, pending_request->start.position.y + detour_y},
      pending_request->goal.position};
    auto callback = std::move(pending_result);
    pending_request.reset(); --active_count;
    callback(std::move(execution));
    ++completion_count; completed_query_ids.push_back(completed_id);
  }
  void cancel_goal(std::uint64_t, CancelResponseCallback) override {++cancel_count;}

  Mode mode_;
  std::size_t send_count{};
  std::size_t cancel_count{};
  std::uint64_t pending_query_id{};
  std::shared_ptr<const PlannerQueryRequest> last_request;
  double detour_y{2.0};
  ResultCallback pending_result;
  std::shared_ptr<const PlannerQueryRequest> pending_request;
  std::size_t active_count{};
  std::size_t max_active_count{};
  std::size_t completion_count{};
  std::vector<std::uint64_t> sent_query_ids;
  std::vector<std::uint64_t> completed_query_ids;
};

struct Fixture
{
  Clock::time_point now{Clock::now()};
  std::shared_ptr<MapSnapshotStore> maps{std::make_shared<MapSnapshotStore>()};
  std::shared_ptr<FrontierBatchStore> candidates;
  RosFrozenDecisionBundle bundle;

  explicit Fixture(std::size_t candidate_count = 3U)
  {
    FrontierBatchAdapterConfig adapter; adapter.accepted_source_revisions = {kRevision};
    candidates = std::make_shared<FrontierBatchStore>(adapter);
    maps->receive_occupancy(occupancy(), 10 * kSecond, now);
    maps->receive_cost(costmap(), 10 * kSecond, now);
    const auto captured = maps->capture(10 * kSecond);
    require(captured.snapshot != nullptr, "fixture map capture failed");
    const auto adapted = candidates->receive(batch(candidate_count));
    require(adapted.batch != nullptr, "fixture candidate adaptation failed");
    JointSnapshotBuildRequest request;
    request.joint_snapshot_id = 101U; request.candidate_pool_snapshot_id = 201U;
    request.maps = captured.snapshot; request.batch = adapted.batch; request.required_source_revision = kRevision;
    request.max_candidates = candidate_count; request.unified_cost = {1.0, 0.0, 0.0,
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

DecisionCycleConfig multi_cycle_config()
{
  auto config = cycle_config();
  config.query_budget = 2U;
  config.phase1_alpha = 0.4;
  config.horizon = 2U;
  return config;
}

std::shared_ptr<RealRosDecisionOracle> make_oracle(
  Fixture & fixture, const std::shared_ptr<FakeTransport> & transport,
  std::function<void()> before_delivery = {}, const std::string & transport_action = "/compute_path_to_pose",
  std::function<void(std::size_t)> before_currency_observation = {}, bool baseline_fallback = false,
  bool lightweight = false, bool rolling = false, bool full_plancost_rolling = false)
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
  config.before_currency_observation = std::move(before_currency_observation);
  config.baseline_fallback = baseline_fallback;
  config.lightweight_raw_cost_currency_enabled = lightweight;
  config.rolling_planner_matrix_enabled = rolling;
  config.full_plancost_rolling_decision_enabled = full_plancost_rolling;
  return std::make_shared<RealRosDecisionOracle>(std::move(config));
}

DecisionResult run_with_ros(const std::shared_ptr<RealRosDecisionOracle> & oracle,
  const DecisionCycleConfig & config, std::function<void()> tick_hook = {},
  bool full_plancost_rolling = false)
{
  DecisionResult result;
  std::exception_ptr failure;
  std::atomic<bool> done{false};
  std::thread worker([&] {
      try {
        result = full_plancost_rolling ?
          run_full_plancost_rolling_decision(*oracle, config, 77U) :
          run_decision_cycle(*oracle, config, 77U);
      }
      catch (...) {failure = std::current_exception();}
      done.store(true);
    });
  const auto deadline = Clock::now() + std::chrono::seconds(2);
  while (!done.load() && Clock::now() < deadline) {
    oracle->ros_tick(Clock::now());
    if (tick_hook) {tick_hook();}
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  if (!done.load()) {oracle->ros_request_stop();}
  while (!done.load() && Clock::now() < deadline + std::chrono::seconds(1)) {
    oracle->ros_tick(Clock::now());
    if (tick_hook) {tick_hook();}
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
  struct CaseEvidence {
    const char * id; bool pass; std::size_t submissions; std::size_t admissions; bool phase2;
    std::vector<std::size_t> initial_sequence; std::vector<std::size_t> updated_sequence;
    std::size_t matrix_revision_before{}; std::size_t matrix_revision_after{};
    std::size_t phase2_candidate_count{}; const char * selection_mode{""};
    bool ranking_verified{}; std::size_t max_inflight{}; const char * b3_status{""};
    std::size_t completion_count{};
    std::vector<std::uint64_t> sent_query_ids;
    std::vector<std::uint64_t> completed_query_ids;
  };
  std::vector<CaseEvidence> cases;
  const auto test = [&passed](const char * name, const std::function<void()> & body) {
      body(); ++passed; std::cout << "PASS " << name << '\n';
    };
  try {
    test("LW_T2_real_oracle_raw_update_working_final_dp", []() {
      Fixture fixture; std::shared_ptr<RealRosDecisionOracle> oracle;
      const auto transport = std::make_shared<FakeTransport>(FakeTransport::Mode::SUCCESS);
      oracle = make_oracle(fixture, transport, [&] {
        oracle->ros_receive_cost(costmap(99U), 10 * kSecond, Clock::now());
      }, "/compute_path_to_pose", {}, false, true);
      const auto result = run_with_ros(oracle, cycle_config());
      require(result.submitted_q == 1 && result.cost_update_trace.size() == 1 &&
        result.query_trace.front().admission_kind == AdmissionKind::LIGHTWEIGHT_NONCERTIFIED_ESTIMATE &&
        result.query_trace.front().admission_accepted && result.selected_first &&
        result.selection_status == DecisionSelectionStatus::ONLINE_SELECTED &&
        result.final_adopted_dp_matrix_kind == "WORKING" &&
        result.evidence_level != DecisionEvidenceLevel::B3_OBSERVABLE_CURRENT,
        "Raw-only production result failed to reach working matrix and final DP");
      const auto diagnostics = oracle->query_diagnostics();
      require(!diagnostics.empty() && diagnostics.front().at_use->raw_cost_changed &&
        diagnostics.front().admission->admission == CostAdmission::LIGHTWEIGHT_NONCERTIFIED_ESTIMATE,
        "Raw truth or noncertified qualification lost");
    });
    test("LW_T4_normal_mode_equivalence", []() {
      Fixture a, b;
      const auto strict = run_with_ros(make_oracle(a,
        std::make_shared<FakeTransport>(FakeTransport::Mode::SUCCESS)), cycle_config());
      const auto light = run_with_ros(make_oracle(b,
        std::make_shared<FakeTransport>(FakeTransport::Mode::SUCCESS), {},
        "/compute_path_to_pose", {}, false, true), cycle_config());
      require(strict.selected_first == light.selected_first && strict.submitted_q == light.submitted_q &&
        strict.dp_solver_count == light.dp_solver_count &&
        strict.final_matrix_revision == light.final_matrix_revision,
        "unchanged inputs changed query or DP behavior");
    });
    test("LW_initial_freeze_and_frozen_risk_with_raw_only", []() {
      Fixture fixture;
      fixture.maps->receive_cost(costmap(99U), 10 * kSecond, Clock::now());
      const auto transport = std::make_shared<FakeTransport>(FakeTransport::Mode::SUCCESS);
      const auto oracle = make_oracle(fixture, transport, {}, "/compute_path_to_pose", {}, false, true);
      auto config = cycle_config(); config.query_budget = 3; config.phase1_alpha = 0.4;
      const auto result = run_with_ros(oracle, config);
      require(result.selected_first && result.submitted_q > 0 && result.submitted_q <= 3 &&
        result.refreeze_count == 0 && result.dp_solver_count <= 32,
        "Raw-only initial freeze or risk/pre-submit qualification blocked");
      require(std::any_of(result.query_trace.begin(), result.query_trace.end(), [](const auto & q) {
        return q.admission_kind == AdmissionKind::LIGHTWEIGHT_NONCERTIFIED_ESTIMATE && q.admission_accepted;
      }), "Raw-only estimate not actually admitted");
    });
    test("LW_final_output_never_promotes_old_B3_to_current", []() {
      Fixture fixture;
      fixture.maps->receive_cost(costmap(0U), 10 * kSecond, Clock::now());
      const auto oracle = make_oracle(fixture,
        std::make_shared<FakeTransport>(FakeTransport::Mode::SUCCESS), {},
        "/compute_path_to_pose", [&](std::size_t index) {
          if (index >= 2U) fixture.maps->receive_cost(costmap(55U), 10 * kSecond, Clock::now());
        }, false, true);
      const auto result = run_with_ros(oracle, cycle_config());
      require(result.selected_first && result.lightweight_noncertified_output &&
        result.evidence_level != DecisionEvidenceLevel::B3_OBSERVABLE_CURRENT,
        "final Raw-only update left a strict CURRENT output label");
    });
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
    test("P0_no_valid_path_requires_nav2_208_and_aborted", []() {
      Fixture trusted_fixture;
      const auto trusted = run_with_ros(make_oracle(trusted_fixture,
        std::make_shared<FakeTransport>(FakeTransport::Mode::NO_VALID_PATH_208)), cycle_config());
      require(!trusted.query_trace.empty() &&
        trusted.query_trace.front().original_b3_status == OracleB3Status::FAILURE &&
        trusted.query_trace.front().failure_kind == OracleFailureKind::TRUSTED_EXPLICIT_UNREACHABLE &&
        trusted.query_trace.front().admission_kind == AdmissionKind::NO_RESULT,
        "Nav2 208 ABORTED no-path was not admitted as trusted explicit unreachable");

      Fixture untrusted_fixture;
      const auto untrusted = run_with_ros(make_oracle(untrusted_fixture,
        std::make_shared<FakeTransport>(FakeTransport::Mode::FAILURE)), cycle_config());
      require(!untrusted.query_trace.empty() &&
        untrusted.query_trace.front().failure_kind == OracleFailureKind::SERVICE_ERROR,
        "ordinary planner failure was incorrectly promoted to trusted no-path");

      Fixture zero_code_fixture;
      const auto zero_code = run_with_ros(make_oracle(zero_code_fixture,
        std::make_shared<FakeTransport>(FakeTransport::Mode::NO_VALID_PATH_ZERO)), cycle_config());
      require(!zero_code.query_trace.empty() &&
        zero_code.query_trace.front().failure_kind == OracleFailureKind::UNTRUSTED_FAILURE,
        "NO_VALID_PATH with error code 0 was incorrectly trusted");
    });
    test("P1_real_oracle_rolling_raw_cost_estimate", []() {
      Fixture fixture; std::shared_ptr<RealRosDecisionOracle> oracle;
      const auto transport = std::make_shared<FakeTransport>(FakeTransport::Mode::SUCCESS);
      oracle = make_oracle(fixture, transport, [&] {
        oracle->ros_receive_cost(costmap(91U), 10 * kSecond, Clock::now());
      }, "/compute_path_to_pose", {}, false, false, true);
      const auto result = run_with_ros(oracle, cycle_config());
      require(result.submitted_q == 1U && result.query_trace.size() == 1U &&
        result.query_trace.front().admission_kind == AdmissionKind::ONLINE_ESTIMATE &&
        result.query_trace.front().admission_accepted && result.cost_update_trace.size() == 1U &&
        result.selection_status == DecisionSelectionStatus::ONLINE_SELECTED,
        "rolling Raw-only production result was not admitted as an online estimate");
      const auto diagnostics = oracle->query_diagnostics();
      require(!diagnostics.empty() && diagnostics.front().at_use->raw_cost_changed &&
        diagnostics.front().admission->admission == CostAdmission::ONLINE_ESTIMATE,
        "rolling Raw-only result lost final Currency or admission evidence");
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
    test("V5_full_plancost_rolling_entry_accepts_content_change", []() {
      Fixture fixture; std::shared_ptr<RealRosDecisionOracle> oracle;
      oracle = make_oracle(fixture,
        std::make_shared<FakeTransport>(FakeTransport::Mode::SUCCESS), [&] {
          oracle->ros_receive_occupancy(occupancy(43), 10 * kSecond, Clock::now());
        }, "/compute_path_to_pose", {}, false, false, true, true);
      auto config = cycle_config();
      config.query_selection_policy = QuerySelectionPolicy::FULL_PLANCOST_DP_V1;
      const auto result = run_with_ros(oracle, config, {}, true);
      require(result.submitted_q == result.expected_relation_count &&
        result.query_trace.size() == result.expected_relation_count &&
        result.query_trace.front().admission_kind == AdmissionKind::ONLINE_ESTIMATE &&
        result.query_trace.front().admission_accepted &&
        result.selection_status == DecisionSelectionStatus::ONLINE_SELECTED,
        "V5 FULL_PLANCOST rolling entry did not admit a content-only update");
      const auto diagnostics = oracle->query_diagnostics();
      require(!diagnostics.empty() && diagnostics.front().admission &&
        diagnostics.front().admission->admission ==
        CostAdmission::ONLINE_ESTIMATE,
        "V5 FULL_PLANCOST content update was not classified as ONLINE_ESTIMATE");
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
    test("T1_raw_cost_currency_diagnostic", []() {
      Fixture fixture; const auto oracle = make_oracle(fixture,
        std::make_shared<FakeTransport>(FakeTransport::Mode::SUCCESS));
      require(oracle->acquire_initial_freeze().has_value(), "initial freeze missing");
      oracle->ros_receive_cost(costmap(99U), 10 * kSecond, Clock::now());
      const auto observed = oracle->observe_currency(fixture.bundle.source_identity, Clock::now());
      const auto records = oracle->currency_diagnostics();
      require(observed.hard_invalid() && !records.empty() && records.back().full &&
        records.back().full->raw_cost_changed && records.back().decision.hard_invalid(),
        "raw Costmap diagnostic did not preserve same-observation hard invalidation");
    });
    test("T1_pre_submit_raw_currency_propagates", []() {
      Fixture fixture;
      const auto transport = std::make_shared<FakeTransport>(FakeTransport::Mode::SUCCESS);
      const auto oracle = make_oracle(fixture, transport);
      require(oracle->acquire_initial_freeze().has_value(), "initial freeze missing");
      oracle->ros_receive_cost(costmap(99U), 10 * kSecond, Clock::now());
      std::optional<OracleQueryResponse> response;
      std::thread worker([&] {
        response = oracle->submit_query({0U, 1U}, fixture.bundle.source_identity, Clock::now());
      });
      const auto deadline = Clock::now() + std::chrono::milliseconds(250);
      while (!response && Clock::now() < deadline) {
        oracle->ros_tick(Clock::now());
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
      }
      worker.join();
      require(response && !response->query_submitted && response->state == OracleQueryState::NOT_SUBMITTED &&
        response->currency.raw_cost_changed && response->currency.hard_invalid() &&
        transport->send_count == 0U,
        "pre-submit raw-only currency was not propagated through the production Oracle response");
    });
    test("T2_occupancy_only_currency_diagnostic", []() {
      FullCurrencyObservation full;
      full.status = FullCurrencyStatus::STALE;
      full.occupancy_changed = true;
      const auto bridge = convert_full_currency(full);
      require(!bridge.decision.hard_invalid() && bridge.decision.occupancy_changed &&
        !bridge.decision.raw_cost_changed && !bridge.decision.candidate_changed,
        "production bridge upgraded pure occupancy-only currency to hard invalidation");
    });
    test("T2_baseline_initial_qualification", []() {
      Fixture raw_fixture;
      raw_fixture.maps->receive_cost(costmap(77U), 10 * kSecond, Clock::now());
      const auto raw_oracle = make_oracle(raw_fixture,
        std::make_shared<FakeTransport>(FakeTransport::Mode::SUCCESS), {},
        "/compute_path_to_pose", {}, true);
      require(raw_oracle->acquire_initial_freeze().has_value(),
        "baseline mode rejected a raw Costmap-only initial change");
      require(!raw_oracle->currency_diagnostics().empty() &&
        raw_oracle->currency_diagnostics().back().recovery_classification == "BASELINE_ADMITTED",
        "baseline admission was misclassified as input refresh");

      Fixture occupancy_fixture;
      occupancy_fixture.maps->receive_occupancy(occupancy(42), 10 * kSecond, Clock::now());
      const auto occupancy_oracle = make_oracle(occupancy_fixture,
        std::make_shared<FakeTransport>(FakeTransport::Mode::SUCCESS), {},
        "/compute_path_to_pose", {}, true);
      require(!occupancy_oracle->acquire_initial_freeze().has_value(),
        "baseline mode accepted an occupancy-content change");
      require(occupancy_oracle->initial_freeze_failure().kind ==
        InitialFreezeFailureKind::NONRECOVERABLE_CURRENCY_INVALIDATION,
        "occupancy invalidation was not classified as nonrecoverable");

      Fixture refinement_raw_fixture;
      refinement_raw_fixture.maps->receive_cost(costmap(78U), 10 * kSecond, Clock::now());
      const auto refinement_raw_oracle = make_oracle(refinement_raw_fixture,
        std::make_shared<FakeTransport>(FakeTransport::Mode::SUCCESS));
      require(!refinement_raw_oracle->acquire_initial_freeze().has_value() &&
        refinement_raw_oracle->initial_freeze_failure().kind ==
        InitialFreezeFailureKind::RECOVERABLE_RAW_COST_CHANGE,
        "raw-only refinement freeze failure did not preserve recovery qualification");
      require(!refinement_raw_oracle->currency_diagnostics().empty() &&
        refinement_raw_oracle->currency_diagnostics().back().recovery_classification == "INPUT_REFRESH",
        "raw-only refresh failure was not classified as input refresh");
    });
    test("O3_initial_occupancy_change_is_formal_refresh", []() {
      Fixture fixture;
      fixture.maps->receive_occupancy(occupancy(42), 10 * kSecond, Clock::now());
      const auto oracle = make_oracle(fixture,
        std::make_shared<FakeTransport>(FakeTransport::Mode::SUCCESS));
      require(!oracle->acquire_initial_freeze().has_value() &&
        oracle->initial_freeze_failure().kind == InitialFreezeFailureKind::RECOVERABLE_FORMAL_MAP_CHANGE &&
        oracle->initial_freeze_failure().reason == "INPUT_REFRESH_REQUIRED:FORMAL_MAP_OR_COST_CHANGE",
        "legal occupancy change was not classified as formal input refresh");
      const auto records = oracle->currency_diagnostics();
      require(!records.empty() && records.back().fresh_input_reentry_eligible &&
        records.back().initial_freeze_failure_kind == "RECOVERABLE_FORMAL_MAP_CHANGE" &&
        records.back().recovery_classification == "INPUT_REFRESH",
        "occupancy refresh classification was not retained in diagnostic evidence");
    });
    test("O4_initial_rolling_geometry_is_formal_refresh", []() {
      Fixture fixture;
      auto changed = costmap(79U);
      changed.metadata.size_x = 31U;
      changed.metadata.origin.position.x = 1.0;
      changed.data.assign(31U * 30U, 79U);
      fixture.maps->receive_cost(changed, 10 * kSecond, Clock::now());
      const auto oracle = make_oracle(fixture,
        std::make_shared<FakeTransport>(FakeTransport::Mode::SUCCESS));
      require(!oracle->acquire_initial_freeze().has_value() &&
        oracle->initial_freeze_failure().kind == InitialFreezeFailureKind::RECOVERABLE_FORMAL_MAP_CHANGE &&
        oracle->currency_diagnostics().back().recovery_classification == "INPUT_REFRESH",
        "compatible rolling geometry was not classified as formal input refresh");
    });
    test("O5_initial_joint_map_cost_change_is_formal_refresh", []() {
      Fixture fixture;
      fixture.maps->receive_occupancy(occupancy(43), 10 * kSecond, Clock::now());
      auto changed = costmap(80U);
      changed.metadata.size_x = 31U;
      changed.metadata.origin.position.x = 1.0;
      changed.data.assign(31U * 30U, 80U);
      fixture.maps->receive_cost(changed, 10 * kSecond, Clock::now());
      const auto oracle = make_oracle(fixture,
        std::make_shared<FakeTransport>(FakeTransport::Mode::SUCCESS));
      require(!oracle->acquire_initial_freeze().has_value() &&
        oracle->initial_freeze_failure().kind == InitialFreezeFailureKind::RECOVERABLE_FORMAL_MAP_CHANGE &&
        oracle->currency_diagnostics().back().recovery_classification == "INPUT_REFRESH",
        "joint map/cost change was not classified as formal input refresh");
    });
    test("C6_incompatible_geometry_is_nonrefresh_failure", []() {
      Fixture fixture;
      auto changed = costmap(81U);
      changed.header.frame_id = "odom";
      changed.metadata.size_x = 31U;
      changed.data.assign(31U * 30U, 81U);
      fixture.maps->receive_cost(changed, 10 * kSecond, Clock::now());
      const auto oracle = make_oracle(fixture,
        std::make_shared<FakeTransport>(FakeTransport::Mode::SUCCESS));
      require(!oracle->acquire_initial_freeze().has_value() &&
        oracle->initial_freeze_failure().kind == InitialFreezeFailureKind::NONRECOVERABLE_CURRENCY_INVALIDATION &&
        oracle->currency_diagnostics().back().recovery_classification == "NONREFRESH_FAILURE",
        "incompatible geometry was not classified as nonrefresh failure");
    });
    test("C9_consumed_freeze_is_other_failure", []() {
      Fixture fixture;
      const auto oracle = make_oracle(fixture,
        std::make_shared<FakeTransport>(FakeTransport::Mode::SUCCESS));
      require(oracle->acquire_initial_freeze().has_value(), "initial freeze missing");
      require(!oracle->acquire_initial_freeze().has_value() &&
        oracle->currency_diagnostics().back().recovery_classification == "OTHER_FAILURE",
        "consumed initial freeze was not labeled as other failure");
    });
    test("T3_version_fence_is_indeterminate", []() {
      Fixture fixture;
      const auto before_maps = fixture.maps->observe();
      const auto before_candidates = fixture.candidates->observe();
      fixture.maps->receive_cost(costmap(0U), 10 * kSecond, Clock::now());
      const auto after_maps = fixture.maps->observe();
      const auto after_candidates = fixture.candidates->observe();
      const auto observed = observe_full_currency(*fixture.bundle.joint_snapshot,
        before_maps, after_maps, before_candidates, after_candidates, 9U,
        fixture.bundle.planner_configuration, fixture.bundle.planner_configuration);
      const auto converted = convert_full_currency(observed);
      require(observed.fence_changed && observed.status == FullCurrencyStatus::INDETERMINATE &&
        converted.decision.source_missing && observed.before_cost_receive != observed.after_cost_receive,
        "version fence change was not retained as INDETERMINATE evidence");
    });
    test("T5_identity_mismatch_is_not_map_observation", []() {
      Fixture fixture; const auto oracle = make_oracle(fixture,
        std::make_shared<FakeTransport>(FakeTransport::Mode::SUCCESS));
      auto wrong = fixture.bundle.source_identity; ++wrong.freeze_id;
      require(oracle->observe_currency(wrong, Clock::now()).hard_invalid(), "identity mismatch not rejected");
      const auto records = oracle->currency_diagnostics();
      const auto & record = records.back();
      require(record.event == RealRosCurrencyDiagnosticEvent::CURRENCY_IDENTITY_MISMATCH &&
        !record.full && record.decision.hard_invalid(), "identity mismatch impersonated map observation");
    });
    test("T6_current_diagnostic_is_noninterfering", []() {
      Fixture first; auto first_transport = std::make_shared<FakeTransport>(FakeTransport::Mode::SUCCESS);
      const auto first_result = run_with_ros(make_oracle(first, first_transport), cycle_config());
      Fixture second; auto second_transport = std::make_shared<FakeTransport>(FakeTransport::Mode::SUCCESS);
      const auto second_result = run_with_ros(make_oracle(second, second_transport), cycle_config());
      require(first_transport->send_count == second_transport->send_count &&
        first_result.submitted_q == second_result.submitted_q &&
        first_result.selection_status == second_result.selection_status &&
        first_result.selected_first == second_result.selected_first &&
        first_result.selected_sequence == second_result.selected_sequence &&
        first_result.cost_update_trace.size() == second_result.cost_update_trace.size() &&
        first_result.dp_solver_count == second_result.dp_solver_count,
        "currency diagnostics changed deterministic CURRENT decision behavior");
    });
    test("E1_production_currency_json_path", []() {
      Fixture fixture; const auto oracle = make_oracle(fixture,
        std::make_shared<FakeTransport>(FakeTransport::Mode::SUCCESS));
      require(oracle->acquire_initial_freeze().has_value(), "initial freeze missing");
      const auto records = oracle->currency_diagnostics();
      const auto json = serialize_currency_diagnostics_json(records,
        oracle->currency_diagnostics_truncated(), oracle->dropped_currency_observation_count());
      write_json_file("tag_ch2_e1_current.json", json);
      require(records.size() == 1U && records.front().full &&
        records.front().full->status == FullCurrencyStatus::CURRENT &&
        !records.front().fresh_input_reentry_eligible &&
        records.front().recovery_classification == "NOT_REQUIRED" &&
        json.find("\"recovery_classification\":\"NOT_REQUIRED\"") != std::string::npos,
        "CURRENT diagnostic was not captured before JSON serialization");

      oracle->ros_receive_cost(costmap(99U), 10 * kSecond, Clock::now());
      oracle->observe_currency(fixture.bundle.source_identity, Clock::now());
      const auto changed_records = oracle->currency_diagnostics();
      write_json_file("tag_ch2_e1_raw_cost.json", serialize_currency_diagnostics_json(
        changed_records, oracle->currency_diagnostics_truncated(),
        oracle->dropped_currency_observation_count()));
      const auto & changed = changed_records.back();
      require(changed.full && changed.full->raw_cost_changed && changed.decision.hard_invalid(),
        "raw Costmap change was not retained in production diagnostic input");
    });
    test("E2_identity_mismatch_json_path", []() {
      Fixture fixture; const auto oracle = make_oracle(fixture,
        std::make_shared<FakeTransport>(FakeTransport::Mode::SUCCESS));
      auto wrong = fixture.bundle.source_identity; ++wrong.freeze_id;
      oracle->observe_currency(wrong, Clock::now());
      const auto records = oracle->currency_diagnostics();
      const auto json = serialize_currency_diagnostics_json(records, false, 0U);
      write_json_file("tag_ch2_e2_identity_mismatch.json", json);
      require(records.size() == 1U && records.front().event ==
        RealRosCurrencyDiagnosticEvent::CURRENCY_IDENTITY_MISMATCH && !records.front().full &&
        records.front().decision.hard_invalid(),
        "identity mismatch JSON fabricated a full currency observation");
    });
    test("D3_bounded_buffer_retains_first_hard_invalid", []() {
      Fixture fixture; const auto oracle = make_oracle(fixture,
        std::make_shared<FakeTransport>(FakeTransport::Mode::SUCCESS));
      require(oracle->acquire_initial_freeze().has_value(), "initial freeze missing");
      for (unsigned i = 0; i < 40; ++i) {oracle->observe_currency(fixture.bundle.source_identity, Clock::now());}
      oracle->ros_receive_cost(costmap(88U), 10 * kSecond, Clock::now());
      oracle->observe_currency(fixture.bundle.source_identity, Clock::now());
      const auto records = oracle->currency_diagnostics();
      const auto hard = std::find_if(records.begin(), records.end(), [](const auto & d) {
        return d.full && d.full->raw_cost_changed && d.decision.hard_invalid();});
      require(records.size() == 32U && oracle->currency_diagnostics_truncated() &&
        oracle->dropped_currency_observation_count() >= 1U && hard != records.end(),
        "bounded buffer lost the first real hard invalidation");
    });
    test("A1_two_successes_consume_configured_budget", [&]() {
      Fixture fixture; const auto transport = std::make_shared<FakeTransport>(FakeTransport::Mode::SUCCESS);
      const auto result = run_with_ros(make_oracle(fixture, transport), multi_cycle_config());
      require(transport->send_count == 2U && result.submitted_q == 2U &&
        result.query_trace.size() == 2U && result.cost_update_trace.size() == 2U &&
        result.selection_trace.size() >= 2U && result.selection_trace[1].matrix_revision_before >= 1U,
        "configured multi-query cycle did not perform two serialized admissions");
      require(!(result.query_trace[0].edge == result.query_trace[1].edge),
        "multi-query cycle repeated an attempted edge");
      cases.push_back({"A1", true, result.submitted_q, result.cost_update_trace.size(), false});
    });
    test("A2_selection_uses_updated_matrix_revision", [&]() {
      Fixture fixture(4U); const auto transport = std::make_shared<FakeTransport>(FakeTransport::Mode::SUCCESS);
      transport->detour_y = 20.0;
      const auto result = run_with_ros(make_oracle(fixture, transport), multi_cycle_config());
      require(result.cost_update_trace.size() == 2U && result.selection_trace.size() >= 2U &&
        result.selection_trace[1].matrix_revision_before == result.cost_update_trace[0].matrix_revision,
        "second selection did not observe the first C_work revision");
      require(result.selection_trace[0].current_selected_sequence !=
        result.selection_trace[1].current_selected_sequence &&
        !(result.query_trace[0].edge == result.query_trace[1].edge) &&
        !(result.query_trace[1].edge.source == 0U &&
          std::find(result.selection_trace[0].current_selected_sequence.begin(),
            result.selection_trace[0].current_selected_sequence.end(), result.query_trace[1].edge.target) !=
          result.selection_trace[0].current_selected_sequence.end() &&
          result.query_trace[1].edge.target == result.selection_trace[0].current_selected_sequence.front()),
        "second query was not selected from a changed optimal sequence");
      cases.push_back({"A2", true, result.submitted_q, result.cost_update_trace.size(), false,
        result.selection_trace[0].current_selected_sequence,
        result.selection_trace[1].current_selected_sequence,
        result.selection_trace[1].matrix_revision_before,
        result.cost_update_trace.front().matrix_revision});
    });
    test("A3_phase_transition_is_audited", [&]() {
      Fixture fixture; const auto transport = std::make_shared<FakeTransport>(FakeTransport::Mode::SUCCESS);
      const auto result = run_with_ros(make_oracle(fixture, transport), multi_cycle_config());
      require(result.selection_trace.size() >= 2U &&
        result.selection_trace[0].phase == QuerySelectionPhase::PHASE1 &&
        result.selection_trace[1].phase == QuerySelectionPhase::PHASE2 &&
        !result.selection_trace[1].phase2_candidates.empty(),
        "phase transition or PHASE2 candidate audit missing");
      cases.push_back({"A3", true, result.submitted_q, result.cost_update_trace.size(), true,
        {}, {}, 0U, 0U, result.selection_trace[1].phase2_candidates.size(),
        to_string(result.selection_trace[1].mode),
        !result.selection_trace[1].phase2_candidates.empty()});
    });
    test("A4_failure_does_not_refund_or_repeat", [&]() {
      Fixture fixture; std::function<void()> mutate;
      const auto transport = std::make_shared<FakeTransport>(FakeTransport::Mode::SUCCESS);
      const auto oracle = make_oracle(fixture, transport, [&] {mutate();});
      mutate = [&] {oracle->ros_receive_cost(costmap(99U), 10 * kSecond, Clock::now());};
      const auto result = run_with_ros(oracle, multi_cycle_config());
      require(transport->send_count == 1U && result.submitted_q == 1U &&
        result.cost_update_trace.empty() && result.stop_reason == DecisionStopReason::HARD_INVALIDATION,
        "post-submit hard invalidation refunded or repeated the query");
      cases.push_back({"A4", true, result.submitted_q, result.cost_update_trace.size(), false});
    });
    test("A4F_failed_action_spends_budget", [&]() {
      Fixture fixture; const auto transport = std::make_shared<FakeTransport>(FakeTransport::Mode::FAILURE);
      const auto result = run_with_ros(make_oracle(fixture, transport), multi_cycle_config());
      require(transport->send_count == 2U && result.submitted_q == 2U &&
        result.cost_update_trace.empty() && result.query_trace.size() == 2U &&
        result.query_trace.front().original_b3_status != OracleB3Status::SUCCESS &&
        !(result.query_trace[0].edge == result.query_trace[1].edge),
        "failed Action refunded budget, repeated an edge, or admitted an invalid cost");
      cases.push_back({"A4-F", true, result.submitted_q, result.cost_update_trace.size(), false});
    });
    test("A4S_stale_action_does_not_update_working_matrix", [&]() {
      Fixture fixture; std::function<void()> mutate;
      const auto transport = std::make_shared<FakeTransport>(FakeTransport::Mode::SUCCESS);
      const auto oracle = make_oracle(fixture, transport, [&] {mutate();});
      mutate = [&] {oracle->ros_receive_cost(costmap(91U), 10 * kSecond, Clock::now());};
      const auto result = run_with_ros(oracle, multi_cycle_config());
      require(transport->send_count == 1U && result.submitted_q == 1U &&
        result.cost_update_trace.empty() && result.selection_status == DecisionSelectionStatus::RESTART_REQUIRED,
        "STALE/hard-invalidated result was incorrectly admitted or refunded");
      cases.push_back({"A4-S", true, result.submitted_q, result.cost_update_trace.size(), false});
    });
    test("A5_cleanup_blocks_second_inflight_query", [&]() {
      Fixture fixture; const auto transport = std::make_shared<FakeTransport>(FakeTransport::Mode::HANG);
      const auto result = run_with_ros(make_oracle(fixture, transport), multi_cycle_config());
      require(transport->send_count == 1U && transport->cancel_count == 1U && result.submitted_q == 1U &&
        result.selection_status == DecisionSelectionStatus::QUERY_CLEANUP_UNCONFIRMED,
        "unconfirmed cleanup permitted a second in-flight query");
      cases.push_back({"A5", true, result.submitted_q, result.cost_update_trace.size(), false});
    });
    test("A5_delayed_completion_preserves_single_inflight", [&]() {
      Fixture fixture; const auto transport = std::make_shared<FakeTransport>(FakeTransport::Mode::DELAY);
      bool first_wait_observed = false;
      bool second_wait_observed = false;
      std::size_t first_hold_ticks = 0U;
      const auto tick_hook = [&] {
        if (transport->send_count == 1U && transport->completion_count == 0U) {
          first_wait_observed = true;
          require(transport->active_count == 1U && transport->max_active_count == 1U,
            "first delayed query violated single-inflight state");
          if (++first_hold_ticks >= 3U) {transport->release_delayed();}
        } else if (transport->send_count == 2U && transport->completion_count == 1U) {
          second_wait_observed = true;
          require(transport->active_count == 1U && transport->max_active_count == 1U,
            "second query overlapped the first query");
          transport->release_delayed();
        }
      };
      const auto result = run_with_ros(
        make_oracle(fixture, transport), multi_cycle_config(), tick_hook);
      require(first_wait_observed && second_wait_observed &&
        transport->send_count == 2U && transport->completion_count == 2U &&
        transport->sent_query_ids.size() == 2U && transport->completed_query_ids.size() == 2U &&
        transport->sent_query_ids[0] != transport->sent_query_ids[1] &&
        transport->sent_query_ids == transport->completed_query_ids &&
        transport->max_active_count == 1U && transport->active_count == 0U &&
        result.submitted_q == 2U && result.query_trace.size() == 2U &&
        result.query_trace[0].completed_at && result.query_trace[1].completed_at &&
        result.query_trace[0].original_b3_status == OracleB3Status::SUCCESS &&
        result.query_trace[1].original_b3_status == OracleB3Status::SUCCESS &&
        !(result.query_trace[0].edge == result.query_trace[1].edge),
        "delayed completion did not produce two serialized trusted terminal results");
      CaseEvidence evidence{"A5-delay", true, result.submitted_q,
        result.cost_update_trace.size(), false};
      evidence.max_inflight = transport->max_active_count;
      evidence.completion_count = transport->completion_count;
      evidence.sent_query_ids = transport->sent_query_ids;
      evidence.completed_query_ids = transport->completed_query_ids;
      cases.push_back(std::move(evidence));
    });
    {
      std::ofstream out("tag_ch2_dfix_3_3_a_cases.json", std::ios::trunc);
      require(out.good(), "failed to open D-Fix-3.3-A case evidence");
      out << "{\"cases\":[";
      for (std::size_t i = 0; i < cases.size(); ++i) {
        if (i) {out << ',';}
        out << "{\"id\":\"" << cases[i].id << "\",\"status\":\""
          << (cases[i].pass ? "PASS" : "FAIL") << "\",\"submissions\":" << cases[i].submissions
          << ",\"admissions\":" << cases[i].admissions << ",\"phase2\":"
          << (cases[i].phase2 ? "true" : "false")
          << ",\"matrix_revision_before\":" << cases[i].matrix_revision_before
          << ",\"matrix_revision_after\":" << cases[i].matrix_revision_after
          << ",\"phase2_candidate_count\":" << cases[i].phase2_candidate_count
          << ",\"selection_mode\":\"" << cases[i].selection_mode << "\",\"ranking_verified\":"
          << (cases[i].ranking_verified ? "true" : "false")
          << ",\"max_inflight\":" << cases[i].max_inflight
          << ",\"completion_count\":" << cases[i].completion_count
          << ",\"b3_status\":\"" << cases[i].b3_status << "\"";
        out << ",\"initial_sequence\":[";
        for (std::size_t j = 0; j < cases[i].initial_sequence.size(); ++j) {if (j) {out << ',';} out << cases[i].initial_sequence[j];}
        out << "],\"updated_sequence\":[";
        for (std::size_t j = 0; j < cases[i].updated_sequence.size(); ++j) {if (j) {out << ',';} out << cases[i].updated_sequence[j];}
        out << "],\"sent_query_ids\":[";
        for (std::size_t j = 0; j < cases[i].sent_query_ids.size(); ++j) {if (j) {out << ',';} out << cases[i].sent_query_ids[j];}
        out << "],\"completed_query_ids\":[";
        for (std::size_t j = 0; j < cases[i].completed_query_ids.size(); ++j) {if (j) {out << ',';} out << cases[i].completed_query_ids[j];}
        out << "]}";
      }
      out << "]}\n";
    }
  } catch (const std::exception & error) {
    std::cerr << "FAIL after " << passed << " cases: " << error.what() << '\n';
    return 1;
  }
  require(passed == 37U, "not all RealRosDecisionOracle cases ran");
  std::cout << "RealRosDecisionOracle tests passed: " << passed << '/' << passed << '\n';
  return 0;
}
