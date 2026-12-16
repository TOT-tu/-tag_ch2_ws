#include "tag_ch2_ros_adapter/tag_ch2_real_decision_probe_support.hpp"
#include "tag_ch2_path_refinement/tag_ch2_decision_cycle.hpp"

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

CandidatePoolSnapshot pcc_pool()
{
  CandidatePoolBuildRequest request;
  request.candidate_pool_snapshot_id = 901U;
  request.map_geometry = {30U, 30U, 1.0, {0.0, 0.0}, 0.0};
  request.map_frame_id = "map";
  request.robot_pose = {{2.0, 2.0}, 0.0, "map", 10, "pcc", 1U};
  request.batch_metadata.source_kind = CandidateSourceKind::SYNTHETIC;
  request.batch_metadata.source_label = "pcc";
  request.batch_metadata.schema_version = 1U;
  request.batch_metadata.source_revision = "pcc";
  request.batch_metadata.session_id = "pcc-session";
  request.batch_metadata.batch_id = 1U;
  request.batch_metadata.parameter_fingerprint = 7U;
  request.batch_metadata.processing_mode = CandidateProcessingMode::NORMAL;
  request.batch_metadata.suppression_status = SuppressionFilterStatus::CONFIRMED_FILTERED;
  request.max_candidates = 3U;
  request.parameter_version = 9U;
  request.unified_cost = {2.0, 0.0, 1.0, EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED,
    0.0, 0.0, 1.0e-9};
  request.map_association.status = SourceAssociationStatus::NOT_VERIFIED;
  for (std::size_t index = 0U; index < 3U; ++index) {
    CandidateInput candidate;
    candidate.source_index = index;
    candidate.centroid = {5.0 + 2.0 * static_cast<double>(index), 5.0};
    candidate.center_point = candidate.centroid;
    candidate.goal_point = candidate.centroid;
    candidate.frontier_size = static_cast<std::int64_t>(4U + index);
    candidate.source_frame_id = "map";
    candidate.source_kind = CandidateSourceKind::SYNTHETIC;
    candidate.processing_mode = CandidateProcessingMode::NORMAL;
    candidate.suppression_status = SuppressionFilterStatus::CONFIRMED_FILTERED;
    request.candidates.push_back(candidate);
  }
  const auto built = build_candidate_pool_snapshot(request);
  require(built.status == CandidatePoolBuildStatus::VALID && built.snapshot,
    "failed to build PCC synthetic pool");
  return *built.snapshot;
}

FrozenSourceIdentity pcc_identity()
{
  FrozenSourceIdentity value;
  value.run_id = 7U; value.decision_id = 8U; value.freeze_id = 9U;
  value.joint_snapshot_id = 10U; value.candidate_pool_snapshot_id = 901U;
  value.map_snapshot_id = 11U; value.occupancy_content_version = 12U;
  value.cost_content_version = 13U; value.candidate_session_id = "pcc-session";
  value.candidate_batch_id = 1U; value.source_revision = "pcc";
  value.explorer_parameter_fingerprint = 7U; value.local_parameter_version = 9U;
  value.planner = {"/compute_path_to_pose", "GridBased", true, "pcc", "pcc", 1U};
  return value;
}

OracleQueryResponse pcc_completed(
  const FrozenSourceIdentity & source, SteadyTimePoint submitted, double cost)
{
  OracleQueryResponse response;
  response.state = OracleQueryState::COMPLETED;
  response.query_submitted = true; response.query_finished = true;
  response.original_b3_status = OracleB3Status::SUCCESS;
  response.admission_kind = AdmissionKind::B3_CURRENT;
  response.admitted_cost = cost; response.source_identity = source;
  response.identity_verified = true;
  response.contract_valid = true;
  response.submitted_at = submitted;
  response.completed_at = submitted + std::chrono::milliseconds(10);
  return response;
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
    const auto resolved = resolve_online_candidate(pcc_pool(), 1U, std::vector<std::uint32_t>{2U, 0U, 1U});
    require(resolved && resolved->source_index == 0U && resolved->request_sequence_index == 1U,
      "C7 selected candidate was mapped by array position instead of frozen source identity");
    require(!resolve_online_candidate(pcc_pool(), 99U, std::vector<std::uint32_t>{0U, 1U, 2U}),
      "C8 unknown frozen candidate was accepted");
    DecisionResult unreachable;
    unreachable.selected_sequence = {1U};
    unreachable.query_trace.push_back(QueryTraceEntry{});
    unreachable.query_trace.back().edge = Edge{0U, 1U};
    unreachable.query_trace.back().submitted = true;
    unreachable.query_trace.back().original_b3_status = OracleB3Status::FAILURE;
    unreachable.query_trace.back().stop_or_failure_reason = "NO_VALID_PATH";
    require(decision_result_has_confirmed_no_valid_path(unreachable),
      "C9 confirmed NO_VALID_PATH was not detected for selected sequence");
    unreachable.query_trace.back().original_b3_status = OracleB3Status::TIMEOUT;
    require(!decision_result_has_confirmed_no_valid_path(unreachable),
      "C10 TIMEOUT was incorrectly classified as NO_VALID_PATH");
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
    write_query_trace_json(c2_json, {q1, q2}, SteadyTimePoint{}); c2_json << ',';
    write_cost_update_trace_json(c2_json, {c1, c2}); c2_json << "},\"action_diagnostics\":[";
    write_action_identity_json(c2_json, d1); c2_json << ','; write_action_identity_json(c2_json, d2);
    c2_json << "]}\n";
    require(c2_json.good(), "failed to write C2 audit JSON evidence");

    // PCC-1 T1: run the real decision-cycle implementation, then serialize its
    // resulting traces through the same functions used by the production node.
    const auto t0 = SteadyTimePoint(std::chrono::nanoseconds(1000));
    const auto identity = pcc_identity();
    SyntheticDecisionOracle expiry(t0);
    expiry.set_initial_freeze({identity, pcc_pool()});
    expiry.enqueue_query(pcc_completed(identity, t0 + std::chrono::milliseconds(10), 100.0));
    OracleQueryResponse no_result;
    no_result.state = OracleQueryState::COMPLETED;
    no_result.query_submitted = true; no_result.query_finished = true;
    no_result.original_b3_status = OracleB3Status::SUCCESS;
    no_result.admission_kind = AdmissionKind::NO_RESULT;
    no_result.source_identity = identity;
    no_result.identity_verified = true;
    no_result.contract_valid = true;
    no_result.submitted_at = t0 + std::chrono::milliseconds(200);
    no_result.completed_at = t0 + std::chrono::milliseconds(210);
    expiry.enqueue_query(no_result);
    DecisionCycleConfig expiry_config;
    expiry_config.horizon = 1U; expiry_config.query_budget = 2U;
    expiry_config.dp_budget = 20U; expiry_config.phase1_alpha = 0.5;
    expiry_config.cycle_duration = std::chrono::seconds(20);
    expiry_config.cost_max_age = std::chrono::milliseconds(50);
    const auto expiry_result = run_decision_cycle(expiry, expiry_config, identity.decision_id);
    require(expiry_result.cost_update_trace.size() == 1U && expiry_result.revocation_trace.size() == 1U,
      "PCC-1 T1 did not admit then revoke an online cost");
    const auto & update = expiry_result.cost_update_trace.front();
    const auto & revoke = expiry_result.revocation_trace.front();
    require(update.freeze_id == revoke.freeze_id && update.edge == revoke.edge &&
      update.matrix_revision == 1U && revoke.matrix_revision == 2U &&
      revoke.old_cost == update.cost_after && revoke.new_cost == update.cost_before &&
      expiry_result.final_matrix_revision && *expiry_result.final_matrix_revision == revoke.matrix_revision,
      "PCC-1 T1 matrix revisions or restored cost are inconsistent");
    std::ofstream pcc_audit("tag_ch2_pcc1_audit.json", std::ios::trunc);
    require(pcc_audit.good(), "failed to open PCC-1 audit JSON");
    pcc_audit << "{\"decision\":{\"final_matrix_revision\":"
      << *expiry_result.final_matrix_revision << ',';
    write_query_trace_json(pcc_audit, expiry_result.query_trace, t0); pcc_audit << ',';
    write_cost_update_trace_json(pcc_audit, expiry_result.cost_update_trace); pcc_audit << ',';
    write_revocation_trace_json(pcc_audit, expiry_result.revocation_trace); pcc_audit << "}}\n";
    require(pcc_audit.good(), "failed to write PCC-1 audit JSON");

    // PCC-1 T2: each lifecycle state is emitted from QueryTraceEntry values;
    // absent timestamps remain JSON null and no timestamp is synthesized.
    QueryTraceEntry complete = expiry_result.query_trace.front();
    QueryTraceEntry unsubmitted; unsubmitted.edge = Edge{0U, 2U};
    QueryTraceEntry submitted_only; submitted_only.edge = Edge{1U, 2U};
    submitted_only.submitted = true;
    submitted_only.submitted_at = t0 + std::chrono::nanoseconds(20);
    QueryTraceEntry completed_not_used = submitted_only;
    completed_not_used.edge = Edge{2U, 1U};
    completed_not_used.completed_at = t0 + std::chrono::nanoseconds(30);
    std::ofstream lifecycle("tag_ch2_pcc1_lifecycle.json", std::ios::trunc);
    require(lifecycle.good(), "failed to open PCC-1 lifecycle JSON");
    lifecycle << '{';
    write_query_trace_json(lifecycle,
      {complete, unsubmitted, submitted_only, completed_not_used}, t0);
    lifecycle << "}\n";
    require(lifecycle.good(), "failed to write PCC-1 lifecycle JSON");

    // V4-P0-B: every floating audit field is strict-JSON safe.  Non-finite
    // values remain distinguishable from an evaluated zero by their status.
    QueryTraceEntry nonfinite;
    nonfinite.edge = Edge{4U, 5U};
    nonfinite.cost_before = std::numeric_limits<double>::infinity();
    nonfinite.cost_after = std::numeric_limits<double>::quiet_NaN();
    nonfinite.physical_path_length_m = std::numeric_limits<double>::infinity();
    std::ostringstream finite_json;
    finite_json << '{';
    write_query_trace_json(finite_json, {nonfinite}, t0);
    finite_json << ',';
    CostUpdateTraceEntry nonfinite_update;
    nonfinite_update.cost_before = -std::numeric_limits<double>::infinity();
    nonfinite_update.cost_after = std::numeric_limits<double>::quiet_NaN();
    write_cost_update_trace_json(finite_json, {nonfinite_update});
    finite_json << "}";
    const auto finite_payload = finite_json.str();
    require(finite_payload.find(":inf") == std::string::npos &&
      finite_payload.find(":-inf") == std::string::npos &&
      finite_payload.find(":nan") == std::string::npos &&
      finite_payload.find("\"cost_before_status\":\"NONFINITE\"") != std::string::npos &&
      finite_payload.find("\"cost_after_status\":\"NONFINITE\"") != std::string::npos &&
      finite_payload.find("\"cost_after\":null") != std::string::npos,
      "V4-P0-B non-finite trace values were not emitted as strict JSON null with status");
  } catch (const std::exception & error) {
    std::cerr << "FAIL: " << error.what() << '\n'; return 1;
  }
  std::cout << "Real decision probe support tests passed: C3-C6\n";
  return 0;
}
