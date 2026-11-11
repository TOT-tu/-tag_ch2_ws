#include "tag_ch2_path_refinement/tag_ch2_decision_cycle.hpp"

#include <algorithm>
#include <cmath>

namespace tag_ch2
{
namespace
{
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

bool hard_response(const OracleCurrencyObservation & observation)
{
  return observation.hard_invalid();
}

void copy_counters(DecisionResult & result, const DecisionContext & context)
{
  result.submitted_q = context.submitted_q;
  result.phase1_used = context.phase1_used;
  result.dp_solver_count = context.dp_solver_count;
  result.baseline_dp_count = context.baseline_dp_count;
  result.refreeze_count = context.refreeze_count;
}
}  // namespace

std::optional<DecisionFreezeInput> SyntheticDecisionOracle::acquire_initial_freeze()
{
  auto result = std::move(initial_);
  initial_.reset();
  return result;
}

std::optional<DecisionFreezeInput> SyntheticDecisionOracle::acquire_refreeze(
  const FrozenSourceIdentity &)
{
  if (refreezes_.empty()) {return std::nullopt;}
  auto result = std::move(refreezes_.front());
  refreezes_.pop_front();
  return result;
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
  const Edge &, const FrozenSourceIdentity &, SteadyTimePoint)
{
  if (query_events_.empty()) {
    OracleQueryResponse result;
    result.reason = "oracle has no scripted query result";
    return result;
  }
  auto result = std::move(query_events_.front());
  query_events_.pop_front();
  return result;
}

DecisionResult run_decision_cycle(
  DecisionOracle & oracle, const DecisionCycleConfig & config, std::uint64_t decision_id)
{
  DecisionResult result;
  result.decision_id = decision_id;
  result.evidence_level = DecisionEvidenceLevel::SYNTHETIC_TEST;
  result.verification_scope = VerificationScope::SYNTHETIC_TEST;
  const auto prepare_started = oracle.now();
  const auto initial = oracle.acquire_initial_freeze();
  if (!initial) {
    result.stop_reason = DecisionStopReason::PREPARATION_TIMEOUT;
    result.reason = "oracle did not provide an initial formal freeze";
    return result;
  }
  auto context = make_decision_context(
    initial->source_identity.run_id, decision_id, config.query_budget, config.dp_budget,
    config.phase1_alpha, config.horizon, config.max_refreezes, config.prepare_duration,
    config.cycle_duration, prepare_started);
  auto frozen_result = freeze_decision(
    context, initial->source_identity, initial->candidate_pool, config.horizon, oracle.now());
  if (frozen_result.status != DecisionOperationStatus::ACCEPTED || !frozen_result.frozen) {
    result.stop_reason = oracle.now() >= context.prepare_deadline ?
      DecisionStopReason::PREPARATION_TIMEOUT : DecisionStopReason::HARD_INVALIDATION;
    result.reason = frozen_result.reason;
    return result;
  }
  std::optional<FrozenDecisionContext> frozen = std::move(frozen_result.frozen);
  result.source_identity = frozen->source_identity;
  result.final_freeze_id = frozen->source_identity.freeze_id;
  DpBudgetExecutor executor(context);
  QuerySelectionState selection_state;
  DecisionStopReason stop_reason = DecisionStopReason::COMPLETED;
  bool terminated = false;
  bool saw_online_cost = false;
  bool saw_b3_current = false;

  while (!terminated) {
    const auto now = oracle.now();
    if (context.cycle_deadline && now >= *context.cycle_deadline) {
      stop_reason = DecisionStopReason::CYCLE_DEADLINE;
      break;
    }
    const auto currency = oracle.observe_currency(frozen->source_identity, now);
    if (hard_response(currency)) {
      mark_hard_invalid(*frozen, "oracle currency hard invalidation");
      result.revocation_trace.push_back("hard invalidation before selection");
      const auto replacement = oracle.acquire_refreeze(frozen->source_identity);
      if (!replacement) {
        stop_reason = DecisionStopReason::HARD_INVALIDATION;
        result.selection_status = DecisionSelectionStatus::RESTART_REQUIRED;
        break;
      }
      auto refrozen = refreeze_decision(
        context, replacement->source_identity, replacement->candidate_pool, config.horizon, now);
      if (refrozen.status != DecisionOperationStatus::ACCEPTED || !refrozen.frozen) {
        stop_reason = DecisionStopReason::HARD_INVALIDATION;
        break;
      }
      frozen = std::move(refrozen.frozen);
      result.source_identity = frozen->source_identity;
      result.final_freeze_id = frozen->source_identity.freeze_id;
      continue;
    }

    const auto risks = oracle.observe_risks(frozen->source_identity, now);
    const auto selection = select_next_query(
      context, *frozen, executor, selection_state, risks, now, config.cost_max_age);
    result.decision_mode = selection.mode;
    result.selection_basis = selection.basis;
    if (selection.status != QuerySelectionStatus::SELECTED || !selection.selected_edge) {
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
    trace.edge = edge;
    trace.phase = selection.phase;
    trace.selection_basis = selection.basis;
    trace.cost_before = cost_before;
    trace.submitted = response.query_submitted;
    trace.original_b3_status = response.original_b3_status;
    trace.admission_kind = response.admission_kind;
    if (!response.query_submitted) {
      trace.stop_or_failure_reason = response.reason.empty() ? "query not submitted" : response.reason;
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
    if (hard_response(response.currency)) {
      trace.stop_or_failure_reason = "currency hard invalidation after query";
      result.query_trace.push_back(std::move(trace));
      mark_hard_invalid(*frozen, "oracle currency hard invalidation after query");
      const auto replacement = oracle.acquire_refreeze(frozen->source_identity);
      if (!replacement) {
        stop_reason = DecisionStopReason::HARD_INVALIDATION;
        result.selection_status = DecisionSelectionStatus::RESTART_REQUIRED;
        break;
      }
      auto refrozen = refreeze_decision(
        context, replacement->source_identity, replacement->candidate_pool, config.horizon, oracle.now());
      if (refrozen.status != DecisionOperationStatus::ACCEPTED || !refrozen.frozen) {
        stop_reason = DecisionStopReason::HARD_INVALIDATION;
        break;
      }
      frozen = std::move(refrozen.frozen);
      result.source_identity = frozen->source_identity;
      result.final_freeze_id = frozen->source_identity.freeze_id;
      continue;
    }

    if ((response.admission_kind == AdmissionKind::B3_CURRENT ||
      response.admission_kind == AdmissionKind::ONLINE_ESTIMATE) && response.admitted_cost) {
      const auto admission = apply_admitted_cost(
        *frozen, edge, response.admission_kind, *response.admitted_cost,
        response.completed_at, oracle.now(), response.source_identity, config.cost_max_age);
      if (admission == DecisionOperationStatus::ACCEPTED) {
        trace.cost_after = response.admitted_cost;
        saw_online_cost = true;
        saw_b3_current = saw_b3_current || response.admission_kind == AdmissionKind::B3_CURRENT;
        result.cost_update_trace.push_back(
          CostUpdateTraceEntry{edge, cost_before, *response.admitted_cost, frozen->matrix_revision});
      } else {
        trace.stop_or_failure_reason = "cost admission rejected";
      }
    }
    trace.matrix_revision = frozen->matrix_revision;
    result.query_trace.push_back(std::move(trace));
  }

  const auto final_now = oracle.now();
  const auto final_currency = oracle.observe_currency(frozen->source_identity, final_now);
  if (hard_response(final_currency)) {
    mark_hard_invalid(*frozen, "oracle currency hard invalidation before final output");
    result.selection_status = DecisionSelectionStatus::NO_VALID_DECISION;
    result.stop_reason = DecisionStopReason::HARD_INVALIDATION;
  }
  if (frozen && !frozen->hard_invalidated) {
    expire_admitted_costs(*frozen, final_now, config.cost_max_age, "final_cost_expired");
    const bool equal = matrices_equal(*frozen);
    auto final_dp = executor.solve_first_target(*frozen, !equal, final_now);
    std::optional<FirstTargetCompetition> competition;
    if (final_dp.competition &&
      (final_dp.status == DpExecutionStatus::COMPUTED || final_dp.status == DpExecutionStatus::CACHE_HIT)) {
      competition = final_dp.competition;
    } else {
      competition = executor.baseline_result(*frozen);
    }
    if (competition && competition->has_exact_k_sequence && !competition->selected_sequence.empty()) {
      result.selected_first = competition->selected_first;
      result.selected_sequence = competition->selected_sequence;
      result.selection_status = saw_online_cost ?
        DecisionSelectionStatus::ONLINE_SELECTED : DecisionSelectionStatus::FALLBACK_SELECTED;
      result.evidence_level = saw_b3_current ?
        DecisionEvidenceLevel::B3_OBSERVABLE_CURRENT : DecisionEvidenceLevel::ONLINE_HEURISTIC;
      if (!saw_online_cost) {result.evidence_level = DecisionEvidenceLevel::ONLINE_HEURISTIC;}
    } else {
      result.selection_status = DecisionSelectionStatus::NO_VALID_DECISION;
      if (stop_reason == DecisionStopReason::COMPLETED) {
        stop_reason = DecisionStopReason::NO_EXACT_K_SEQUENCE;
      }
    }
  } else {
    result.selection_status = DecisionSelectionStatus::NO_VALID_DECISION;
  }
  if (stop_reason == DecisionStopReason::CLEANUP_UNCONFIRMED) {
    result.selection_status = DecisionSelectionStatus::QUERY_CLEANUP_UNCONFIRMED;
  }
  result.stop_reason = stop_reason;
  if (frozen) {
    result.final_freeze_id = frozen->source_identity.freeze_id;
    result.source_identity = frozen->source_identity;
  }
  copy_counters(result, context);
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

}  // namespace tag_ch2
