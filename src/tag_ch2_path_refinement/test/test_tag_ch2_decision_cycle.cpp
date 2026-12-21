#include "tag_ch2_path_refinement/tag_ch2_decision_cycle.hpp"

#include <cassert>
#include <chrono>
#include <iostream>

using namespace tag_ch2;

namespace
{
CandidatePoolSnapshot make_pool(
  std::uint64_t snapshot_id = 81U, std::uint64_t batch = 1U,
  const std::string & candidate_prefix = "candidate")
{
  CandidatePoolBuildRequest request;
  request.candidate_pool_snapshot_id = snapshot_id;
  request.map_geometry = {30U, 30U, 1.0, {0.0, 0.0}, 0.0};
  request.map_frame_id = "map";
  request.robot_pose = {{2.0, 2.0}, 0.0, "map", 10, "test", 1U};
  request.batch_metadata.source_kind = CandidateSourceKind::SYNTHETIC;
  request.batch_metadata.source_label = "synthetic";
  request.batch_metadata.schema_version = 1U;
  request.batch_metadata.source_revision = "rev";
  request.batch_metadata.session_id = "session";
  request.batch_metadata.batch_id = batch;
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
    candidate.source_id = candidate_prefix + std::to_string(index);
    candidate.centroid = {5.0 + static_cast<double>(index) * 2.0, 5.0};
    candidate.center_point = candidate.centroid;
    candidate.goal_point = candidate.centroid;
    candidate.frontier_size = static_cast<std::int64_t>(4U + index);
    candidate.source_frame_id = "map";
    candidate.source_kind = CandidateSourceKind::SYNTHETIC;
    candidate.processing_mode = CandidateProcessingMode::NORMAL;
    candidate.suppression_status = SuppressionFilterStatus::CONFIRMED_FILTERED;
    request.candidates.push_back(candidate);
  }
  const auto result = build_candidate_pool_snapshot(request);
  assert(result.status == CandidatePoolBuildStatus::VALID && result.snapshot);
  return *result.snapshot;
}

FrozenSourceIdentity identity(
  std::uint64_t pool_id = 81U, std::uint64_t batch = 1U,
  std::uint64_t decision_id = 1U, std::uint64_t freeze_id = 10U)
{
  FrozenSourceIdentity value;
  value.run_id = 1U; value.decision_id = decision_id; value.freeze_id = freeze_id;
  value.joint_snapshot_id = 2U; value.candidate_pool_snapshot_id = pool_id;
  value.map_snapshot_id = 3U; value.occupancy_content_version = 4U;
  value.cost_content_version = 5U; value.candidate_session_id = "session";
  value.candidate_batch_id = batch; value.source_revision = "rev";
  value.explorer_parameter_fingerprint = 7U; value.local_parameter_version = 9U;
  value.planner = {"/compute_path_to_pose", "GridBased", true, "cfg", "test", 1U};
  return value;
}

OracleQueryResponse completed_response(
  const FrozenSourceIdentity & source, SteadyTimePoint t, AdmissionKind admission,
  std::optional<double> cost = std::nullopt)
{
  OracleQueryResponse response;
  response.state = OracleQueryState::COMPLETED;
  response.query_submitted = true;
  response.query_finished = true;
  response.original_b3_status = admission == AdmissionKind::ONLINE_ESTIMATE ?
    OracleB3Status::STALE : OracleB3Status::SUCCESS;
  response.admission_kind = admission;
  response.admitted_cost = cost;
  response.source_identity = source;
  response.identity_verified = true;
  response.contract_valid = true;
  response.submitted_at = t;
  response.completed_at = t + std::chrono::milliseconds(10);
  return response;
}
}

int main()
{
  using Clock = std::chrono::steady_clock;
  const auto t0 = Clock::now();
  const auto pool = make_pool();
  const auto source = identity();

  // Initial freeze recovery must be represented as a restartable result while
  // invalid/nonrecoverable failures remain non-restartable.
  SyntheticDecisionOracle initial_formal_failure(t0);
  initial_formal_failure.set_initial_failure({
      InitialFreezeFailureKind::RECOVERABLE_FORMAL_MAP_CHANGE,
      "INPUT_REFRESH_REQUIRED:FORMAL_MAP_OR_COST_CHANGE"});
  const auto initial_formal_result = run_decision_cycle(initial_formal_failure,
    DecisionCycleConfig{}, 1U);
  assert(initial_formal_result.selection_status == DecisionSelectionStatus::RESTART_REQUIRED &&
    initial_formal_result.stop_reason == DecisionStopReason::HARD_INVALIDATION &&
    initial_formal_result.terminal_stage == DecisionTerminalStage::INITIAL_FREEZE_ACQUIRE &&
    !initial_formal_result.selected_first && initial_formal_result.selected_sequence.empty() &&
    initial_formal_result.submitted_q == 0U);
  SyntheticDecisionOracle initial_bad_failure(t0);
  initial_bad_failure.set_initial_failure({
      InitialFreezeFailureKind::NONRECOVERABLE_CURRENCY_INVALIDATION,
      "NONRECOVERABLE_CURRENCY_INVALIDATION"});
  const auto initial_bad_result = run_decision_cycle(initial_bad_failure,
    DecisionCycleConfig{}, 1U);
  assert(initial_bad_result.selection_status != DecisionSelectionStatus::RESTART_REQUIRED);

  // A: an actual cycle admits e01, changes C_work, flips the first target,
  // and submits a second-phase query for the newly optimal sequence.
  DecisionCycleConfig flip_config;
  flip_config.horizon = 1U;
  flip_config.query_budget = 2U;
  flip_config.dp_budget = 20U;
  flip_config.phase1_alpha = 0.5;
  flip_config.cycle_duration = std::chrono::seconds(20);
  flip_config.cost_max_age = std::chrono::seconds(2);
  SyntheticDecisionOracle flip(t0);
  flip.set_initial_freeze({source, pool});
  flip.enqueue_query(completed_response(source, t0 + std::chrono::milliseconds(10),
    AdmissionKind::ONLINE_ESTIMATE, 100.0));
  flip.enqueue_query(completed_response(source, t0 + std::chrono::milliseconds(30),
    AdmissionKind::NO_RESULT));
  const auto flip_result = run_decision_cycle(flip, flip_config, 1U);
  assert(flip_result.selection_status == DecisionSelectionStatus::ONLINE_SELECTED);
  assert(flip_result.evidence_level == DecisionEvidenceLevel::ONLINE_HEURISTIC);
  assert(flip_result.query_trace.size() == 2U && flip_result.cost_update_trace.size() == 1U);
  const auto & flip_first = flip_result.query_trace.at(0U);
  const auto & flip_second = flip_result.query_trace.at(1U);
  assert((flip_first.edge == Edge{0U, 1U}) && flip_first.phase == QuerySelectionPhase::PHASE1);
  assert(flip_first.submitted && flip_first.submitted_at && flip_first.completed_at &&
    flip_first.used_at && *flip_first.submitted_at <= *flip_first.completed_at &&
    *flip_first.completed_at <= *flip_first.used_at && flip_first.admission_accepted &&
    flip_first.cost_after && *flip_first.cost_after == 100.0);
  assert(flip_result.cost_update_trace.front().edge == flip_first.edge &&
    flip_result.cost_update_trace.front().cost_before < 100.0 &&
    flip_result.cost_update_trace.front().cost_after == 100.0 &&
    flip_result.cost_update_trace.front().matrix_revision == 1U);
  assert(flip_second.phase == QuerySelectionPhase::PHASE2 && flip_second.submitted &&
    (flip_second.edge == Edge{0U, 2U}));
  assert(flip_result.selected_first && *flip_result.selected_first == 2U &&
    flip_result.selected_sequence == std::vector<std::size_t>{2U});
  assert(flip_result.submitted_q == 2U && flip_result.phase1_used == 1U &&
    flip_result.dp_solver_count <= flip_config.dp_budget);
  assert(flip_result.final_dp_attempted &&
    (flip_result.final_dp_executed || flip_result.final_dp_result_reused) &&
    flip_result.final_dp_input_matrix_revision &&
    *flip_result.final_dp_input_matrix_revision == flip_result.final_matrix_revision.value() &&
    flip_result.final_dp_input_matrix_digest &&
    !flip_result.final_dp_input_matrix_digest->empty());
  assert(flip_result.final_adopted_dp_matrix_kind == "WORKING" &&
    flip_result.final_adopted_dp_source == "FINAL_DP_RESULT" &&
    flip_result.final_adopted_dp_matrix_revision &&
    *flip_result.final_adopted_dp_matrix_revision == flip_result.final_matrix_revision.value());
  std::cout << "flip: initial_first=1 initial_sequence=[1] first_edge=(0,1) cost=" <<
    flip_result.cost_update_trace.front().cost_before << "->100 updated_first=2 "
    "updated_sequence=[2] second_edge=(0,2) submitted_q=" << flip_result.submitted_q <<
    " dp_solver_count=" << flip_result.dp_solver_count << '\n';

  // B: an admitted online cost is later revoked by the monotonic synthetic
  // clock, restores C_lower, and the final decision is a baseline fallback.
  DecisionCycleConfig expiry_config = flip_config;
  expiry_config.cost_max_age = std::chrono::milliseconds(50);
  SyntheticDecisionOracle expiry(t0);
  expiry.set_initial_freeze({source, pool});
  expiry.enqueue_query(completed_response(source, t0 + std::chrono::milliseconds(10),
    AdmissionKind::ONLINE_ESTIMATE, 100.0));
  expiry.enqueue_query(completed_response(source, t0 + std::chrono::milliseconds(200),
    AdmissionKind::NO_RESULT));
  const auto expiry_result = run_decision_cycle(expiry, expiry_config, 1U);
  assert(expiry_result.selection_status == DecisionSelectionStatus::FALLBACK_SELECTED &&
    expiry_result.evidence_level == DecisionEvidenceLevel::ONLINE_HEURISTIC);
  assert(expiry_result.cost_update_trace.size() == 1U && expiry_result.revocation_trace.size() == 1U);
  const auto & revoked = expiry_result.revocation_trace.front();
  assert(expiry_result.query_trace.front().admission_accepted &&
    expiry_result.cost_update_trace.front().matrix_revision == 1U &&
    revoked.freeze_id == source.freeze_id && (revoked.edge == Edge{0U, 1U}) &&
    revoked.old_cost == 100.0 && revoked.new_cost == expiry_result.cost_update_trace.front().cost_before &&
    revoked.matrix_revision == 2U && revoked.reason == "cost_expired_before_selection");
  assert(expiry_result.selected_first && *expiry_result.selected_first == 1U &&
    expiry_result.selected_sequence == std::vector<std::size_t>{1U} &&
    expiry_result.submitted_q == 2U && expiry_result.dp_solver_count <= expiry_config.dp_budget);
  assert(expiry_result.final_dp_attempted &&
    (expiry_result.final_dp_executed || expiry_result.final_dp_result_reused) &&
    expiry_result.final_dp_input_matrix_revision &&
    *expiry_result.final_dp_input_matrix_revision == expiry_result.final_matrix_revision.value());
  assert(expiry_result.final_adopted_dp_matrix_kind == "BASELINE" &&
    expiry_result.final_adopted_dp_matrix_revision &&
    *expiry_result.final_adopted_dp_matrix_revision == 0U);
  std::cout << "expiry: completed_at=20ms used_at=20ms revoked_at=210ms max_age=50ms cost=" <<
    revoked.old_cost << "->" << revoked.new_cost << " matrix_revision=1->" <<
    revoked.matrix_revision << '\n';

  // C: keep C_work different from C_lower, exhaust the DP budget after the
  // initial baseline computation, and verify the real baseline_result()
  // fallback rather than fabricating a fallback DecisionResult.
  DecisionCycleConfig budget_fallback_config = flip_config;
  budget_fallback_config.query_budget = 1U;
  budget_fallback_config.cycle_duration = std::chrono::milliseconds(15);
  SyntheticDecisionOracle budget_fallback(t0);
  budget_fallback.set_initial_freeze({source, pool});
  budget_fallback.enqueue_query(completed_response(source, t0 + std::chrono::milliseconds(10),
    AdmissionKind::ONLINE_ESTIMATE, 100.0));
  const auto budget_fallback_result = run_decision_cycle(budget_fallback, budget_fallback_config, 1U);
  assert(budget_fallback_result.cost_update_trace.size() == 1U &&
    budget_fallback_result.final_dp_attempted &&
    budget_fallback_result.final_dp_execution_status == "DEADLINE_EXPIRED" &&
    budget_fallback_result.final_dp_input_matrix_digest &&
    budget_fallback_result.final_adopted_dp_source == "BASELINE_DP_RESULT" &&
    budget_fallback_result.final_adopted_dp_matrix_kind == "BASELINE" &&
    budget_fallback_result.final_adopted_dp_matrix_revision &&
    *budget_fallback_result.final_adopted_dp_matrix_revision == 0U &&
    budget_fallback_result.final_adopted_dp_matrix_digest &&
    *budget_fallback_result.final_adopted_dp_matrix_digest !=
    *budget_fallback_result.final_dp_input_matrix_digest);
  assert(budget_fallback_result.evidence_level != DecisionEvidenceLevel::B3_OBSERVABLE_CURRENT);
  const auto identity_pool = make_pool(82U, 1U, "different-candidate-");
  const auto identity_source = identity(82U, 1U, 1U, 11U);
  SyntheticDecisionOracle identity_oracle(t0);
  identity_oracle.set_initial_freeze({identity_source, identity_pool});
  identity_oracle.enqueue_query(completed_response(identity_source,
    t0 + std::chrono::milliseconds(10), AdmissionKind::ONLINE_ESTIMATE, 100.0));
  const auto identity_result = run_decision_cycle(identity_oracle, budget_fallback_config, 1U);
  assert(identity_result.final_adopted_dp_candidate_mapping_digest &&
    budget_fallback_result.final_adopted_dp_candidate_mapping_digest &&
    *identity_result.final_adopted_dp_candidate_mapping_digest !=
    *budget_fallback_result.final_adopted_dp_candidate_mapping_digest);
  std::cout << "budget_fallback: final_status=" << budget_fallback_result.final_dp_execution_status <<
    " adopted_source=" << budget_fallback_result.final_adopted_dp_source << '\n';

  // R1: a real submission with an impossible TIMEOUT+B3_CURRENT combination
  // retains the query ledger entry but cannot alter C_work or yield a goal.
  SyntheticDecisionOracle forged(t0);
  forged.set_initial_freeze({source, pool});
  auto forged_response = completed_response(source, t0 + std::chrono::milliseconds(10),
    AdmissionKind::B3_CURRENT, 100.0);
  forged_response.original_b3_status = OracleB3Status::TIMEOUT;
  forged.enqueue_query(forged_response);
  const auto forged_result = run_decision_cycle(forged, flip_config, 1U);
  assert(forged_result.stop_reason == DecisionStopReason::ACTION_FAILURE &&
    forged_result.selection_status == DecisionSelectionStatus::NO_VALID_DECISION &&
    !forged_result.selected_first && forged_result.selected_sequence.empty() &&
    forged_result.submitted_q == 1U && forged_result.cost_update_trace.empty() &&
    forged_result.query_trace.size() == 1U &&
    forged_result.query_trace.front().stop_or_failure_reason ==
      "B3_CURRENT requires SUCCESS");

  // B4-T1: only a typed, trusted explicit-unreachable response may remove an
  // edge from C_work.  It is still a consumed query and never B3 admission.
  SyntheticDecisionOracle trusted_unreachable(t0);
  trusted_unreachable.set_initial_freeze({source, pool});
  auto unreachable_response = completed_response(source,
    t0 + std::chrono::milliseconds(10), AdmissionKind::NO_RESULT);
  unreachable_response.original_b3_status = OracleB3Status::FAILURE;
  unreachable_response.failure_kind = OracleFailureKind::TRUSTED_EXPLICIT_UNREACHABLE;
  unreachable_response.reason = "NO_VALID_PATH";
  trusted_unreachable.enqueue_query(unreachable_response);
  DecisionCycleConfig unreachable_config = flip_config;
  unreachable_config.query_budget = 1U;
  unreachable_config.query_selection_policy = QuerySelectionPolicy::PAPER_LAYERED_OURS_V2;
  const auto trusted_result = run_decision_cycle(trusted_unreachable, unreachable_config, 1U);
  assert(trusted_result.submitted_q == 1U && trusted_result.cost_update_trace.size() == 1U &&
    std::isinf(trusted_result.cost_update_trace.front().cost_after) &&
    trusted_result.query_trace.front().failure_kind ==
      OracleFailureKind::TRUSTED_EXPLICIT_UNREACHABLE &&
    trusted_result.query_trace.front().stop_or_failure_reason ==
      "TRUSTED_EXPLICIT_UNREACHABLE");

  // An untrusted failure with the same human-readable reason is retained as a
  // failure observation and cannot be converted into an inaccessible edge.
  SyntheticDecisionOracle untrusted_failure(t0);
  untrusted_failure.set_initial_freeze({source, pool});
  auto untrusted_response = unreachable_response;
  untrusted_response.failure_kind = OracleFailureKind::UNTRUSTED_FAILURE;
  untrusted_failure.enqueue_query(untrusted_response);
  const auto untrusted_result = run_decision_cycle(untrusted_failure, unreachable_config, 1U);
  assert(untrusted_result.submitted_q == 1U && untrusted_result.cost_update_trace.empty() &&
    untrusted_result.query_trace.front().failure_kind == OracleFailureKind::UNTRUSTED_FAILURE);

  // R2: the final/current currency observation invalidates the frozen input;
  // no stale baseline answer may survive.
  DecisionCycleConfig one_query = flip_config;
  one_query.query_budget = 1U;
  SyntheticDecisionOracle final_invalid(t0);
  final_invalid.set_initial_freeze({source, pool});
  OracleCurrencyObservation hard_currency;
  hard_currency.raw_cost_changed = true;
  final_invalid.enqueue_currency(hard_currency);
  final_invalid.enqueue_query(completed_response(source, t0 + std::chrono::milliseconds(10),
    AdmissionKind::NO_RESULT));
  const auto final_invalid_result = run_decision_cycle(final_invalid, one_query, 1U);
  assert(final_invalid_result.stop_reason == DecisionStopReason::HARD_INVALIDATION &&
    final_invalid_result.terminal_stage == DecisionTerminalStage::DECISION_CURRENCY_CHECK &&
    final_invalid_result.submitted_q == 0U &&
    final_invalid_result.selection_status == DecisionSelectionStatus::RESTART_REQUIRED &&
    final_invalid_result.reason == "INPUT_REFRESH_REQUIRED:FORMAL_MAP_OR_COST_CHANGE" &&
    !final_invalid_result.selected_first && final_invalid_result.selected_sequence.empty());
  assert(!final_invalid_result.final_dp_executed &&
    !final_invalid_result.final_dp_input_matrix_revision &&
    !final_invalid_result.final_dp_input_matrix_digest);

  // A1/A2: occupancy and rolling-window geometry changes invalidate the old
  // result but qualify only for a fresh-input re-entry when geometry identity
  // remains compatible.  The old selection is never retained.
  SyntheticDecisionOracle rolling_map(t0);
  rolling_map.set_initial_freeze({source, pool});
  OracleCurrencyObservation rolling_currency;
  rolling_currency.occupancy_changed = true;
  rolling_currency.geometry_incompatible = true;
  rolling_currency.geometry_reentry_compatible = true;
  rolling_map.enqueue_currency(rolling_currency);
  const auto rolling_result = run_decision_cycle(rolling_map, one_query, 1U);
  assert(rolling_result.selection_status == DecisionSelectionStatus::RESTART_REQUIRED &&
    rolling_result.reason == "INPUT_REFRESH_REQUIRED:FORMAL_MAP_OR_COST_CHANGE" &&
    !rolling_result.selected_first && rolling_result.selected_sequence.empty());

  // A7/A8: an unqualified geometry change remains a hard non-recoverable
  // invalidation; the new re-entry category is not a substring-based bypass.
  SyntheticDecisionOracle unsafe_geometry(t0);
  unsafe_geometry.set_initial_freeze({source, pool});
  OracleCurrencyObservation unsafe_currency = rolling_currency;
  unsafe_currency.geometry_reentry_compatible = false;
  unsafe_geometry.enqueue_currency(unsafe_currency);
  const auto unsafe_result = run_decision_cycle(unsafe_geometry, one_query, 1U);
  assert(unsafe_result.selection_status == DecisionSelectionStatus::NO_VALID_DECISION &&
    unsafe_result.reason == "NONRECOVERABLE_CURRENCY_INVALIDATION" &&
    !unsafe_result.selected_first && unsafe_result.selected_sequence.empty());

  // D1: a hard currency result attached to a completed query is attributed to
  // the post-query check and is not overwritten by final output handling.
  SyntheticDecisionOracle post_query(t0);
  post_query.set_initial_freeze({source, pool});
  post_query.enqueue_currency({});
  auto post_response = completed_response(source, t0 + std::chrono::milliseconds(10),
    AdmissionKind::NO_RESULT);
  post_response.currency.raw_cost_changed = true;
  post_query.enqueue_query(post_response);
  const auto post_result = run_decision_cycle(post_query, one_query, 1U);
  assert(post_result.stop_reason == DecisionStopReason::HARD_INVALIDATION &&
    post_result.terminal_stage == DecisionTerminalStage::POST_QUERY_CURRENCY_CHECK &&
    post_result.submitted_q == 1U);
  assert(!post_result.final_dp_executed);

  // D2: only a new hard result at the final output check gets the final stage.
  SyntheticDecisionOracle final_stage(t0);
  final_stage.set_initial_freeze({source, pool});
  final_stage.enqueue_currency({});
  final_stage.enqueue_query(completed_response(source, t0 + std::chrono::milliseconds(10),
    AdmissionKind::NO_RESULT));
  final_stage.enqueue_currency({});
  OracleCurrencyObservation final_hard;
  final_hard.raw_cost_changed = true;
  final_hard.geometry_incompatible = true;
  final_hard.geometry_reentry_compatible = true;
  final_stage.enqueue_currency(final_hard);
  const auto final_stage_result = run_decision_cycle(final_stage, one_query, 1U);
  assert(final_stage_result.stop_reason == DecisionStopReason::HARD_INVALIDATION &&
    final_stage_result.terminal_stage == DecisionTerminalStage::FINAL_OUTPUT_CURRENCY_CHECK &&
    final_stage_result.selection_status == DecisionSelectionStatus::RESTART_REQUIRED &&
    final_stage_result.reason == "INPUT_REFRESH_REQUIRED:FORMAL_MAP_OR_COST_CHANGE" &&
    !final_stage_result.selected_first && final_stage_result.selected_sequence.empty());

  // P0 G7: two successive zero-query decisions must build and solve against
  // distinct frozen input identities.  Equal matrix values are allowed; the
  // source identity, DP input digest and decision result must still be new.
  const auto chain_source_1 = identity(90U, 17U, 101U, 501U);
  auto chain_source_2 = identity(90U, 18U, 102U, 502U);
  chain_source_2.cost_content_version = 6U;
  const auto chain_pool_1 = make_pool(90U, 17U);
  const auto chain_pool_2 = make_pool(90U, 18U);
  DecisionCycleConfig heuristic_zero_query = flip_config;
  heuristic_zero_query.query_budget = 0U;
  heuristic_zero_query.horizon = 2U;
  heuristic_zero_query.dp_budget = 8U;
  SyntheticDecisionOracle chain_1(t0);
  chain_1.set_initial_freeze({chain_source_1, chain_pool_1});
  chain_1.enqueue_currency({});
  chain_1.enqueue_currency({});
  const auto chain_result_1 = run_decision_cycle(chain_1, heuristic_zero_query, 101U);
  SyntheticDecisionOracle chain_2(t0);
  chain_2.set_initial_freeze({chain_source_2, chain_pool_2});
  chain_2.enqueue_currency({});
  chain_2.enqueue_currency({});
  const auto chain_result_2 = run_decision_cycle(chain_2, heuristic_zero_query, 102U);
  std::cout << "chain: status1=" << static_cast<int>(chain_result_1.selection_status)
    << " status2=" << static_cast<int>(chain_result_2.selection_status)
    << " dp1=" << chain_result_1.final_dp_attempted << " dp2=" << chain_result_2.final_dp_attempted
    << " bdp1=" << chain_result_1.baseline_dp_count << " bdp2=" << chain_result_2.baseline_dp_count
    << " reason1=" << chain_result_1.reason << " reason2=" << chain_result_2.reason
    << " selected1=" << chain_result_1.selected_first.has_value()
    << " selected2=" << chain_result_2.selected_first.has_value() << '\n';
  assert(chain_result_1.submitted_q == 0U && chain_result_2.submitted_q == 0U &&
    chain_result_1.baseline_dp_count == 1U && chain_result_2.baseline_dp_count == 1U &&
    chain_result_1.source_identity.candidate_batch_id !=
    chain_result_2.source_identity.candidate_batch_id &&
    chain_result_1.source_identity.cost_content_version !=
    chain_result_2.source_identity.cost_content_version &&
    chain_result_1.selected_first && chain_result_2.selected_first);

  // R3: a B3_CURRENT admission in an old freeze cannot upgrade the final
  // replacement freeze's evidence level.
  SyntheticDecisionOracle refrozen(t0);
  refrozen.set_initial_freeze({source, pool});
  refrozen.enqueue_currency({});
  refrozen.enqueue_currency(hard_currency);
  refrozen.enqueue_currency({});
  refrozen.enqueue_query(completed_response(source, t0 + std::chrono::milliseconds(10),
    AdmissionKind::B3_CURRENT, 100.0));
  const auto replacement_source = identity(82U, 2U, 1U, 11U);
  refrozen.enqueue_refreeze({replacement_source, make_pool(82U, 2U)});
  refrozen.enqueue_query(completed_response(replacement_source, t0 + std::chrono::milliseconds(30),
    AdmissionKind::NO_RESULT));
  const auto refrozen_result = run_decision_cycle(refrozen, one_query, 1U);
  assert(refrozen_result.final_freeze_id == 11U && refrozen_result.refreeze_count == 1U &&
    refrozen_result.selection_status == DecisionSelectionStatus::FALLBACK_SELECTED &&
    refrozen_result.evidence_level == DecisionEvidenceLevel::ONLINE_HEURISTIC &&
    refrozen_result.cost_update_trace.size() == 1U &&
    refrozen_result.cost_update_trace.front().freeze_id == 10U);

  // R4: unconfirmed cleanup is terminal: exactly one submitted query, no
  // extra result construction and no dispatchable first target.
  SyntheticDecisionOracle cleanup(t0);
  cleanup.set_initial_freeze({source, pool});
  auto cleanup_response = completed_response(source, t0 + std::chrono::milliseconds(10),
    AdmissionKind::NO_RESULT);
  cleanup_response.cleanup = OracleCleanupStatus::UNCONFIRMED;
  cleanup.enqueue_query(cleanup_response);
  cleanup.enqueue_query(completed_response(source, t0 + std::chrono::milliseconds(30),
    AdmissionKind::NO_RESULT));
  const auto cleanup_result = run_decision_cycle(cleanup, flip_config, 1U);
  assert(cleanup_result.selection_status == DecisionSelectionStatus::QUERY_CLEANUP_UNCONFIRMED &&
    cleanup_result.stop_reason == DecisionStopReason::CLEANUP_UNCONFIRMED &&
    cleanup_result.submitted_q == 1U && cleanup_result.query_trace.size() == 1U &&
    !cleanup_result.selected_first && cleanup_result.selected_sequence.empty());

  // Basic NOT_SUBMITTED consistency: it consumes no query budget.
  SyntheticDecisionOracle normal(t0);
  normal.set_initial_freeze({source, pool});
  normal.enqueue_query(completed_response(source, t0 + std::chrono::milliseconds(10), AdmissionKind::NO_RESULT));
  normal.enqueue_query(completed_response(source, t0 + std::chrono::milliseconds(30), AdmissionKind::NO_RESULT));
  DecisionCycleConfig config = flip_config;
  config.horizon = 2U;
  const auto normal_result = run_decision_cycle(normal, config, 1U);
  assert(normal_result.selection_status == DecisionSelectionStatus::FALLBACK_SELECTED);
  assert(normal_result.submitted_q == 2U && normal_result.baseline_dp_count == 1U);
  assert(normal_result.query_trace.size() == 2U);
  assert(normal_result.query_trace.front().submitted);

  SyntheticDecisionOracle failed(t0);
  failed.set_initial_freeze({source, pool});
  OracleQueryResponse not_submitted;
  not_submitted.reason = "submission rejected";
  failed.enqueue_query(not_submitted);
  const auto failed_result = run_decision_cycle(failed, config, 1U);
  assert(failed_result.stop_reason == DecisionStopReason::ACTION_FAILURE &&
    failed_result.selection_status == DecisionSelectionStatus::NO_VALID_DECISION &&
    failed_result.submitted_q == 0U && failed_result.query_trace.size() == 1U);

  // T1: explicit BASELINE_FALLBACK uses the production C_lower DP path.  A
  // raw-Costmap-only change is retained as evidence but does not block the
  // zero-query output; no Planner query is submitted.
  DecisionCycleConfig baseline_config = config;
  baseline_config.query_budget = 0U;
  baseline_config.baseline_fallback = true;
  SyntheticDecisionOracle baseline(t0);
  baseline.set_initial_freeze({source, pool});
  OracleCurrencyObservation raw_only;
  raw_only.raw_cost_changed = true;
  baseline.enqueue_currency(raw_only);
  baseline.enqueue_currency(raw_only);
  const auto baseline_result = run_decision_cycle(baseline, baseline_config, 1U);
  assert(baseline_result.selection_status == DecisionSelectionStatus::FALLBACK_SELECTED &&
    baseline_result.baseline_output_eligible && baseline_result.baseline_raw_cost_changed &&
    baseline_result.submitted_q == 0U && baseline_result.baseline_dp_count == 1U &&
    baseline_result.final_adopted_dp_matrix_kind == "BASELINE" &&
    baseline_result.final_adopted_dp_matrix_revision &&
    *baseline_result.final_adopted_dp_matrix_revision == 0U);

  // G0: a normal HEURISTIC zero-query cycle is distinct from the explicit
  // BASELINE_FALLBACK path above.  Production DP still computes a legal
  // selection, while no refinement query or cost update is attempted.
  DecisionCycleConfig zero_query_config = config;
  zero_query_config.query_budget = 0U;
  zero_query_config.baseline_fallback = false;
  SyntheticDecisionOracle zero_query(t0);
  zero_query.set_initial_freeze({source, pool});
  zero_query.enqueue_currency({});
  zero_query.enqueue_currency({});
  const auto zero_query_result = run_decision_cycle(zero_query, zero_query_config, 1U);
  assert(zero_query_result.submitted_q == 0U && zero_query_result.query_trace.empty());
  assert(zero_query_result.cost_update_trace.empty());
  assert(zero_query_result.final_dp_attempted);
  assert(zero_query_result.selection_status == DecisionSelectionStatus::FALLBACK_SELECTED);
  assert(!zero_query_result.baseline_output_eligible);
  assert(zero_query_result.final_adopted_dp_matrix_kind == "BASELINE");
  assert(zero_query_result.reason != "BASELINE_FALLBACK_SELECTED");

  // T2 negative case: raw Costmap change combined with an epoch/identity
  // invalidation cannot enter the baseline path.
  SyntheticDecisionOracle baseline_blocked(t0);
  baseline_blocked.set_initial_freeze({source, pool});
  OracleCurrencyObservation mixed_invalid = raw_only;
  mixed_invalid.epoch_changed = true;
  baseline_blocked.enqueue_currency(mixed_invalid);
  const auto baseline_blocked_result = run_decision_cycle(
    baseline_blocked, baseline_config, 1U);
  assert(baseline_blocked_result.selection_status == DecisionSelectionStatus::NO_VALID_DECISION &&
    !baseline_blocked_result.baseline_output_eligible &&
    baseline_blocked_result.baseline_rejection_reason == "BASELINE_CURRENCY_INELIGIBLE" &&
    baseline_blocked_result.submitted_q == 0U);

  // T2 final-output negative case: an occupancy update after baseline DP
  // must invalidate the output even when the initial observation was valid.
  SyntheticDecisionOracle baseline_final_occupancy(t0);
  baseline_final_occupancy.set_initial_freeze({source, pool});
  baseline_final_occupancy.enqueue_currency({});
  OracleCurrencyObservation occupancy_at_output;
  occupancy_at_output.occupancy_changed = true;
  baseline_final_occupancy.enqueue_currency(occupancy_at_output);
  const auto baseline_final_occupancy_result = run_decision_cycle(
    baseline_final_occupancy, baseline_config, 1U);
  assert(baseline_final_occupancy_result.selection_status ==
    DecisionSelectionStatus::NO_VALID_DECISION &&
    baseline_final_occupancy_result.terminal_stage ==
    DecisionTerminalStage::FINAL_OUTPUT_CURRENCY_CHECK &&
    baseline_final_occupancy_result.baseline_rejection_reason ==
    "BASELINE_FINAL_CURRENCY_INELIGIBLE" &&
    baseline_final_occupancy_result.submitted_q == 0U);
  std::cout << "T1 baseline raw-only fallback PASS; T2 complete initial/final qualification PASS\n";

  // R6: independent small exact-K reference remains a direct check on the
  // final working matrix semantics used by the cycle tests above.
  const auto flip_source = identity(81U, 1U, 1U, 10U);
  auto flip_context = make_decision_context(1U, 1U, 2U, 10U, 0.0, 1U, 0U,
    std::chrono::seconds(5), std::chrono::seconds(20), t0);
  CostMatrix flip_matrix(2U);
  flip_matrix(0U, 1U) = 1.0;
  flip_matrix(0U, 2U) = 3.0;
  flip_matrix(1U, 2U) = 1.0;
  flip_matrix(2U, 1U) = 1.0;
  FrozenDecisionContext flip_frozen(flip_source, 1U, {1.0, 0.0, 1.0,
      EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED, 0.0, 0.0, 1.0e-9},
    flip_matrix);
  flip_context.current_freeze_id = 10U;
  flip_context.last_frozen_source_identity = flip_source;
  flip_context.used_freeze_ids.insert(10U);
  DpBudgetExecutor flip_executor(flip_context);
  const auto before_flip = flip_executor.solve_first_target(flip_frozen, false, t0);
  assert(before_flip.competition && before_flip.competition->selected_first == 1U);
  flip_frozen.edge_states.at(Edge{0U, 1U}).attempted = true;
  assert(apply_admitted_cost(flip_frozen, Edge{0U, 1U}, AdmissionKind::ONLINE_ESTIMATE, 5.0,
    t0, t0 + std::chrono::milliseconds(10), flip_source, std::chrono::seconds(1)) ==
    DecisionOperationStatus::ACCEPTED);
  const auto after_flip = flip_executor.solve_first_target(flip_frozen, true, t0);
  assert(after_flip.competition && after_flip.competition->selected_first == 2U &&
    after_flip.competition->selected_sequence.size() == 1U &&
    after_flip.competition->selected_sequence.front() == 2U &&
    flip_frozen.matrix_revision == 1U);

  // FULL-PLANCOST production entry: every legal directed relation is queried
  // exactly once, physical Planner lengths are recorded separately, and the
  // final selector is reached only after FULL_MATRIX_RESOLVED.
  DecisionCycleConfig full_config;
  full_config.horizon = 2U;
  full_config.query_budget = 1U;  // must not cap the full-matrix mode
  full_config.dp_budget = 32U;
  full_config.cycle_duration = std::chrono::seconds(20);
  full_config.cost_max_age = std::chrono::seconds(2);
  full_config.query_selection_policy = QuerySelectionPolicy::FULL_PLANCOST_DA_DIRECTION_V1;
  SyntheticDecisionOracle full(t0);
  full.set_initial_freeze({source, pool});
  const std::vector<Edge> expected_full_edges{
    {0U, 1U}, {0U, 2U}, {0U, 3U}, {1U, 2U}, {1U, 3U},
    {2U, 1U}, {2U, 3U}, {3U, 1U}, {3U, 2U}};
  for (std::size_t index = 0U; index < expected_full_edges.size(); ++index) {
    auto response = completed_response(source,
      t0 + std::chrono::milliseconds(static_cast<int>(10U * (index + 1U))),
      AdmissionKind::B3_CURRENT, 3.0 + static_cast<double>(index));
    response.physical_path_length_m = 2.0 + static_cast<double>(index);
    full.enqueue_query(response);
  }
  const auto full_result = run_decision_cycle(full, full_config, 1U);
  assert(full_result.matrix_query_status == "FULL_MATRIX_RESOLVED");
  assert(full_result.expected_relation_count == 9U &&
    full_result.resolved_relation_count == 9U && full_result.submitted_q == 9U);
  assert(full_result.query_trace.size() == expected_full_edges.size());
  for (std::size_t index = 0U; index < expected_full_edges.size(); ++index) {
    assert(full_result.query_trace[index].edge == expected_full_edges[index]);
    assert(full_result.query_trace[index].physical_path_length_m &&
      *full_result.query_trace[index].physical_path_length_m == 2.0 + static_cast<double>(index));
  }
  assert(full_result.selection_status == DecisionSelectionStatus::ONLINE_SELECTED &&
    full_result.decision_mode == QuerySelectionMode::FULL_MATRIX &&
    full_result.physical_distance_source == "PLANNER_PATH_LENGTH_METRES" &&
    !full_result.first_goal_scores.empty());
  std::cout << "FULL_PLANCOST_DA_DIRECTION_V1 production cycle PASS: relations=" <<
    full_result.resolved_relation_count << " queries=" << full_result.submitted_q << '\n';

  // V3 rolling matrix: a successful physical query whose final Currency
  // observation is raw-Costmap-only stale is usable as ONLINE_ESTIMATE, never
  // as B3_CURRENT, and retains the full directed relation count.
  SyntheticDecisionOracle rolling_v3(t0);
  rolling_v3.set_initial_freeze({source, pool});
  for (std::size_t index = 0U; index < expected_full_edges.size(); ++index) {
    auto response = completed_response(source,
      t0 + std::chrono::milliseconds(static_cast<int>(10U * (index + 1U))),
      AdmissionKind::ONLINE_ESTIMATE, 4.0 + static_cast<double>(index));
    response.original_b3_status = OracleB3Status::SUCCESS;
    response.currency.raw_cost_changed = true;
    response.currency.rolling_matrix_eligible = true;
    response.physical_path_length_m = 2.5 + static_cast<double>(index);
    rolling_v3.enqueue_query(response);
  }
  const auto rolling_v3_result = run_decision_cycle(rolling_v3, full_config, 1U);
  assert(rolling_v3_result.matrix_query_status == "FULL_MATRIX_RESOLVED" &&
    rolling_v3_result.matrix_semantics == "ROLLING_PLANNER_MATRIX" &&
    rolling_v3_result.resolved_relation_count == expected_full_edges.size() &&
    rolling_v3_result.selection_status == DecisionSelectionStatus::ONLINE_SELECTED);
  for (const auto & trace : rolling_v3_result.query_trace) {
    assert(trace.admission_kind == AdmissionKind::ONLINE_ESTIMATE && trace.admission_accepted);
  }
  std::cout << "FULL_PLANCOST_ROLLING_MATRIX production cycle PASS: relations=" <<
    rolling_v3_result.resolved_relation_count << '\n';

  // V5 entry: occupancy content changes remain rolling planner estimates but
  // do not become B3_CURRENT; structural identity failures remain blocked.
  SyntheticDecisionOracle rolling_v5(t0);
  rolling_v5.set_initial_freeze({source, pool});
  for (std::size_t index = 0U; index < expected_full_edges.size(); ++index) {
    auto response = completed_response(source,
      t0 + std::chrono::milliseconds(static_cast<int>(20U * (index + 1U))),
      AdmissionKind::ONLINE_ESTIMATE, 5.0 + static_cast<double>(index));
    response.original_b3_status = OracleB3Status::SUCCESS;
    response.verified_edge = expected_full_edges[index];
    response.verified_session_id = source.candidate_session_id;
    response.verified_batch_id = source.candidate_batch_id;
    response.verified_frame_id = "map";
    response.verified_epoch = source.map_epoch;
    response.currency.occupancy_changed = true;
    response.currency.rolling_matrix_eligible = true;
    response.physical_path_length_m = 3.5 + static_cast<double>(index);
    rolling_v5.enqueue_query(response);
  }
  const auto rolling_v5_result = run_full_plancost_rolling_decision(rolling_v5, full_config, 1U);
  assert(rolling_v5_result.matrix_query_status == "FULL_MATRIX_RESOLVED" &&
    rolling_v5_result.resolved_relation_count == expected_full_edges.size() &&
    rolling_v5_result.selection_status == DecisionSelectionStatus::ONLINE_SELECTED);
  assert(rolling_v5_result.query_trace.size() == expected_full_edges.size());
  int index_v639 = 0;
  for (const auto & trace : rolling_v5_result.query_trace) {
    const auto submitted = t0 + std::chrono::milliseconds(20 * ++index_v639);
    assert(trace.submitted_at == submitted);
    assert(trace.completed_at == submitted + std::chrono::milliseconds(10));
    assert(trace.used_at && *trace.used_at >= *trace.completed_at);
    assert(trace.admission_kind == AdmissionKind::ONLINE_ESTIMATE && trace.admission_accepted);
  }
  std::cout << "FULL_PLANCOST_V5_ROLLING_CONTENT production entry PASS\n";

  SyntheticDecisionOracle rolling_identity_failure(t0);
  rolling_identity_failure.set_initial_freeze({source, pool});
  auto bad_identity_response = completed_response(source,
    t0 + std::chrono::milliseconds(20), AdmissionKind::DIAGNOSTIC_ONLY);
  bad_identity_response.verified_edge = expected_full_edges.front();
  bad_identity_response.verified_session_id = source.candidate_session_id;
  bad_identity_response.verified_batch_id = source.candidate_batch_id;
  bad_identity_response.verified_frame_id = "map";
  bad_identity_response.verified_epoch = source.map_epoch;
  bad_identity_response.currency.candidate_changed = true;
  rolling_identity_failure.enqueue_query(bad_identity_response);
  const auto rolling_identity_result = run_full_plancost_rolling_decision(
    rolling_identity_failure, full_config, 1U);
  assert(rolling_identity_result.selection_status == DecisionSelectionStatus::NO_VALID_DECISION &&
    rolling_identity_result.stop_reason == DecisionStopReason::HARD_INVALIDATION &&
    rolling_identity_result.reason.find("PARTIAL_MATRIX_UNUSABLE") != std::string::npos);
  std::cout << "FULL_PLANCOST_V6_STRUCTURAL_IDENTITY_BLOCK PASS\n";

  // A partial matrix may be used only when the exact-K DP sequence is formed
  // entirely from admitted edges. Unknown relations are excluded, not
  // reinterpreted as physical no-path results.
  SyntheticDecisionOracle partial(t0);
  partial.set_initial_freeze({source, pool});
  for (std::size_t index = 0U; index < expected_full_edges.size(); ++index) {
    const auto edge = expected_full_edges[index];
    if (edge == Edge{0U, 1U} || edge == Edge{1U, 2U}) {
      auto response = completed_response(source,
        t0 + std::chrono::milliseconds(static_cast<int>(10U * (index + 1U))),
        AdmissionKind::B3_CURRENT, 3.0);
      response.physical_path_length_m = 3.0;
      partial.enqueue_query(response);
    } else {
      partial.enqueue_query(completed_response(source,
        t0 + std::chrono::milliseconds(static_cast<int>(10U * (index + 1U))),
        AdmissionKind::NO_RESULT));
    }
  }
  const auto partial_result = run_decision_cycle(partial, full_config, 1U);
  const std::vector<std::size_t> expected_partial_sequence{1U, 2U};
  assert(partial_result.matrix_query_status == "PARTIAL_MATRIX_USABLE" &&
    partial_result.partial_matrix_usable && partial_result.partial_matrix_unknown_edge_count == 7U &&
    partial_result.selected_sequence == expected_partial_sequence);

  SyntheticDecisionOracle unusable(t0);
  unusable.set_initial_freeze({source, pool});
  for (std::size_t index = 0U; index < expected_full_edges.size(); ++index) {
    auto response = completed_response(source,
      t0 + std::chrono::milliseconds(static_cast<int>(10U * (index + 1U))),
      expected_full_edges[index] == Edge{0U, 1U} ? AdmissionKind::B3_CURRENT : AdmissionKind::NO_RESULT,
      expected_full_edges[index] == Edge{0U, 1U} ? std::optional<double>(3.0) : std::nullopt);
    if (expected_full_edges[index] == Edge{0U, 1U}) {
      response.physical_path_length_m = 3.0;
    }
    unusable.enqueue_query(response);
  }
  const auto unusable_result = run_decision_cycle(unusable, full_config, 1U);
  assert(unusable_result.matrix_query_status == "PARTIAL_MATRIX_UNUSABLE" &&
    !unusable_result.partial_matrix_usable && !unusable_result.selected_first);
  std::cout << "PARTIAL_MATRIX_USABLE_AND_UNUSABLE_BOUNDARIES PASS\n";

  std::cout << "D-Fix-2.3 decision cycle tests passed\n";
}
