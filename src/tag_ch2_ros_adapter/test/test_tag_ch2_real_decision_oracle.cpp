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
  struct CaseEvidence {const char * id; bool pass; std::size_t submissions; std::size_t admissions; bool phase2;};
  std::vector<CaseEvidence> cases;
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
    test("T2_occupancy_only_currency_diagnostic", []() {
      FullCurrencyObservation full;
      full.status = FullCurrencyStatus::STALE;
      full.occupancy_changed = true;
      const auto bridge = convert_full_currency(full);
      require(!bridge.decision.hard_invalid() && bridge.decision.occupancy_changed &&
        !bridge.decision.raw_cost_changed && !bridge.decision.candidate_changed,
        "production bridge upgraded pure occupancy-only currency to hard invalidation");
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
        records.front().full->status == FullCurrencyStatus::CURRENT,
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
      Fixture fixture; const auto transport = std::make_shared<FakeTransport>(FakeTransport::Mode::SUCCESS);
      const auto result = run_with_ros(make_oracle(fixture, transport), multi_cycle_config());
      require(result.cost_update_trace.size() == 2U && result.selection_trace.size() >= 2U &&
        result.selection_trace[1].matrix_revision_before == result.cost_update_trace[0].matrix_revision,
        "second selection did not observe the first C_work revision");
      cases.push_back({"A2", true, result.submitted_q, result.cost_update_trace.size(), false});
    });
    test("A3_phase_transition_is_audited", [&]() {
      Fixture fixture; const auto transport = std::make_shared<FakeTransport>(FakeTransport::Mode::SUCCESS);
      const auto result = run_with_ros(make_oracle(fixture, transport), multi_cycle_config());
      require(result.selection_trace.size() >= 2U &&
        result.selection_trace[0].phase == QuerySelectionPhase::PHASE1 &&
        result.selection_trace[1].phase == QuerySelectionPhase::PHASE2 &&
        !result.selection_trace[1].phase2_candidates.empty(),
        "phase transition or PHASE2 candidate audit missing");
      cases.push_back({"A3", true, result.submitted_q, result.cost_update_trace.size(), true});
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
    test("A5_cleanup_blocks_second_inflight_query", [&]() {
      Fixture fixture; const auto transport = std::make_shared<FakeTransport>(FakeTransport::Mode::HANG);
      const auto result = run_with_ros(make_oracle(fixture, transport), multi_cycle_config());
      require(transport->send_count == 1U && transport->cancel_count == 1U && result.submitted_q == 1U &&
        result.selection_status == DecisionSelectionStatus::QUERY_CLEANUP_UNCONFIRMED,
        "unconfirmed cleanup permitted a second in-flight query");
      cases.push_back({"A5", true, result.submitted_q, result.cost_update_trace.size(), false});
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
          << (cases[i].phase2 ? "true" : "false") << '}';
      }
      out << "]}\n";
    }
  } catch (const std::exception & error) {
    std::cerr << "FAIL after " << passed << " cases: " << error.what() << '\n';
    return 1;
  }
  require(passed == 20U, "not all RealRosDecisionOracle cases ran");
  std::cout << "RealRosDecisionOracle tests passed: 20/20\n";
  return 0;
}
