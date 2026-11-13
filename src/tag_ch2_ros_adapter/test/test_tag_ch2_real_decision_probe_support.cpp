#include "tag_ch2_ros_adapter/tag_ch2_real_decision_probe_support.hpp"

#include <iostream>
#include <sstream>
#include <fstream>
#include <limits>
#include <stdexcept>

namespace
{
using namespace tag_ch2;
using namespace tag_ch2::ros_adapter;

void require(bool value, const char * message)
{
  if (!value) {throw std::runtime_error(message);}
}

RealRosQueryDiagnostic completed_action()
{
  RealRosQueryDiagnostic diagnostic;
  diagnostic.execution.goal_sent = true;
  diagnostic.execution.action_terminal_confirmed = true;
  return diagnostic;
}
}  // namespace

int main()
{
  try {
    const auto exception = run_real_probe_worker([]() -> DecisionResult {
        throw std::runtime_error("deterministic worker failure");
      });
    require(!exception.result && exception.exception_reason == "deterministic worker failure",
      "C3 worker exception was not retained without a result");

    const auto disabled = classify_real_probe_evidence(false, std::nullopt, {});
    require(disabled.achieved == RealProbeVerificationLevel::NOT_VERIFIED &&
      disabled.reason == "REAL_ACTION_NOT_REQUESTED", "C4 disabled source was upgraded");
    const auto no_action = classify_real_probe_evidence(true, std::nullopt, {});
    require(no_action.achieved == RealProbeVerificationLevel::NOT_VERIFIED &&
      no_action.reason == "REAL_ACTION_NOT_SUBMITTED", "C4 missing action was upgraded");
    const auto level_one = classify_real_probe_evidence(true, std::nullopt, {completed_action()});
    require(level_one.achieved == RealProbeVerificationLevel::LEVEL_1,
      "C4 completed action did not reach LEVEL-1");
    DecisionResult admitted;
    admitted.query_trace.push_back(QueryTraceEntry{});
    admitted.query_trace.back().admission_accepted = true;
    admitted.cost_update_trace.push_back(CostUpdateTraceEntry{});
    const auto level_two = classify_real_probe_evidence(true, admitted, {completed_action()});
    require(level_two.achieved == RealProbeVerificationLevel::LEVEL_2,
      "C4 admission without final DP was incorrectly classified");
    admitted.selection_status = DecisionSelectionStatus::ONLINE_SELECTED;
    admitted.selected_sequence = {0U};
    const auto level_three = classify_real_probe_evidence(true, admitted, {completed_action()});
    require(level_three.achieved == RealProbeVerificationLevel::LEVEL_3,
      "C4 closed loop did not reach LEVEL-3");

    DecisionCycleConfig configured; configured.horizon = 8U;
    RosFrozenDecisionBundle small; small.candidate_count = 3U; small.effective_horizon = 3U;
    require(with_effective_horizon(configured, small).horizon == 3U,
      "C5 K_eff was not used when K_config exceeds M");
    RosFrozenDecisionBundle large; large.candidate_count = 8U; large.effective_horizon = 3U;
    configured.horizon = 3U;
    require(with_effective_horizon(configured, large).horizon == 3U,
      "C6 K_eff was incorrectly expanded");
    SelectionTraceEntry trace;
    trace.decision_id = 7U; trace.freeze_id = 9U; trace.matrix_revision_before = 2U;
    trace.phase = QuerySelectionPhase::PHASE2; trace.mode = QuerySelectionMode::SENSITIVITY_ONLY;
    trace.status = QuerySelectionStatus::SELECTED; trace.selected_edge = Edge{0U, 1U};
    trace.current_selected_sequence = {1U, 2U};
    std::ostringstream json; write_selection_trace_json(json, {trace});
    require(json.str().find("\"selection_trace\"") != std::string::npos &&
      json.str().find("\"matrix_revision_before\":2") != std::string::npos &&
      json.str().find("\"selected_edge\":{\"source\":0,\"target\":1}") != std::string::npos,
      "selection trace production serializer omitted required audit fields");
    trace.critical_delta = std::numeric_limits<double>::infinity();
    trace.sensitivity_score = std::numeric_limits<double>::quiet_NaN();
    trace.risk_score = 0.25;
    QuerySelectionResult::CandidateTrace candidate;
    candidate.edge = Edge{0U, 2U}; candidate.risk_valid = true; candidate.risk_score = 0.5;
    candidate.sensitivity_evaluated = false;
    candidate.critical_delta = std::numeric_limits<double>::infinity();
    candidate.priority_score = std::numeric_limits<double>::infinity();
    trace.phase2_candidates = {candidate};
    std::ofstream json_file("tag_ch2_selection_trace.json", std::ios::trunc);
    require(json_file.good(), "failed to open selection trace JSON evidence");
    json_file << '{';
    write_selection_trace_json(json_file, {trace});
    json_file << '}';
    json_file << '\n';

    RefreezeTraceEntry refreeze;
    refreeze.decision_id = 77U; refreeze.old_freeze_id = 1U; refreeze.new_freeze_id = 2U;
    refreeze.trigger_stage = DecisionTerminalStage::POST_QUERY_CURRENCY_CHECK;
    refreeze.trigger_reason = "raw cost changed"; refreeze.old_session_id = "session-a";
    refreeze.old_batch_id = 11U; refreeze.new_session_id = "session-a";
    refreeze.new_batch_id = 12U; refreeze.submitted_q_before = 1U;
    refreeze.submitted_q_after = 1U; refreeze.dp_count_before = 3U;
    refreeze.dp_count_after = 3U; refreeze.phase1_used_before = 1U;
    refreeze.phase1_used_after = 1U;
    refreeze.requested_at = SteadyTimePoint(std::chrono::nanoseconds(100));
    refreeze.completed_at = SteadyTimePoint(std::chrono::nanoseconds(200));
    refreeze.acquire_status = RefreezeAcquireStatus::ACQUIRED;
    refreeze.activation_status = RefreezeActivationStatus::ACTIVATED;
    refreeze.reason = "pending frozen bundle activated";
    RefreezeTraceEntry failed;
    failed.decision_id = 77U; failed.old_freeze_id = 2U;
    failed.trigger_stage = DecisionTerminalStage::DECISION_CURRENCY_CHECK;
    failed.trigger_reason = "candidate changed"; failed.old_session_id = "session-a";
    failed.old_batch_id = 12U; failed.acquire_status = RefreezeAcquireStatus::DEADLINE_EXPIRED;
    failed.reason = "bounded wait expired";
    std::ofstream refreeze_json("tag_ch2_refreeze_trace.json", std::ios::trunc);
    require(refreeze_json.good(), "failed to open refreeze trace JSON evidence");
    refreeze_json << '{'; write_refreeze_trace_json(refreeze_json, {refreeze, failed});
    refreeze_json << "}\n";

    QueryTraceEntry q1; q1.decision_id = 77U; q1.freeze_id = 1U; q1.edge = Edge{0U, 1U};
    q1.submitted = true; q1.admission_accepted = true; q1.matrix_revision = 1U;
    QueryTraceEntry q2 = q1; q2.freeze_id = 2U; q2.matrix_revision = 0U;
    CostUpdateTraceEntry c1; c1.freeze_id = 1U; c1.edge = q1.edge;
    c1.cost_before = 1.0; c1.cost_after = 2.0; c1.matrix_revision = 1U;
    CostUpdateTraceEntry c2 = c1; c2.freeze_id = 2U; c2.cost_before = 2.0;
    c2.cost_after = 3.0; c2.matrix_revision = 2U;
    RealRosQueryDiagnostic d1; d1.query_id = 1U; d1.edge = q1.edge;
    d1.source_identity.freeze_id = 1U; d1.source_identity.joint_snapshot_id = 101U;
    d1.source_identity.candidate_pool_snapshot_id = 201U; d1.source_identity.map_snapshot_id = 301U;
    d1.source_identity.candidate_batch_id = 11U;
    RealRosQueryDiagnostic d2 = d1; d2.query_id = 2U; d2.source_identity.freeze_id = 2U;
    d2.source_identity.joint_snapshot_id = 102U; d2.source_identity.candidate_pool_snapshot_id = 202U;
    d2.source_identity.map_snapshot_id = 302U; d2.source_identity.candidate_batch_id = 12U;
    std::ofstream c2_json("tag_ch2_c2_audit.json", std::ios::trunc);
    require(c2_json.good(), "failed to open C2 audit JSON evidence");
    c2_json << "{\"decision\":{\"final_matrix_revision\":0,\"last_cost_update_freeze_id\":1,\"last_cost_update_matrix_revision\":1,";
    write_query_trace_json(c2_json, {q1, q2}); c2_json << ',';
    write_cost_update_trace_json(c2_json, {c1, c2}); c2_json << "},\"action_diagnostics\":[";
    write_action_identity_json(c2_json, d1); c2_json << ','; write_action_identity_json(c2_json, d2);
    c2_json << "]}\n";
    require(c2_json.good(), "failed to write C2 audit JSON evidence");
  } catch (const std::exception & error) {
    std::cerr << "FAIL: " << error.what() << '\n'; return 1;
  }
  std::cout << "Real decision probe support tests passed: C3-C6\n";
  return 0;
}
