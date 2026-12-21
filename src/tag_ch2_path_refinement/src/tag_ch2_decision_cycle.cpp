#include "tag_ch2_path_refinement/tag_ch2_decision_cycle.hpp"
#include "tag_ch2_path_refinement/tag_ch2_full_plancost.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iomanip>
#include <set>
#include <sstream>

namespace tag_ch2
{
namespace
{
bool is_full_plancost_policy(QuerySelectionPolicy policy)
{
  return policy == QuerySelectionPolicy::FULL_PLANCOST_DP_V1 ||
    policy == QuerySelectionPolicy::FULL_PLANCOST_DA_V1 ||
    policy == QuerySelectionPolicy::FULL_PLANCOST_DIRECTION_V1 ||
    policy == QuerySelectionPolicy::FULL_PLANCOST_DA_DIRECTION_V1;
}

std::vector<Edge> full_matrix_edges(std::size_t candidates)
{
  std::vector<Edge> edges;
  edges.reserve(candidates * candidates);
  for (std::size_t source = 0U; source <= candidates; ++source) {
    for (std::size_t target = 1U; target <= candidates; ++target) {
      if (source != target) {edges.push_back({source, target});}
    }
  }
  return edges;
}

FirstGoalFusionMode fusion_mode_for(QuerySelectionPolicy policy)
{
  switch (policy) {
    case QuerySelectionPolicy::FULL_PLANCOST_DA_V1:
      return FirstGoalFusionMode::DISTANCE_ADVANTAGE;
    case QuerySelectionPolicy::FULL_PLANCOST_DIRECTION_V1:
      return FirstGoalFusionMode::DIRECTION_ONLY;
    case QuerySelectionPolicy::FULL_PLANCOST_DA_DIRECTION_V1:
      return FirstGoalFusionMode::DISTANCE_AND_DIRECTION;
    case QuerySelectionPolicy::FULL_PLANCOST_DP_V1:
    default:
      return FirstGoalFusionMode::DP_ONLY;
  }
}

bool matrices_equal(const FrozenDecisionContext & frozen)
{
  if (frozen.C_work.node_count() != frozen.C_lower.node_count()) {return false;}
  for (std::size_t source = 0U; source < frozen.C_work.node_count(); ++source) {
    for (std::size_t target = 0U; target < frozen.C_work.node_count(); ++target) {
      if (frozen.C_work(source, target) != frozen.C_lower(source, target)) {return false;}
    }
  }
  return true;
}

std::size_t restrict_partial_matrix_to_admitted_edges(FrozenDecisionContext & frozen)
{
  std::size_t unknown = 0U;
  for (auto & item : frozen.edge_states) {
    if (item.second.admitted) {continue;}
    ++unknown;
    if (std::isfinite(frozen.C_work(item.first.source, item.first.target))) {
      frozen.C_work(item.first.source, item.first.target) = kInfinity;
      ++frozen.matrix_revision;
    }
    if (item.second.rejection_or_revocation_reason.empty()) {
      item.second.rejection_or_revocation_reason = "UNKNOWN_NOT_USED_IN_PARTIAL_MATRIX_DP";
    }
  }
  return unknown;
}

bool sequence_uses_only_admitted_edges(
  const FrozenDecisionContext & frozen, const std::vector<std::size_t> & sequence)
{
  std::size_t source = 0U;
  for (const auto target : sequence) {
    const auto found = frozen.edge_states.find(Edge{source, target});
    if (found == frozen.edge_states.end() || !found->second.admitted) {return false;}
    source = target;
  }
  return !sequence.empty();
}

bool hard_response(const OracleCurrencyObservation & observation)
{
  return observation.hard_invalid();
}

bool full_plancost_rolling_hard_response(const OracleCurrencyObservation & observation)
{
  // Content versions are expected to move during rolling exploration.  These
  // structural/source/action prerequisites are not relaxed by V5.
  return observation.candidate_changed || observation.epoch_changed ||
    observation.geometry_incompatible || observation.endpoints_changed ||
    observation.parameter_changed || observation.planner_config_changed ||
    observation.source_missing;
}

// A changing rolling Costmap invalidates the frozen decision, but is safe to
// recover only when no identity, endpoint, parameter or source contract was
// violated.  The old matrix/result must never be reused in this case.
bool input_refresh_eligible(const OracleCurrencyObservation & observation)
{
  const bool formal_map_or_cost_change = observation.occupancy_changed ||
    observation.raw_cost_changed || observation.geometry_incompatible;
  const bool geometry_safe = !observation.geometry_incompatible ||
    observation.geometry_reentry_compatible;
  return formal_map_or_cost_change && geometry_safe &&
    !observation.candidate_changed && !observation.epoch_changed &&
    !observation.endpoints_changed && !observation.parameter_changed &&
    !observation.planner_config_changed && !observation.source_missing;
}

std::string matrix_digest(const FrozenDecisionContext & frozen, bool working)
{
  // Deterministic FNV-1a over dimensions, row-major matrix values and the
  // candidate-index domain.  This is an audit identity, not a cryptographic
  // commitment, and intentionally depends only on DP-relevant content.
  std::uint64_t hash = 1469598103934665603ULL;
  const auto mix = [&hash](const void * data, std::size_t size) {
      const auto * bytes = static_cast<const unsigned char *>(data);
      for (std::size_t i = 0; i < size; ++i) {hash = (hash ^ bytes[i]) * 1099511628211ULL;}
    };
  const auto n = frozen.C_work.node_count();
  mix(&n, sizeof(n));
  for (std::size_t source = 0U; source < n; ++source) {
    mix(&source, sizeof(source));
    for (std::size_t target = 0U; target < n; ++target) {
      mix(&target, sizeof(target));
      const double value = working ? frozen.C_work(source, target) : frozen.C_lower(source, target);
      mix(&value, sizeof(value));
    }
  }
  std::ostringstream out;
  out << std::hex << std::setw(16) << std::setfill('0') << hash;
  return out.str();
}

std::string candidate_mapping_digest(const FrozenDecisionContext & frozen)
{
  std::uint64_t hash = 1469598103934665603ULL;
  const auto mix = [&hash](const void * data, std::size_t size) {
      const auto * bytes = static_cast<const unsigned char *>(data);
      for (std::size_t i = 0; i < size; ++i) {hash = (hash ^ bytes[i]) * 1099511628211ULL;}
    };
  for (const auto byte : frozen.candidate_mapping_identity) {
    mix(&byte, sizeof(byte));
  }
  for (const auto & item : frozen.edge_states) {
    mix(&item.first.source, sizeof(item.first.source));
    mix(&item.first.target, sizeof(item.first.target));
  }
  std::ostringstream out;
  out << std::hex << std::setw(16) << std::setfill('0') << hash;
  return out.str();
}

bool valid_query_response(
  const OracleQueryResponse & response, const FrozenSourceIdentity & identity,
  std::string & reason)
{
  if (!response.contract_valid) {
    reason = response.reason.empty() ? "oracle event time contract invalid" : response.reason;
    return false;
  }
  if (response.state == OracleQueryState::NOT_SUBMITTED) {
    if (response.query_submitted || response.query_finished || response.admitted_cost ||
      response.admission_kind == AdmissionKind::B3_CURRENT ||
      response.admission_kind == AdmissionKind::ONLINE_ESTIMATE ||
      response.admission_kind == AdmissionKind::LIGHTWEIGHT_NONCERTIFIED_ESTIMATE) {
      reason = "NOT_SUBMITTED response contains submission or admission evidence";
      return false;
    }
    return true;
  }
  if (!same_frozen_source_identity(response.source_identity, identity)) {
    reason = "query response source identity mismatch";
    return false;
  }
  if (response.state == OracleQueryState::SUBMITTED) {
    if (!response.query_submitted || response.query_finished || response.admitted_cost ||
      response.admission_kind == AdmissionKind::B3_CURRENT ||
      response.admission_kind == AdmissionKind::ONLINE_ESTIMATE ||
      response.admission_kind == AdmissionKind::LIGHTWEIGHT_NONCERTIFIED_ESTIMATE) {
      reason = "SUBMITTED response has inconsistent completion or admission evidence";
      return false;
    }
    return true;
  }
  if (!response.query_submitted || !response.query_finished ||
    response.submitted_at > response.completed_at) {
    reason = "COMPLETED response has inconsistent lifecycle timestamps";
    return false;
  }
  const bool online_admission = response.admission_kind == AdmissionKind::B3_CURRENT ||
    response.admission_kind == AdmissionKind::ONLINE_ESTIMATE ||
    response.admission_kind == AdmissionKind::LIGHTWEIGHT_NONCERTIFIED_ESTIMATE;
  if (response.admission_kind == AdmissionKind::LIGHTWEIGHT_NONCERTIFIED_ESTIMATE &&
    (!response.currency.lightweight_raw_cost_eligible || response.currency.hard_invalid() ||
      response.cleanup != OracleCleanupStatus::CONFIRMED)) {
    reason = "Lightweight requires stable Raw-only qualification and confirmed cleanup";
    return false;
  }
  if (online_admission != response.admitted_cost.has_value()) {
    reason = "admission kind and admitted cost disagree";
    return false;
  }
  if (response.admission_kind == AdmissionKind::B3_CURRENT &&
    response.original_b3_status != OracleB3Status::SUCCESS) {
    reason = "B3_CURRENT requires SUCCESS";
    return false;
  }
  if (response.failure_kind == OracleFailureKind::TRUSTED_EXPLICIT_UNREACHABLE &&
    !response.trusted_explicit_unreachable()) {
    reason = "trusted unreachable qualification is inconsistent";
    return false;
  }
  if (response.failure_kind != OracleFailureKind::NONE &&
    response.original_b3_status == OracleB3Status::SUCCESS) {
    reason = "success response carries a failure kind";
    return false;
  }
  if (response.admission_kind == AdmissionKind::ONLINE_ESTIMATE) {
    const bool stale_b3 = response.original_b3_status == OracleB3Status::STALE;
    const bool success_then_occupancy_only =
      response.original_b3_status == OracleB3Status::SUCCESS &&
      response.currency.occupancy_changed && !response.currency.hard_invalid();
    const bool success_then_rolling_content_only =
      response.original_b3_status == OracleB3Status::SUCCESS &&
      response.currency.rolling_matrix_eligible && !response.currency.hard_invalid();
    if (!stale_b3 && !success_then_occupancy_only && !success_then_rolling_content_only) {
      reason = "ONLINE_ESTIMATE requires STALE, occupancy-only, or rolling content-only evidence";
      return false;
    }
  }
  if ((response.original_b3_status == OracleB3Status::TIMEOUT ||
    response.original_b3_status == OracleB3Status::FAILURE ||
    response.original_b3_status == OracleB3Status::NOT_RUN) && online_admission) {
    reason = "non-success B3 status cannot carry online cost admission";
    return false;
  }
  return true;
}

void expire_with_trace(
  FrozenDecisionContext & frozen, SteadyTimePoint now, SteadyDuration max_age,
  DecisionResult & result, const std::string & reason)
{
  for (auto & item : frozen.edge_states) {
    auto & state = item.second;
    if (!state.admitted || now < state.completed_at || now - state.completed_at <= max_age) {
      continue;
    }
    const double old_cost = frozen.C_work(item.first.source, item.first.target);
    const auto status = revoke_admitted_cost(frozen, item.first, reason, now);
    if (status == DecisionOperationStatus::ACCEPTED) {
      result.revocation_trace.push_back(RevocationTraceEntry{
        frozen.source_identity.freeze_id, item.first, old_cost,
        frozen.C_work(item.first.source, item.first.target), frozen.matrix_revision, reason});
    }
  }
}

void copy_counters(DecisionResult & result, const DecisionContext & context)
{
  result.submitted_q = context.submitted_q;
  result.phase1_used = context.phase1_used;
  result.dp_solver_count = context.dp_solver_count;
  result.baseline_dp_count = context.baseline_dp_count;
  result.working_dp_compute_count = context.working_dp_compute_count;
  result.sensitivity_compute_count = context.sensitivity_compute_count;
  result.first_target_cache_hit_count = context.first_target_cache_hit_count;
  result.sensitivity_cache_hit_count = context.sensitivity_cache_hit_count;
  result.baseline_dp_compute_duration = context.baseline_dp_compute_duration;
  result.working_dp_compute_duration = context.working_dp_compute_duration;
  result.sensitivity_compute_duration = context.sensitivity_compute_duration;
  result.refreeze_count = context.refreeze_count;
}

bool perform_refreeze(
  DecisionOracle & oracle, DecisionContext & context, const DecisionCycleConfig & config,
  std::optional<FrozenDecisionContext> & frozen, DecisionResult & result,
  DecisionTerminalStage trigger_stage, const std::string & trigger_reason,
  DecisionStopReason & stop_reason)
{
  RefreezeTraceEntry trace;
  trace.decision_id = result.decision_id;
  trace.old_freeze_id = frozen->source_identity.freeze_id;
  trace.trigger_stage = trigger_stage;
  trace.trigger_reason = trigger_reason;
  trace.old_session_id = frozen->source_identity.candidate_session_id;
  trace.old_batch_id = frozen->source_identity.candidate_batch_id;
  trace.submitted_q_before = context.submitted_q;
  trace.dp_count_before = context.dp_solver_count;
  trace.phase1_used_before = context.phase1_used;
  trace.requested_at = oracle.now();

  if (!context.cycle_deadline || context.refreeze_count >= context.max_refreezes) {
    trace.acquire_status = RefreezeAcquireStatus::MAX_REFREEZES_REACHED;
    trace.reason = "decision refreeze budget exhausted";
  } else {
    const auto acquired = oracle.acquire_refreeze(
      frozen->source_identity, *context.cycle_deadline);
    trace.acquire_status = acquired.status;
    trace.reason = acquired.reason;
    trace.completed_at = oracle.now();
    if (acquired.freeze) {
      trace.new_freeze_id = acquired.freeze->source_identity.freeze_id;
      trace.new_session_id = acquired.freeze->source_identity.candidate_session_id;
      trace.new_batch_id = acquired.freeze->source_identity.candidate_batch_id;
    }
    if (acquired.status == RefreezeAcquireStatus::ACQUIRED && acquired.freeze &&
      trace.completed_at < *context.cycle_deadline)
    {
      auto refrozen = refreeze_decision(
        context, acquired.freeze->source_identity, acquired.freeze->candidate_pool,
        config.horizon, trace.completed_at);
      if (refrozen.status == DecisionOperationStatus::ACCEPTED && refrozen.frozen) {
        const auto activated = oracle.activate_refreeze(
          acquired.freeze->source_identity, *context.cycle_deadline);
        trace.completed_at = oracle.now();
        trace.activation_status = activated.status;
        if (activated.activated()) {
          frozen = std::move(refrozen.frozen);
          result.source_identity = frozen->source_identity;
          result.final_freeze_id = frozen->source_identity.freeze_id;
          trace.reason = activated.reason;
          trace.submitted_q_after = context.submitted_q;
          trace.dp_count_after = context.dp_solver_count;
          trace.phase1_used_after = context.phase1_used;
          result.refreeze_trace.push_back(std::move(trace));
          return true;
        }
        trace.reason = activated.reason;
        result.selection_status = DecisionSelectionStatus::NO_VALID_DECISION;
      } else {
        trace.reason = refrozen.reason;
      }
    } else if (acquired.status == RefreezeAcquireStatus::ACQUIRED) {
      trace.acquire_status = RefreezeAcquireStatus::DEADLINE_EXPIRED;
      trace.reason = "cycle deadline expired before refreeze contract acceptance";
    }
  }
  if (trace.completed_at == SteadyTimePoint{}) {trace.completed_at = oracle.now();}
  trace.submitted_q_after = context.submitted_q;
  trace.dp_count_after = context.dp_solver_count;
  trace.phase1_used_after = context.phase1_used;
  const bool activation_failed = trace.activation_status.has_value() &&
    *trace.activation_status != RefreezeActivationStatus::ACTIVATED;
  result.refreeze_trace.push_back(std::move(trace));
  result.terminal_stage = trigger_stage;
  stop_reason = DecisionStopReason::HARD_INVALIDATION;
  result.selection_status = activation_failed ? DecisionSelectionStatus::NO_VALID_DECISION :
    DecisionSelectionStatus::RESTART_REQUIRED;
  return false;
}
}  // namespace

std::optional<DecisionFreezeInput> SyntheticDecisionOracle::acquire_initial_freeze()
{
  if (initial_failure_.kind != InitialFreezeFailureKind::UNKNOWN_FAILURE) {
    return std::nullopt;
  }
  auto result = std::move(initial_);
  initial_.reset();
  return result;
}

RefreezeAcquireResult SyntheticDecisionOracle::acquire_refreeze(
  const FrozenSourceIdentity &, SteadyTimePoint cycle_deadline)
{
  if (now_ >= cycle_deadline) {
    return {RefreezeAcquireStatus::DEADLINE_EXPIRED, std::nullopt,
      "synthetic cycle deadline expired"};
  }
  if (refreezes_.empty()) {
    return {RefreezeAcquireStatus::NO_NEW_FORMAL_BATCH, std::nullopt,
      "synthetic oracle has no scripted refreeze"};
  }
  auto result = std::move(refreezes_.front());
  refreezes_.pop_front();
  pending_refreeze_identity_ = result.source_identity;
  return {RefreezeAcquireStatus::ACQUIRED, std::move(result),
    "synthetic pending refreeze acquired"};
}

RefreezeActivationResult SyntheticDecisionOracle::activate_refreeze(
  const FrozenSourceIdentity & identity, SteadyTimePoint cycle_deadline)
{
  if (now_ >= cycle_deadline) {
    return {RefreezeActivationStatus::DEADLINE_EXPIRED,
      "synthetic cycle deadline expired before activation"};
  }
  if (!pending_refreeze_identity_) {
    return {RefreezeActivationStatus::NO_PENDING_FREEZE,
      "synthetic oracle has no pending refreeze"};
  }
  if (!same_frozen_source_identity(*pending_refreeze_identity_, identity)) {
    return {RefreezeActivationStatus::IDENTITY_MISMATCH,
      "synthetic pending refreeze identity mismatch"};
  }
  pending_refreeze_identity_.reset();
  return {RefreezeActivationStatus::ACTIVATED, "synthetic refreeze activated"};
}

OracleCurrencyObservation SyntheticDecisionOracle::observe_currency(
  const FrozenSourceIdentity &, SteadyTimePoint)
{
  if (currency_events_.empty()) {return {};}
  const auto result = currency_events_.front();
  currency_events_.pop_front();
  return result;
}

std::map<Edge, RiskEligibility> SyntheticDecisionOracle::observe_risks(
  const FrozenSourceIdentity &, SteadyTimePoint)
{
  return risks_;
}

OracleQueryResponse SyntheticDecisionOracle::submit_query(
  const Edge &, const FrozenSourceIdentity &, SteadyTimePoint at)
{
  if (query_events_.empty()) {
    OracleQueryResponse result;
    result.reason = "oracle has no scripted query result";
    return result;
  }
  auto result = std::move(query_events_.front());
  query_events_.pop_front();
  if (result.state == OracleQueryState::NOT_SUBMITTED) {return result;}
  if (result.submitted_at < at) {
    result.contract_valid = false;
    result.reason = "scripted submission time precedes simulated clock";
    return result;
  }
  if (result.state == OracleQueryState::COMPLETED) {
    if (result.completed_at < result.submitted_at) {
      result.contract_valid = false;
      result.reason = "scripted completion time precedes submission";
      return result;
    }
    now_ = std::max(now_, result.completed_at);
  } else if (result.state == OracleQueryState::SUBMITTED) {
    now_ = std::max(now_, result.submitted_at);
  }
  return result;
}

DecisionResult run_decision_cycle_impl(
  DecisionOracle & oracle, const DecisionCycleConfig & config, std::uint64_t decision_id)
{
  DecisionResult result;
  result.decision_id = decision_id;
  result.evidence_level = DecisionEvidenceLevel::SYNTHETIC_TEST;
  result.verification_scope = VerificationScope::SYNTHETIC_TEST;
  const auto prepare_started = oracle.now();
  const auto initial = oracle.acquire_initial_freeze();
  if (!initial) {
    const auto failure = oracle.initial_freeze_failure();
    result.terminal_stage = DecisionTerminalStage::INITIAL_FREEZE_ACQUIRE;
    result.stop_reason = failure.kind == InitialFreezeFailureKind::PREPARATION_TIMEOUT ?
      DecisionStopReason::PREPARATION_TIMEOUT : DecisionStopReason::HARD_INVALIDATION;
    result.reason = failure.reason;
    if (failure.kind == InitialFreezeFailureKind::RECOVERABLE_RAW_COST_CHANGE ||
      failure.kind == InitialFreezeFailureKind::RECOVERABLE_FORMAL_MAP_CHANGE) {
      result.selection_status = DecisionSelectionStatus::RESTART_REQUIRED;
      result.selected_first.reset();
      result.selected_sequence.clear();
      result.submitted_q = 0U;
    }
    return result;
  }
  auto context = make_decision_context(
    initial->source_identity.run_id, decision_id,
    is_full_plancost_policy(config.query_selection_policy) ?
    initial->candidate_pool.candidates().size() * initial->candidate_pool.candidates().size() :
    config.query_budget, config.dp_budget,
    config.phase1_alpha, config.horizon, config.max_refreezes, config.prepare_duration,
    config.cycle_duration, prepare_started);
  auto frozen_result = freeze_decision(
    context, initial->source_identity, initial->candidate_pool, config.horizon, oracle.now());
  if (frozen_result.status != DecisionOperationStatus::ACCEPTED || !frozen_result.frozen) {
    result.terminal_stage = DecisionTerminalStage::FREEZE_DECISION;
    result.stop_reason = oracle.now() >= context.prepare_deadline ?
      DecisionStopReason::PREPARATION_TIMEOUT : DecisionStopReason::HARD_INVALIDATION;
    result.reason = frozen_result.reason;
    return result;
  }
  std::optional<FrozenDecisionContext> frozen = std::move(frozen_result.frozen);
  result.source_identity = frozen->source_identity;
  result.final_freeze_id = frozen->source_identity.freeze_id;
  const bool full_plancost = is_full_plancost_policy(config.query_selection_policy);
  const bool full_plancost_rolling = full_plancost && config.full_plancost_rolling_decision;
  const auto full_edges = full_matrix_edges(initial->candidate_pool.candidates().size());
  CostMatrix physical_paths(initial->candidate_pool.candidates().size());
  result.expected_relation_count = full_edges.size();
  result.matrix_query_status = full_plancost ? "PARTIAL_MATRIX" : "NOT_APPLICABLE";
  result.physical_distance_source = full_plancost ? "PLANNER_PATH_LENGTH_METRES" : "";

  // BASELINE_FALLBACK is deliberately a separate production path.  It never
  // enters query selection or the strict refinement currency gate: only a
  // raw-Costmap-only change is tolerated.  All identity, epoch, geometry,
  // endpoint, parameter and source failures remain hard failures.
  if (config.baseline_fallback) {
    const auto initial_currency = oracle.observe_currency(frozen->source_identity, oracle.now());
    result.baseline_raw_cost_changed = initial_currency.raw_cost_changed;
    const bool baseline_invalid = initial_currency.occupancy_changed ||
      initial_currency.candidate_changed ||
      initial_currency.epoch_changed || initial_currency.geometry_incompatible ||
      initial_currency.endpoints_changed || initial_currency.parameter_changed ||
      initial_currency.planner_config_changed || initial_currency.source_missing;
    if (baseline_invalid) {
      result.baseline_rejection_reason = "BASELINE_CURRENCY_INELIGIBLE";
      result.terminal_stage = DecisionTerminalStage::DECISION_CURRENCY_CHECK;
      result.stop_reason = DecisionStopReason::HARD_INVALIDATION;
      result.selection_status = DecisionSelectionStatus::NO_VALID_DECISION;
      return result;
    }
    DpBudgetExecutor baseline_executor(context);
    const auto started = std::chrono::steady_clock::now();
    const auto baseline = baseline_executor.solve_first_target(*frozen, false, oracle.now());
    result.dp_compute_duration += std::chrono::steady_clock::now() - started;
    result.final_dp_attempted = true;
    result.final_dp_executed = baseline.status == DpExecutionStatus::COMPUTED;
    result.final_dp_execution_status = to_string(baseline.status);
    result.final_dp_input_matrix_revision = frozen->matrix_revision;
    result.final_dp_input_matrix_digest = matrix_digest(*frozen, false);
    result.final_adopted_dp_source = "BASELINE_DP_RESULT";
    result.final_adopted_dp_matrix_kind = "BASELINE";
    result.final_adopted_dp_matrix_revision = 0U;
    result.final_adopted_dp_matrix_digest = matrix_digest(*frozen, false);
    result.final_adopted_dp_candidate_mapping_digest = candidate_mapping_digest(*frozen);
    result.final_adopted_dp_planning_horizon = frozen->horizon;
    const auto final_currency = oracle.observe_currency(frozen->source_identity, oracle.now());
    result.baseline_raw_cost_changed = result.baseline_raw_cost_changed ||
      final_currency.raw_cost_changed;
    const bool final_invalid = final_currency.occupancy_changed ||
      final_currency.candidate_changed || final_currency.epoch_changed ||
      final_currency.geometry_incompatible || final_currency.endpoints_changed ||
      final_currency.parameter_changed || final_currency.planner_config_changed ||
      final_currency.source_missing;
    if (final_invalid || !baseline.competition || !baseline.competition->has_exact_k_sequence ||
      baseline.competition->selected_sequence.empty()) {
      result.baseline_rejection_reason = final_invalid ?
        "BASELINE_FINAL_CURRENCY_INELIGIBLE" : "BASELINE_NO_EXACT_K_SEQUENCE";
      result.terminal_stage = final_invalid ?
        DecisionTerminalStage::FINAL_OUTPUT_CURRENCY_CHECK : DecisionTerminalStage::QUERY_SELECTION;
      result.stop_reason = final_invalid ? DecisionStopReason::HARD_INVALIDATION :
        DecisionStopReason::NO_EXACT_K_SEQUENCE;
      result.selection_status = DecisionSelectionStatus::NO_VALID_DECISION;
      return result;
    }
    result.selected_first = baseline.competition->selected_first;
    result.selected_sequence = baseline.competition->selected_sequence;
    result.selection_status = DecisionSelectionStatus::FALLBACK_SELECTED;
    result.evidence_level = DecisionEvidenceLevel::ONLINE_HEURISTIC;
    result.baseline_output_eligible = true;
    result.reason = "BASELINE_FALLBACK_SELECTED";
    result.stop_reason = DecisionStopReason::COMPLETED;
    copy_counters(result, context);
    result.baseline_dp_count = context.baseline_dp_count;
    return result;
  }

  DpBudgetExecutor executor(context);
  QuerySelectionState selection_state;
  DecisionStopReason stop_reason = DecisionStopReason::COMPLETED;
  bool terminated = false;

  while (!terminated) {
    const auto now = oracle.now();
    if (context.cycle_deadline && now >= *context.cycle_deadline) {
      stop_reason = DecisionStopReason::CYCLE_DEADLINE;
      break;
    }
    const auto currency = oracle.observe_currency(frozen->source_identity, now);
    if ((full_plancost_rolling ? full_plancost_rolling_hard_response(currency) :
      hard_response(currency))) {
      mark_hard_invalid(*frozen, "oracle currency hard invalidation");
      result.reason = input_refresh_eligible(currency) ?
        "INPUT_REFRESH_REQUIRED:FORMAL_MAP_OR_COST_CHANGE" :
        "NONRECOVERABLE_CURRENCY_INVALIDATION";
      if (full_plancost_rolling) {
        result.reason = "FULL_PLANCOST_ROLLING_STRUCTURAL_INPUT_INVALID";
        result.selection_status = DecisionSelectionStatus::NO_VALID_DECISION;
        stop_reason = DecisionStopReason::HARD_INVALIDATION;
        break;
      }
      if (!perform_refreeze(oracle, context, config, frozen, result,
          DecisionTerminalStage::DECISION_CURRENCY_CHECK,
          "oracle currency hard invalidation", stop_reason)) {
        if (!input_refresh_eligible(currency)) {
          result.selection_status = DecisionSelectionStatus::NO_VALID_DECISION;
        }
        break;
      }
      continue;
    }

    expire_with_trace(*frozen, now, config.cost_max_age, result, "cost_expired_before_selection");
    const auto selection_started = std::chrono::steady_clock::now();
    const auto matrix_revision_before = frozen->matrix_revision;
    const auto submitted_q_before = context.submitted_q;
    QuerySelectionResult selection;
    if (full_plancost) {
      selection.mode = QuerySelectionMode::FULL_MATRIX;
      selection.phase = QuerySelectionPhase::PHASE2;
      selection.basis = SelectionBasis::FULL_MATRIX_QUERY;
      selection.source_identity = frozen->source_identity;
      selection.matrix_revision = frozen->matrix_revision;
      for (const auto & candidate_edge : full_edges) {
        const auto state = frozen->edge_states.find(candidate_edge);
        if (state == frozen->edge_states.end() || !state->second.attempted) {
          selection.status = QuerySelectionStatus::SELECTED;
          selection.selected_edge = candidate_edge;
          selection.reason = "FULL_MATRIX_NEXT_UNQUERIED_RELATION";
          break;
        }
      }
      if (!selection.selected_edge) {
        selection.status = QuerySelectionStatus::NO_CANDIDATE;
        selection.reason = "FULL_MATRIX_ALL_RELATIONS_RESOLVED";
      }
    } else {
      const auto risks = oracle.observe_risks(frozen->source_identity, now);
      selection = select_next_query(
        context, *frozen, executor, selection_state, risks, now, config.cost_max_age,
        config.query_selection_policy);
    }
    result.dp_compute_duration += std::chrono::steady_clock::now() - selection_started;
    SelectionTraceEntry selection_trace;
    selection_trace.decision_id = decision_id;
    selection_trace.freeze_id = frozen->source_identity.freeze_id;
    selection_trace.matrix_revision_before = matrix_revision_before;
    selection_trace.current_first_target = selection.current_first_target;
    selection_trace.current_selected_sequence = selection.current_selected_sequence;
    selection_trace.phase = selection.phase;
    selection_trace.mode = selection.mode;
    selection_trace.basis = selection.basis;
    selection_trace.status = selection.status;
    selection_trace.selected_edge = selection.selected_edge;
    selection_trace.risk_score = selection.risk_score;
    if (selection.sensitivity) {
      selection_trace.sensitivity_state = selection.sensitivity->state;
      selection_trace.sensitivity_score = selection.sensitivity->score;
      selection_trace.critical_delta = selection.sensitivity->critical_delta;
    }
    selection_trace.sensitivity_partial = selection.sensitivity_partial;
    selection_trace.submitted_q_before = submitted_q_before;
    selection_trace.dp_solver_count_after_selection = context.dp_solver_count;
    selection_trace.phase2_candidates = selection.candidate_trace;
    result.selection_trace.push_back(std::move(selection_trace));
    result.decision_mode = selection.mode;
    result.selection_basis = selection.basis;
    if (selection.status != QuerySelectionStatus::SELECTED || !selection.selected_edge) {
      if (full_plancost && selection.status == QuerySelectionStatus::NO_CANDIDATE) {
        stop_reason = DecisionStopReason::COMPLETED;
        terminated = true;
        break;
      }
      result.terminal_stage = DecisionTerminalStage::QUERY_SELECTION;
      switch (selection.status) {
        case QuerySelectionStatus::QUERY_BUDGET_EXHAUSTED: stop_reason = DecisionStopReason::QUERY_BUDGET_EXHAUSTED; break;
        case QuerySelectionStatus::DP_BUDGET_EXHAUSTED: stop_reason = DecisionStopReason::DP_BUDGET_EXHAUSTED; break;
        case QuerySelectionStatus::DEADLINE_EXPIRED: stop_reason = DecisionStopReason::CYCLE_DEADLINE; break;
        case QuerySelectionStatus::NO_EXACT_K: stop_reason = DecisionStopReason::NO_EXACT_K_SEQUENCE; break;
        case QuerySelectionStatus::HARD_INVALID:
        case QuerySelectionStatus::INVALID_ARGUMENT: stop_reason = DecisionStopReason::HARD_INVALIDATION; break;
        case QuerySelectionStatus::NO_CANDIDATE: stop_reason = DecisionStopReason::NO_QUERY_CANDIDATE; break;
        case QuerySelectionStatus::SELECTED: break;
      }
      result.reason = selection.reason;
      break;
    }

    const Edge edge = *selection.selected_edge;
    const double cost_before = frozen->C_work(edge.source, edge.target);
    auto response = oracle.submit_query(edge, frozen->source_identity, now);
    QueryTraceEntry trace;
    trace.freeze_id = frozen->source_identity.freeze_id;
    trace.decision_id = decision_id;
    trace.edge = edge;
    trace.phase = selection.phase;
    trace.selection_basis = selection.basis;
    trace.cost_before = cost_before;
    trace.submitted = response.query_submitted;
    trace.original_b3_status = response.original_b3_status;
    trace.failure_kind = response.failure_kind;
    trace.admission_kind = response.admission_kind;
    trace.physical_path_length_m = response.physical_path_length_m;
    if (response.query_submitted) {trace.submitted_at = response.submitted_at;}
    if (response.query_finished) {
      trace.completed_at = response.completed_at;
      trace.used_at = oracle.now();
    }
    if (!response.query_submitted) {
      result.baseline_raw_cost_changed = result.baseline_raw_cost_changed ||
        response.currency.raw_cost_changed;
      if ((full_plancost_rolling ? full_plancost_rolling_hard_response(response.currency) :
        hard_response(response.currency)) && input_refresh_eligible(response.currency)) {
        result.reason = "RECOVERABLE_RAW_COST_CHANGE";
      }
      std::string response_reason;
      if (!valid_query_response(response, frozen->source_identity, response_reason)) {
        trace.stop_or_failure_reason = response_reason;
      } else {
        trace.stop_or_failure_reason = response.reason.empty() ? "query not submitted" : response.reason;
      }
      result.query_trace.push_back(std::move(trace));
      stop_reason = DecisionStopReason::ACTION_FAILURE;
      break;
    }
    const auto submit_status = record_query_submitted(
      context, *frozen, edge, selection.phase == QuerySelectionPhase::PHASE1, response.submitted_at);
    if (submit_status != DecisionOperationStatus::ACCEPTED) {
      trace.stop_or_failure_reason = "oracle submission contradicted decision budget";
      result.query_trace.push_back(std::move(trace));
      stop_reason = DecisionStopReason::ACTION_FAILURE;
      break;
    }
    std::string response_reason;
    if (!valid_query_response(response, frozen->source_identity, response_reason)) {
      trace.stop_or_failure_reason = response_reason;
      result.query_trace.push_back(std::move(trace));
      stop_reason = DecisionStopReason::ACTION_FAILURE;
      break;
    }
    if (response.cleanup == OracleCleanupStatus::UNCONFIRMED) {
      trace.stop_or_failure_reason = "cleanup unconfirmed";
      result.query_trace.push_back(std::move(trace));
      stop_reason = DecisionStopReason::CLEANUP_UNCONFIRMED;
      break;
    }
    if (!response.query_finished) {
      trace.stop_or_failure_reason = "query submitted but not completed";
      result.query_trace.push_back(std::move(trace));
      stop_reason = DecisionStopReason::ACTION_FAILURE;
      break;
    }
    if (full_plancost_rolling ? full_plancost_rolling_hard_response(response.currency) :
      hard_response(response.currency)) {
      result.baseline_raw_cost_changed = result.baseline_raw_cost_changed ||
        response.currency.raw_cost_changed;
      trace.stop_or_failure_reason = "currency hard invalidation after query";
      result.query_trace.push_back(std::move(trace));
      mark_hard_invalid(*frozen, "oracle currency hard invalidation after query");
      result.reason = input_refresh_eligible(response.currency) ?
        "INPUT_REFRESH_REQUIRED:FORMAL_MAP_OR_COST_CHANGE" :
        "NONRECOVERABLE_CURRENCY_INVALIDATION";
      if (full_plancost_rolling) {
        result.reason = "FULL_PLANCOST_ROLLING_STRUCTURAL_RESULT_INVALID";
        result.selection_status = DecisionSelectionStatus::NO_VALID_DECISION;
        stop_reason = DecisionStopReason::HARD_INVALIDATION;
        break;
      }
      if (!perform_refreeze(oracle, context, config, frozen, result,
          DecisionTerminalStage::POST_QUERY_CURRENCY_CHECK,
          "oracle currency hard invalidation after query", stop_reason)) {
        if (!input_refresh_eligible(response.currency)) {
          result.selection_status = DecisionSelectionStatus::NO_VALID_DECISION;
        }
        break;
      }
      continue;
    }

    if (response.trusted_explicit_unreachable() &&
      (config.query_selection_policy == QuerySelectionPolicy::PAPER_LAYERED_OURS_V2 || full_plancost)) {
      const auto unreachable = apply_trusted_explicit_unreachable(
        *frozen, edge, response.source_identity);
      if (unreachable == DecisionOperationStatus::ACCEPTED) {
        trace.stop_or_failure_reason = "TRUSTED_EXPLICIT_UNREACHABLE";
        trace.matrix_revision = frozen->matrix_revision;
        result.cost_update_trace.push_back(
          CostUpdateTraceEntry{frozen->source_identity.freeze_id, edge, cost_before,
            kInfinity, frozen->matrix_revision, "TRUSTED_EXPLICIT_UNREACHABLE"});
        if (full_plancost) {++result.resolved_relation_count;}
      } else {
        trace.stop_or_failure_reason = "trusted unreachable admission rejected";
      }
      result.query_trace.push_back(std::move(trace));
      continue;
    }

    if ((response.admission_kind == AdmissionKind::B3_CURRENT ||
      response.admission_kind == AdmissionKind::ONLINE_ESTIMATE ||
      response.admission_kind == AdmissionKind::LIGHTWEIGHT_NONCERTIFIED_ESTIMATE) && response.admitted_cost) {
      const auto admission = apply_admitted_cost(
        *frozen, edge, response.admission_kind, *response.admitted_cost,
        response.completed_at, oracle.now(), response.source_identity, config.cost_max_age);
      if (admission == DecisionOperationStatus::ACCEPTED) {
        if (full_plancost && (!response.physical_path_length_m ||
          !std::isfinite(*response.physical_path_length_m) || *response.physical_path_length_m < 0.0)) {
          trace.stop_or_failure_reason = "PHYSICAL_PATH_LENGTH_MISSING_OR_INVALID";
          result.query_trace.push_back(std::move(trace));
          stop_reason = DecisionStopReason::ACTION_FAILURE;
          break;
        }
        trace.cost_after = response.admitted_cost;
        trace.admission_accepted = true;
        result.cost_update_trace.push_back(
          CostUpdateTraceEntry{frozen->source_identity.freeze_id, edge, cost_before,
            *response.admitted_cost, frozen->matrix_revision, to_string(response.admission_kind)});
        if (full_plancost) {
          physical_paths(edge.source, edge.target) = *response.physical_path_length_m;
          ++result.resolved_relation_count;
          if (response.admission_kind == AdmissionKind::ONLINE_ESTIMATE &&
            response.currency.rolling_matrix_eligible) {
            result.matrix_semantics = "ROLLING_PLANNER_MATRIX";
          }
        }
      } else {
        trace.stop_or_failure_reason = "cost admission rejected";
      }
    }
    trace.matrix_revision = frozen->matrix_revision;
    result.query_trace.push_back(std::move(trace));
  }

  const auto final_now = oracle.now();
  if (full_plancost && result.resolved_relation_count == result.expected_relation_count &&
    stop_reason == DecisionStopReason::COMPLETED) {
    result.matrix_query_status = "FULL_MATRIX_RESOLVED";
  } else if (full_plancost) {
    result.matrix_query_status = "PARTIAL_MATRIX";
  }
  if (stop_reason == DecisionStopReason::CLEANUP_UNCONFIRMED) {
    result.selection_status = DecisionSelectionStatus::QUERY_CLEANUP_UNCONFIRMED;
    result.selected_first.reset();
    result.selected_sequence.clear();
  } else if (stop_reason == DecisionStopReason::ACTION_FAILURE) {
    // A contradictory Oracle lifecycle/admission event leaves the physical-query
    // ledger uncertain; do not turn a baseline answer into a dispatchable result.
    result.selection_status = DecisionSelectionStatus::NO_VALID_DECISION;
    result.selected_first.reset();
    result.selected_sequence.clear();
  } else if (result.selection_status == DecisionSelectionStatus::RESTART_REQUIRED) {
    // Preserve the typed recovery result.  A final-output safety check must
    // not overwrite the earlier input-refresh provenance with NO_VALID_DECISION.
    result.stop_reason = stop_reason;
    result.selected_first.reset();
    result.selected_sequence.clear();
    if (frozen) {
      result.final_freeze_id = frozen->source_identity.freeze_id;
      result.source_identity = frozen->source_identity;
      result.final_matrix_revision = frozen->matrix_revision;
    }
    copy_counters(result, context);
    return result;
  } else if (!frozen || frozen->hard_invalidated) {
    // A prior stage already found the invalidation; retain its provenance.
    stop_reason = DecisionStopReason::HARD_INVALIDATION;
    result.selection_status = DecisionSelectionStatus::NO_VALID_DECISION;
    result.selected_first.reset();
    result.selected_sequence.clear();
  } else {
    const auto final_currency = oracle.observe_currency(frozen->source_identity, final_now);
    result.lightweight_noncertified_output = final_currency.lightweight_raw_cost_eligible;
    if (full_plancost_rolling ? full_plancost_rolling_hard_response(final_currency) :
      hard_response(final_currency)) {
      // This is the first final-output currency observation that found invalidity.
    result.terminal_stage = DecisionTerminalStage::FINAL_OUTPUT_CURRENCY_CHECK;
    if (frozen) {
      mark_hard_invalid(*frozen, "oracle currency hard invalidation before final output");
    }
    stop_reason = DecisionStopReason::HARD_INVALIDATION;
    if (input_refresh_eligible(final_currency)) {
      result.reason = "INPUT_REFRESH_REQUIRED:FORMAL_MAP_OR_COST_CHANGE";
      result.selection_status = DecisionSelectionStatus::RESTART_REQUIRED;
    } else {
      result.reason = "NONRECOVERABLE_CURRENCY_INVALIDATION";
      result.selection_status = DecisionSelectionStatus::NO_VALID_DECISION;
    }
      result.selected_first.reset();
      result.selected_sequence.clear();
      result.stop_reason = stop_reason;
      result.final_freeze_id = frozen->source_identity.freeze_id;
      result.source_identity = frozen->source_identity;
      result.final_matrix_revision = frozen->matrix_revision;
      copy_counters(result, context);
      return result;
    }
    expire_with_trace(*frozen, final_now, config.cost_max_age, result, "final_cost_expired");
    const bool partial_matrix = full_plancost && result.matrix_query_status != "FULL_MATRIX_RESOLVED";
    if (partial_matrix) {
      result.partial_matrix_unknown_edge_count = restrict_partial_matrix_to_admitted_edges(*frozen);
      result.matrix_semantics = "ROLLING_PLANNER_MATRIX";
    }
    const bool equal = matrices_equal(*frozen);
    const auto final_dp_started = std::chrono::steady_clock::now();
    auto final_dp = executor.solve_first_target(*frozen, !equal, final_now);
    result.final_dp_attempted = true;
    result.final_dp_executed = final_dp.status == DpExecutionStatus::COMPUTED;
    result.final_dp_execution_status = to_string(final_dp.status);
    result.final_dp_input_matrix_revision = frozen->matrix_revision;
    result.final_dp_input_matrix_digest = matrix_digest(*frozen, !equal);
    result.final_dp_result_reused = final_dp.status == DpExecutionStatus::CACHE_HIT;
    result.dp_compute_duration += std::chrono::steady_clock::now() - final_dp_started;
    std::optional<FirstTargetCompetition> competition;
    bool using_working_matrix = false;
    if (final_dp.competition &&
      (final_dp.status == DpExecutionStatus::COMPUTED || final_dp.status == DpExecutionStatus::CACHE_HIT)) {
      competition = final_dp.competition;
      using_working_matrix = !equal;
    } else {
      competition = executor.baseline_result(*frozen);
    }
    if (competition && competition->has_exact_k_sequence && !competition->selected_sequence.empty()) {
      result.selected_first = competition->selected_first;
      result.selected_sequence = competition->selected_sequence;
      bool any_online = false;
      bool all_b3_current = true;
      for (const auto & item : frozen->edge_states) {
        if (!item.second.admitted) {continue;}
        any_online = true;
        all_b3_current = all_b3_current &&
          item.second.admission_kind == AdmissionKind::B3_CURRENT;
      }
      if (using_working_matrix && any_online) {
        result.selection_status = DecisionSelectionStatus::ONLINE_SELECTED;
        result.evidence_level = all_b3_current && !result.lightweight_noncertified_output ?
          DecisionEvidenceLevel::B3_OBSERVABLE_CURRENT : DecisionEvidenceLevel::ONLINE_HEURISTIC;
      } else {
        result.selection_status = DecisionSelectionStatus::FALLBACK_SELECTED;
        result.evidence_level = DecisionEvidenceLevel::ONLINE_HEURISTIC;
      }
      if (partial_matrix && !sequence_uses_only_admitted_edges(*frozen, competition->selected_sequence)) {
        result.matrix_query_status = "PARTIAL_MATRIX_UNUSABLE";
        result.partial_matrix_usable = false;
        result.selection_status = DecisionSelectionStatus::NO_VALID_DECISION;
        result.selected_first.reset();
        result.selected_sequence.clear();
        result.stop_reason = DecisionStopReason::NO_EXACT_K_SEQUENCE;
        result.reason = "PARTIAL_MATRIX_UNUSABLE:SELECTED_SEQUENCE_HAS_UNVERIFIED_RELATION";
      } else if (partial_matrix) {
        result.matrix_query_status = "PARTIAL_MATRIX_USABLE";
        result.partial_matrix_usable = true;
        result.selection_status = DecisionSelectionStatus::ONLINE_SELECTED;
        result.evidence_level = DecisionEvidenceLevel::ONLINE_HEURISTIC;
        result.reason = "PARTIAL_MATRIX_USABLE:UNKNOWN_RELATIONS_EXCLUDED_FROM_DP";
      }
      const bool adopted_working = using_working_matrix && any_online;
      result.final_adopted_dp_source = adopted_working ? "FINAL_DP_RESULT" : "BASELINE_DP_RESULT";
      result.final_adopted_dp_matrix_kind = adopted_working ? "WORKING" : "BASELINE";
      result.final_adopted_dp_matrix_revision = adopted_working ?
        std::optional<std::uint64_t>(frozen->matrix_revision) : std::optional<std::uint64_t>(0U);
      result.final_adopted_dp_matrix_digest = matrix_digest(*frozen, adopted_working);
      result.final_adopted_dp_candidate_mapping_digest = candidate_mapping_digest(*frozen);
      result.final_adopted_dp_planning_horizon = frozen->horizon;
      if (full_plancost && result.matrix_query_status == "FULL_MATRIX_RESOLVED") {
        const auto pool = initial->candidate_pool.candidates();
        std::vector<Point2d> points;
        points.reserve(pool.size() + 1U);
        points.push_back(initial->candidate_pool.robot_pose().position);
        for (const auto & entry : pool) {points.push_back(entry.candidate.representative_position);}
        std::vector<double> fixed(pool.size() + 1U, kInfinity);
        for (std::size_t first = 1U; first <= pool.size(); ++first) {
          fixed[first] = compute_fixed_first_cost_forward(
            frozen->C_work, frozen->horizon, first);
        }
        result.motion_heading = oracle.observe_motion_heading(frozen->source_identity, final_now);
        const auto evaluation = evaluate_distance_orientation(
          frozen->C_work, physical_paths, points, fixed,
          result.motion_heading.heading_rad, result.motion_heading.valid,
          DistanceOrientationConfig{config.relative_cost_slack, config.orientation_weight},
          DistanceReferenceMode::FRONTIER_PROXY, fusion_mode_for(config.query_selection_policy),
          {}, "PLANNER_PATH_LENGTH_METRES");
        result.first_goal_scores = evaluation.candidates;
        if (evaluation.feasible) {
          result.selected_first = evaluation.selected_first;
          result.selected_sequence = compute_fixed_first_sequence(
            frozen->C_work, frozen->horizon, evaluation.selected_first);
          for (const auto & score : evaluation.candidates) {
            if (score.first == evaluation.selected_first) {
              result.selected_distance_advantage_m = score.distance_advantage_m;
              result.selected_direction_cos = score.direction_cos;
              result.selected_combined_score = score.combined_score;
              break;
            }
          }
          result.selection_basis = SelectionBasis::FULL_MATRIX_QUERY;
          result.decision_mode = QuerySelectionMode::FULL_MATRIX;
        }
      }
    } else {
      result.selection_status = DecisionSelectionStatus::NO_VALID_DECISION;
      result.selected_first.reset();
      result.selected_sequence.clear();
      if (partial_matrix) {
        result.matrix_query_status = "PARTIAL_MATRIX_UNUSABLE";
        result.partial_matrix_usable = false;
        result.reason = "PARTIAL_MATRIX_UNUSABLE:NO_EXACT_K_SEQUENCE";
      }
      if (stop_reason == DecisionStopReason::COMPLETED) {
        stop_reason = DecisionStopReason::NO_EXACT_K_SEQUENCE;
      }
    }
  }
  result.stop_reason = stop_reason;
  if (frozen) {
    result.final_freeze_id = frozen->source_identity.freeze_id;
    result.source_identity = frozen->source_identity;
    result.final_matrix_revision = frozen->matrix_revision;
  }
  copy_counters(result, context);
  return result;
}

DecisionResult run_decision_cycle(
  DecisionOracle & oracle, const DecisionCycleConfig & config, std::uint64_t decision_id)
{
  return run_decision_cycle_impl(oracle, config, decision_id);
}

RollingDecisionValidity to_rolling_decision_validity(
  const OracleCurrencyObservation & observation,
  const RollingGeometry & fallback_geometry,
  std::uint64_t fallback_content_version) noexcept
{
  RollingDecisionValidity validity;
  validity.source_present = !observation.source_missing;
  validity.source_identity_matches = !observation.candidate_changed &&
    !observation.endpoints_changed && !observation.parameter_changed &&
    !observation.planner_config_changed;
  validity.frame_matches = !observation.frame_incompatible;
  validity.epoch_matches = !observation.epoch_changed;
  validity.frozen_geometry = fallback_geometry;
  validity.current_geometry = fallback_geometry;
  validity.frozen_occupancy_geometry = observation.frozen_occupancy_geometry;
  validity.current_occupancy_geometry = observation.current_occupancy_geometry;
  validity.frozen_cost_geometry = observation.frozen_cost_geometry;
  validity.current_cost_geometry = observation.current_cost_geometry;
  if (!observation.frozen_occupancy_geometry && !observation.frozen_cost_geometry &&
    observation.geometry_incompatible) {
    validity.geometry_matches = false;
  }
  validity.frozen_occupancy_content_version = observation.frozen_occupancy_content_version;
  validity.current_occupancy_content_version = observation.current_occupancy_content_version;
  validity.frozen_cost_content_version = observation.frozen_cost_content_version;
  validity.current_cost_content_version = observation.current_cost_content_version;
  validity.occupancy_content_changed = observation.occupancy_changed;
  validity.cost_content_changed = observation.raw_cost_changed;
  validity.frozen_content_version = fallback_content_version;
  validity.current_content_version = fallback_content_version;
  return validity;
}

DecisionResult run_full_plancost_rolling_decision(
  DecisionOracle & oracle, const DecisionCycleConfig & config, std::uint64_t decision_id)
{
  DecisionResult result;
  if (!is_full_plancost_policy(config.query_selection_policy)) {
    result.decision_id = decision_id;
    result.stop_reason = DecisionStopReason::HARD_INVALIDATION;
    result.terminal_stage = DecisionTerminalStage::FREEZE_DECISION;
    result.full_plancost_status = FullPlancostDecisionStatus::SAFETY_BLOCKED;
    result.reason = "FULL_PLANCOST_ROLLING_REQUIRES_FULL_PLANCOST_POLICY";
    return result;
  }
  // V6.1 production path: single immutable candidate snapshot per decision,
  // zero legacy Currency/Refreeze/Paper coupling. Geometry rebuilds are owned
  // by Explorer through MAP_REBUILD_REQUIRED after confirmed Action cleanup.
  const auto acquired = oracle.acquire_initial_freeze();
  result.decision_id = decision_id;
  result.terminal_stage = DecisionTerminalStage::INITIAL_FREEZE_ACQUIRE;
  result.horizon_policy = "MAX_FEASIBLE_EXACT_K_V1";
  result.configured_horizon = config.horizon;
  result.horizon_shortening_reason = "NOT_EVALUATED";
  if (!acquired) {
    const auto failure = oracle.initial_freeze_failure();
    result.stop_reason = failure.kind == InitialFreezeFailureKind::PREPARATION_TIMEOUT ?
      DecisionStopReason::PREPARATION_TIMEOUT : DecisionStopReason::HARD_INVALIDATION;
    if (failure.kind == InitialFreezeFailureKind::RECOVERABLE_FORMAL_MAP_CHANGE) {
      result.selection_status = DecisionSelectionStatus::RESTART_REQUIRED;
      result.full_plancost_status = FullPlancostDecisionStatus::MAP_REBUILD_REQUIRED;
    } else if (failure.kind == InitialFreezeFailureKind::PREPARATION_TIMEOUT) {
      result.selection_status = DecisionSelectionStatus::NO_VALID_DECISION;
      result.full_plancost_status = FullPlancostDecisionStatus::PLANNER_TEMPORARY_FAILURE;
    } else {
      result.selection_status = DecisionSelectionStatus::NO_VALID_DECISION;
      result.full_plancost_status = FullPlancostDecisionStatus::SAFETY_BLOCKED;
    }
    result.reason = "FULL_PLANCOST_INITIAL_INPUT_UNAVAILABLE:" + failure.reason;
    return result;
  }
  const auto identity = acquired->source_identity;
  const auto make_input = [decision_id](
    const DecisionFreezeInput & freeze, const MotionHeadingObservation & heading) {
      FullPlancostInput input;
      input.session_id = freeze.source_identity.candidate_session_id;
      input.batch_id = freeze.source_identity.candidate_batch_id;
      input.decision_id = decision_id;
      input.snapshot_id = freeze.source_identity.joint_snapshot_id;
      input.source_revision = freeze.source_identity.source_revision;
      input.frame_id = freeze.candidate_pool.map_frame_id();
      input.epoch = freeze.source_identity.map_epoch;
      const auto & geometry = freeze.candidate_pool.map_geometry();
      input.geometry = {geometry.width, geometry.height, geometry.resolution,
        geometry.origin.x, geometry.origin.y, geometry.yaw, input.frame_id};
      input.robot_position = freeze.candidate_pool.robot_pose().position;
      input.robot_heading_rad = heading.heading_rad;
      input.robot_heading_valid = heading.valid;
      for (const auto & candidate : freeze.candidate_pool.candidates()) {
        input.candidates.push_back({candidate.candidate.source.source_index,
          candidate.candidate.representative_position});
      }
      return input;
    };
  const auto heading = oracle.observe_motion_heading(identity, oracle.now());
  const auto decision_started = oracle.now();
  std::optional<SteadyTimePoint> cycle_deadline = config.decision_deadline;
  if (const auto oracle_deadline = oracle.decision_deadline()) {
    cycle_deadline = cycle_deadline ?
      std::min(*cycle_deadline, *oracle_deadline) : *oracle_deadline;
  }
  if (!cycle_deadline && config.cycle_duration > SteadyDuration::zero()) {
    cycle_deadline = decision_started + config.cycle_duration;
  }
  const auto input = make_input(*acquired, heading);
  FullPlancostConfig full_config;
  full_config.planning_horizon = config.horizon;
  full_config.relative_cost_slack = config.relative_cost_slack;
  full_config.orientation_weight = config.orientation_weight;
  full_config.path_tangent = config.path_tangent;
  full_config.reverse_guard = config.reverse_guard;
  full_config.da_direction_gate = config.da_direction_gate;
  full_config.episode_query_limit = oracle.episode_query_limit();
  full_config.episode_queries_used_before = oracle.episode_submitted_queries();
  switch (config.query_selection_policy) {
    case QuerySelectionPolicy::FULL_PLANCOST_DP_V1:
      full_config.mode = FullPlancostMode::DP; break;
    case QuerySelectionPolicy::FULL_PLANCOST_DA_V1:
      full_config.mode = FullPlancostMode::DISTANCE_ADVANTAGE; break;
    case QuerySelectionPolicy::FULL_PLANCOST_DIRECTION_V1:
      full_config.mode = FullPlancostMode::DIRECTION; break;
    case QuerySelectionPolicy::FULL_PLANCOST_DA_DIRECTION_V1:
      full_config.mode = FullPlancostMode::DISTANCE_AND_DIRECTION; break;
    default: break;
  }
  // FULL_PLANCOST is intentionally complete: the per-cycle query budget used
  // by Legacy/Paper selection cannot truncate the required M^2 matrix.  The
  // episode-level executor budget still provides the global safety bound.
  full_config.max_queries = 0U;
  auto query = [&oracle, &identity](std::size_t source, std::size_t target,
      const FullPlancostInput & /*current*/) {
      const auto response = oracle.submit_query({source, target}, identity, oracle.now());
      FullPlancostRelationResult relation;
      relation.query_id = response.query_id;
      if (response.query_submitted) {
        relation.submitted_at = response.submitted_at;
        if (response.query_finished) {
          relation.completed_at = response.completed_at;
          relation.used_at = oracle.now();
        }
      }
      relation.action_submitted = response.query_submitted;
      relation.submission_uncertain = response.submission_uncertain;
      relation.action_terminal_confirmed = response.query_finished;
      relation.cleanup_confirmed = response.cleanup == OracleCleanupStatus::CONFIRMED;
      relation.resource_exhausted = response.resource_exhausted || response.budget_exhausted;
      relation.reason = response.reason;
      if (response.verified_edge) {
        relation.source_node = response.verified_edge->source;
        relation.target_node = response.verified_edge->target;
        relation.session_id = response.verified_session_id;
        relation.batch_id = response.verified_batch_id;
        relation.frame_id = response.verified_frame_id;
        relation.epoch = response.verified_epoch;
        relation.verified_start = response.verified_start;
        relation.verified_goal = response.verified_goal;
        relation.identity_verified = response.identity_verified &&
          (!response.query_submitted || response.contract_valid);
      } else {
        relation.source_node = source;
        relation.target_node = target;
        // Missing verified_edge proof must fail identity validation whenever a
        // query was actually submitted to the action transport.
        relation.identity_verified = !response.query_submitted && !response.submission_uncertain;
      }
      if (response.original_b3_status == OracleB3Status::STALE && !relation.resource_exhausted &&
        !response.query_submitted && relation.cleanup_confirmed) {
        relation.structural_invalid = true;
      } else if (response.original_b3_status == OracleB3Status::STALE && !relation.resource_exhausted &&
        relation.action_terminal_confirmed && relation.cleanup_confirmed) {
        relation.structural_invalid = true;
      }
      const bool admission_usable =
        response.admission_kind == AdmissionKind::B3_CURRENT ||
        response.admission_kind == AdmissionKind::ONLINE_ESTIMATE ||
        response.admission_kind == AdmissionKind::LIGHTWEIGHT_NONCERTIFIED_ESTIMATE;
      if (response.trusted_explicit_unreachable() && relation.action_terminal_confirmed &&
        relation.cleanup_confirmed && response.contract_valid) {
        relation.status = FullPlancostRelationStatus::TRUSTED_UNREACHABLE;
      } else if (response.query_submitted && response.query_finished && relation.cleanup_confirmed &&
        response.contract_valid && admission_usable &&
        response.original_b3_status == OracleB3Status::SUCCESS &&
        response.physical_path_length_m && std::isfinite(*response.physical_path_length_m) &&
        *response.physical_path_length_m >= 0.0) {
        relation.status = FullPlancostRelationStatus::PLANNED;
        relation.path_length_m = *response.physical_path_length_m;
        relation.path = response.first_metre;
      }
      return relation;
    };
  auto validity = [&oracle, &identity, &input]() {
      return to_rolling_decision_validity(
        oracle.observe_currency(identity, oracle.now()), input.geometry, identity.cost_content_version);
    };
  auto cleanup = [&oracle]() {
      return oracle.confirm_cleanup(oracle.now() + std::chrono::seconds(5));
    };
  auto expired_or_cancelled = [&oracle, cycle_deadline]() {
      return oracle.stop_requested() || (cycle_deadline && oracle.now() >= *cycle_deadline);
    };
  const auto finished = run_full_plancost(
    input, full_config, query, validity, {}, cleanup, expired_or_cancelled);
  result.final_freeze_id = identity.freeze_id;
  result.source_identity = identity;
  result.selection_basis = SelectionBasis::FULL_MATRIX_QUERY;
  result.decision_mode = QuerySelectionMode::FULL_MATRIX;
  result.evidence_level = DecisionEvidenceLevel::ONLINE_HEURISTIC;
  result.verification_scope = VerificationScope::STATIC_REVIEW;
  result.motion_heading = heading;
  result.attempted_query_count = finished.attempted_query_count;
  result.submitted_q = finished.actually_submitted_query_count;
  result.not_submitted_query_count = finished.not_submitted_query_count;
  result.submission_uncertain_query_count = finished.submission_uncertain_query_count;
  result.discarded_query_count = finished.discarded_query_count;
  result.episode_cumulative_query_count = std::max(
    finished.episode_cumulative_query_count, oracle.episode_submitted_queries());
  result.horizon_policy = finished.horizon_policy;
  result.candidate_count = finished.candidate_count;
  result.configured_horizon = finished.configured_horizon;
  result.batch_horizon_cap = finished.batch_horizon_cap;
  result.effective_horizon = finished.effective_horizon;
  result.solved_horizon = finished.solved_horizon;
  result.horizon_clamped_by_candidate_count = finished.horizon_clamped_by_candidate_count;
  result.horizon_shortened_by_infeasibility = finished.horizon_shortened_by_infeasibility;
  result.horizon_shortening_reason = finished.horizon_shortening_reason;
  result.horizon_attempts = finished.horizon_attempts;
  result.solved_layer_first_targets = finished.solved_layer_first_targets;
  result.dp_solver_count = finished.dp_solve_calls;
  result.working_dp_compute_count = finished.dp_solve_calls;
  result.dp_compute_time_ms = finished.dp_compute_time_ms;
  const auto dp_duration = std::chrono::duration_cast<SteadyDuration>(
    std::chrono::duration<double, std::milli>(finished.dp_compute_time_ms));
  result.dp_compute_duration = dp_duration;
  result.working_dp_compute_duration = dp_duration;
  result.expected_relation_count = finished.expected_relation_count;
  result.resolved_relation_count = finished.planned_queries + finished.trusted_unreachable_queries;
  result.partial_matrix_unknown_edge_count = finished.unknown_queries;
  result.partial_matrix_usable = false;
  result.matrix_query_status = finished.matrix_status;
  result.matrix_semantics = "ROLLING_PLANNER_MATRIX";
  result.physical_distance_source = "PLANNER_PATH_LENGTH_METRES";
  result.refreeze_count = finished.geometry_rebuild_count;
  const bool dp_attempted = !finished.horizon_attempts.empty();
  result.final_dp_attempted = dp_attempted;
  result.final_dp_executed = finished.competition.has_value();
  result.final_dp_execution_status = finished.competition ?
    "COMPLETED" : (dp_attempted ? "INFEASIBLE" : "NOT_EXECUTED");
  result.final_adopted_dp_planning_horizon = finished.effective_horizon;
  result.full_plancost_status = finished.status;
  if (finished.first_goal_evaluation) {
    result.first_goal_scores = finished.first_goal_evaluation->candidates;
    if (finished.status == FullPlancostDecisionStatus::DECISION_SELECTED) {
      for (const auto & score : finished.first_goal_evaluation->candidates) {
        if (score.first == finished.selected_first) {
          result.selected_distance_advantage_m = score.distance_advantage_m;
          result.selected_direction_cos = score.direction_cos;
          result.selected_combined_score = score.combined_score;
          break;
        }
      }
    }
  } else if (finished.status == FullPlancostDecisionStatus::DECISION_SELECTED) {
    for (const auto & summary : finished.solved_layer_first_targets) {
      if (summary.first == finished.selected_first && std::isfinite(summary.combined_score)) {
        result.selected_combined_score = summary.combined_score;
        break;
      }
    }
  }
  result.query_trace.reserve(finished.relation_results.size());
  for (const auto & relation : finished.relation_results) {
    QueryTraceEntry trace;
    trace.decision_id = decision_id;
    trace.freeze_id = identity.freeze_id;
    trace.edge = {relation.source_node, relation.target_node};
    trace.phase = QuerySelectionPhase::PHASE1;
    trace.selection_basis = SelectionBasis::FULL_MATRIX_QUERY;
    trace.submitted = relation.action_submitted;
    trace.submitted_at = relation.submitted_at;
    trace.completed_at = relation.completed_at;
    trace.used_at = relation.used_at;
    trace.admission_accepted = relation.action_submitted &&
      relation.status != FullPlancostRelationStatus::UNKNOWN;
    trace.admission_kind = !relation.action_submitted ? AdmissionKind::NO_RESULT :
      (relation.status == FullPlancostRelationStatus::PLANNED ?
      AdmissionKind::ONLINE_ESTIMATE : AdmissionKind::NO_RESULT);
    trace.original_b3_status = !relation.action_submitted ? OracleB3Status::NOT_RUN :
      (relation.status == FullPlancostRelationStatus::PLANNED ?
      OracleB3Status::SUCCESS : OracleB3Status::FAILURE);
    trace.cost_after = relation.status == FullPlancostRelationStatus::PLANNED ?
      std::optional<double>(relation.path_length_m) : std::nullopt;
    trace.physical_path_length_m = trace.cost_after;
    trace.first_metre = relation.path;
    trace.stop_or_failure_reason = relation.reason;
    result.query_trace.push_back(std::move(trace));
  }
  switch (finished.status) {
    case FullPlancostDecisionStatus::DECISION_SELECTED:
      result.selected_first = finished.selected_first;
      result.selected_sequence = finished.selected_sequence;
      result.selection_status = DecisionSelectionStatus::ONLINE_SELECTED;
      result.stop_reason = DecisionStopReason::COMPLETED;
      result.terminal_stage = DecisionTerminalStage::COMPLETED;
      break;
    case FullPlancostDecisionStatus::MAP_REBUILD_REQUIRED:
      result.selection_status = DecisionSelectionStatus::RESTART_REQUIRED;
      result.stop_reason = DecisionStopReason::HARD_INVALIDATION;
      result.terminal_stage = DecisionTerminalStage::QUERY_SELECTION;
      break;
    case FullPlancostDecisionStatus::NO_SAFE_TARGET:
      result.selection_status = DecisionSelectionStatus::NO_VALID_DECISION;
      result.stop_reason = DecisionStopReason::NO_EXACT_K_SEQUENCE;
      result.terminal_stage = DecisionTerminalStage::QUERY_SELECTION;
      break;
    case FullPlancostDecisionStatus::PLANNER_TEMPORARY_FAILURE:
      result.selection_status = DecisionSelectionStatus::NO_VALID_DECISION;
      result.stop_reason = DecisionStopReason::ACTION_FAILURE;
      result.terminal_stage = DecisionTerminalStage::QUERY_SELECTION;
      break;
    case FullPlancostDecisionStatus::RESOURCE_EXHAUSTED:
      result.selection_status = DecisionSelectionStatus::NO_VALID_DECISION;
      result.stop_reason = DecisionStopReason::QUERY_BUDGET_EXHAUSTED;
      result.terminal_stage = DecisionTerminalStage::QUERY_SELECTION;
      break;
    case FullPlancostDecisionStatus::SAFETY_BLOCKED:
      result.selection_status = finished.cleanup_unconfirmed ?
        DecisionSelectionStatus::QUERY_CLEANUP_UNCONFIRMED :
        DecisionSelectionStatus::NO_VALID_DECISION;
      result.stop_reason = finished.cleanup_unconfirmed ?
        DecisionStopReason::CLEANUP_UNCONFIRMED :
        DecisionStopReason::HARD_INVALIDATION;
      result.terminal_stage = DecisionTerminalStage::QUERY_SELECTION;
      break;
    case FullPlancostDecisionStatus::PARTIAL_MATRIX_UNUSABLE:
    default:
      result.selection_status = DecisionSelectionStatus::NO_VALID_DECISION;
      result.stop_reason = DecisionStopReason::HARD_INVALIDATION;
      result.terminal_stage = DecisionTerminalStage::QUERY_SELECTION;
      break;
  }
  result.reason = std::string(to_string(finished.status)) + ":" + finished.reason;
  return result;
}

const char * to_string(DecisionSelectionStatus value) noexcept
{
  switch (value) {
    case DecisionSelectionStatus::ONLINE_SELECTED: return "ONLINE_SELECTED";
    case DecisionSelectionStatus::FALLBACK_SELECTED: return "FALLBACK_SELECTED";
    case DecisionSelectionStatus::NO_VALID_DECISION: return "NO_VALID_DECISION";
    case DecisionSelectionStatus::RESTART_REQUIRED: return "RESTART_REQUIRED";
    case DecisionSelectionStatus::QUERY_CLEANUP_UNCONFIRMED: return "QUERY_CLEANUP_UNCONFIRMED";
  }
  return "UNKNOWN";
}

const char * to_string(DecisionStopReason value) noexcept
{
  switch (value) {
    case DecisionStopReason::QUERY_BUDGET_EXHAUSTED: return "QUERY_BUDGET_EXHAUSTED";
    case DecisionStopReason::DP_BUDGET_EXHAUSTED: return "DP_BUDGET_EXHAUSTED";
    case DecisionStopReason::CYCLE_DEADLINE: return "CYCLE_DEADLINE";
    case DecisionStopReason::NO_QUERY_CANDIDATE: return "NO_QUERY_CANDIDATE";
    case DecisionStopReason::HARD_INVALIDATION: return "HARD_INVALIDATION";
    case DecisionStopReason::ACTION_FAILURE: return "ACTION_FAILURE";
    case DecisionStopReason::PREPARATION_TIMEOUT: return "PREPARATION_TIMEOUT";
    case DecisionStopReason::NO_EXACT_K_SEQUENCE: return "NO_EXACT_K_SEQUENCE";
    case DecisionStopReason::CLEANUP_UNCONFIRMED: return "CLEANUP_UNCONFIRMED";
    case DecisionStopReason::COMPLETED: return "COMPLETED";
  }
  return "UNKNOWN";
}

const char * to_string(DecisionTerminalStage value) noexcept
{
  switch (value) {
    case DecisionTerminalStage::INITIAL_FREEZE_ACQUIRE: return "INITIAL_FREEZE_ACQUIRE";
    case DecisionTerminalStage::FREEZE_DECISION: return "FREEZE_DECISION";
    case DecisionTerminalStage::DECISION_CURRENCY_CHECK: return "DECISION_CURRENCY_CHECK";
    case DecisionTerminalStage::QUERY_SELECTION: return "QUERY_SELECTION";
    case DecisionTerminalStage::POST_QUERY_CURRENCY_CHECK: return "POST_QUERY_CURRENCY_CHECK";
    case DecisionTerminalStage::FINAL_OUTPUT_CURRENCY_CHECK: return "FINAL_OUTPUT_CURRENCY_CHECK";
    case DecisionTerminalStage::COMPLETED: return "COMPLETED";
  }
  return "UNKNOWN";
}

const char * to_string(DecisionEvidenceLevel value) noexcept
{
  switch (value) {
    case DecisionEvidenceLevel::ONLINE_HEURISTIC: return "ONLINE_HEURISTIC";
    case DecisionEvidenceLevel::B3_OBSERVABLE_CURRENT: return "B3_OBSERVABLE_CURRENT";
    case DecisionEvidenceLevel::SYNTHETIC_TEST: return "SYNTHETIC_TEST";
  }
  return "UNKNOWN";
}

const char * to_string(VerificationScope value) noexcept
{
  switch (value) {
    case VerificationScope::STATIC_REVIEW: return "STATIC_REVIEW";
    case VerificationScope::SYNTHETIC_TEST: return "SYNTHETIC_TEST";
    case VerificationScope::REAL_ROS_VERIFIED: return "REAL_ROS_VERIFIED";
  }
  return "UNKNOWN";
}

const char * to_string(RefreezeAcquireStatus value) noexcept
{
  switch (value) {
    case RefreezeAcquireStatus::ACQUIRED: return "ACQUIRED";
    case RefreezeAcquireStatus::NO_NEW_FORMAL_BATCH: return "NO_NEW_FORMAL_BATCH";
    case RefreezeAcquireStatus::INVALID_JOINT_SNAPSHOT: return "INVALID_JOINT_SNAPSHOT";
    case RefreezeAcquireStatus::INSUFFICIENT_CANDIDATES: return "INSUFFICIENT_CANDIDATES";
    case RefreezeAcquireStatus::DEADLINE_EXPIRED: return "DEADLINE_EXPIRED";
    case RefreezeAcquireStatus::STOPPED: return "STOPPED";
    case RefreezeAcquireStatus::CLEANUP_UNCONFIRMED: return "CLEANUP_UNCONFIRMED";
    case RefreezeAcquireStatus::MAX_REFREEZES_REACHED: return "MAX_REFREEZES_REACHED";
  }
  return "UNKNOWN";
}

const char * to_string(RefreezeActivationStatus value) noexcept
{
  switch (value) {
    case RefreezeActivationStatus::ACTIVATED: return "ACTIVATED";
    case RefreezeActivationStatus::IDENTITY_MISMATCH: return "IDENTITY_MISMATCH";
    case RefreezeActivationStatus::NOT_CURRENT: return "NOT_CURRENT";
    case RefreezeActivationStatus::ACTION_NOT_CLEAN: return "ACTION_NOT_CLEAN";
    case RefreezeActivationStatus::DEADLINE_EXPIRED: return "DEADLINE_EXPIRED";
    case RefreezeActivationStatus::STOPPED: return "STOPPED";
    case RefreezeActivationStatus::NO_PENDING_FREEZE: return "NO_PENDING_FREEZE";
  }
  return "UNKNOWN";
}

const char * to_string(OracleFailureKind value) noexcept
{
  switch (value) {
    case OracleFailureKind::NONE: return "NONE";
    case OracleFailureKind::TIMEOUT: return "TIMEOUT";
    case OracleFailureKind::SERVICE_ERROR: return "SERVICE_ERROR";
    case OracleFailureKind::STALE: return "STALE";
    case OracleFailureKind::UNTRUSTED_FAILURE: return "UNTRUSTED_FAILURE";
    case OracleFailureKind::TRUSTED_EXPLICIT_UNREACHABLE:
      return "TRUSTED_EXPLICIT_UNREACHABLE";
  }
  return "UNKNOWN";
}

}  // namespace tag_ch2
