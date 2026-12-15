#include "tag_ch2_path_refinement/tag_ch2_query_selection.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <tuple>

namespace tag_ch2
{
namespace
{
int sensitivity_rank(SensitivityState state)
{
  switch (state) {
    case SensitivityState::STRICT_FLIP: return 0;
    case SensitivityState::TIED: return 1;
    case SensitivityState::TIE_ONLY: return 2;
    case SensitivityState::NO_COMPETITOR: return 3;
    case SensitivityState::NO_FINITE_CRITICAL: return 4;
  }
  return 5;
}

int paper_layer_rank(SensitivityState state)
{
  switch (state) {
    case SensitivityState::STRICT_FLIP: return 0;
    case SensitivityState::TIED:
    case SensitivityState::TIE_ONLY:
    case SensitivityState::NO_COMPETITOR: return 1;
    case SensitivityState::NO_FINITE_CRITICAL: return 2;
  }
  return 3;
}

bool valid_risk(
  const RiskEligibility & risk, const FrozenSourceIdentity & identity, SteadyTimePoint now)
{
  if (risk.status != RiskEligibilityStatus::VALID || !risk.score ||
    !std::isfinite(*risk.score) || *risk.score < 0.0 || *risk.score > 1.0 ||
    !same_frozen_source_identity(risk.source_identity, identity) ||
    now < risk.checked_at || now - risk.checked_at > risk.max_age) {
    return false;
  }
  return true;
}

std::vector<Edge> sequence_edges(const std::vector<std::size_t> & sequence)
{
  std::vector<Edge> edges;
  if (sequence.empty()) {return edges;}
  edges.reserve(sequence.size());
  std::size_t source = 0U;
  for (const auto target : sequence) {
    edges.push_back(Edge{source, target});
    source = target;
  }
  return edges;
}

void append_unique(std::vector<Edge> & destination, const std::vector<Edge> & source)
{
  for (const auto & edge : source) {
    if (std::find(destination.begin(), destination.end(), edge) == destination.end()) {
      destination.push_back(edge);
    }
  }
}

bool is_v3(QuerySelectionPolicy policy)
{
  return policy == QuerySelectionPolicy::COMPETITION_SENSITIVITY_V3 ||
    policy == QuerySelectionPolicy::COMPETITION_ONLY_V3 ||
    policy == QuerySelectionPolicy::V3_INCUMBENT_SENS_ONLY ||
    policy == QuerySelectionPolicy::V3_RISK_AUGMENTED;
}

V3QueryRole alternate_v3_role(V3QueryRole role)
{
  return role == V3QueryRole::COMPETITOR_VERIFICATION ?
    V3QueryRole::INCUMBENT_SENSITIVITY : V3QueryRole::COMPETITOR_VERIFICATION;
}

QuerySelectionResult base_result(
  const FrozenDecisionContext & frozen, const QuerySelectionState & state)
{
  QuerySelectionResult result;
  result.phase = state.phase;
  result.mode = state.mode;
  result.source_identity = frozen.source_identity;
  result.matrix_revision = frozen.matrix_revision;
  return result;
}
}  // namespace

QuerySelectionResult select_next_query(
  DecisionContext & context, FrozenDecisionContext & frozen, DpBudgetExecutor & executor,
  QuerySelectionState & state, const std::map<Edge, RiskEligibility> & risk_eligibility,
  SteadyTimePoint now, SteadyDuration online_cost_max_age, QuerySelectionPolicy policy)
{
  QuerySelectionResult result = base_result(frozen, state);
  if (frozen.hard_invalidated) {
    result.status = QuerySelectionStatus::HARD_INVALID;
    result.reason = "frozen context is hard invalid";
    return result;
  }
  if (context.current_freeze_id != frozen.source_identity.freeze_id ||
    context.run_id != frozen.source_identity.run_id ||
    context.decision_id != frozen.source_identity.decision_id) {
    result.status = QuerySelectionStatus::INVALID_ARGUMENT;
    result.reason = "frozen context is not current";
    return result;
  }
  if (!state.initialized) {
    state.initialized = true;
    state.run_id = frozen.source_identity.run_id;
    state.decision_id = frozen.source_identity.decision_id;
    state.freeze_id = frozen.source_identity.freeze_id;
  } else if (state.run_id != frozen.source_identity.run_id ||
    state.decision_id != frozen.source_identity.decision_id) {
    result.status = QuerySelectionStatus::INVALID_ARGUMENT;
    result.reason = "selection state belongs to another decision";
    return result;
  } else if (state.freeze_id != frozen.source_identity.freeze_id) {
    state.freeze_id = frozen.source_identity.freeze_id;
    state.risk_mode_downgraded = false;
    state.mode = QuerySelectionMode::SENSITIVITY_ONLY;
    state.last_sequence.clear();
    state.last_first_target.reset();
    state.last_matrix_revision = 0U;
    state.next_v3_role = V3QueryRole::INCUMBENT_SENSITIVITY;
  }

  expire_admitted_costs(frozen, now, online_cost_max_age);
  result.matrix_revision = frozen.matrix_revision;
  result.phase = state.phase;
  result.mode = state.mode;
  const bool paper_layered = policy == QuerySelectionPolicy::PAPER_LAYERED_OURS_V2;
  const bool competition_v3 = is_v3(policy);
  const bool competition_only_v3 = policy == QuerySelectionPolicy::COMPETITION_ONLY_V3;
  const bool incumbent_only_v3 = policy == QuerySelectionPolicy::V3_INCUMBENT_SENS_ONLY;
  const bool risk_augmented_v3 = policy == QuerySelectionPolicy::V3_RISK_AUGMENTED;
  const bool matrices_equal = [&]() {
      if (frozen.C_work.node_count() != frozen.C_lower.node_count()) {return false;}
      for (std::size_t source = 0U; source < frozen.C_work.node_count(); ++source) {
        for (std::size_t target = 0U; target < frozen.C_work.node_count(); ++target) {
          if (frozen.C_work(source, target) != frozen.C_lower(source, target)) {return false;}
        }
      }
      return true;
    }();
  auto dp = executor.solve_first_target(frozen, !matrices_equal, now);
  if (dp.status == DpExecutionStatus::HARD_INVALID) {
    result.status = QuerySelectionStatus::HARD_INVALID;
    result.reason = "DP rejected hard-invalid context";
    return result;
  }
  if (dp.status == DpExecutionStatus::INVALID_ARGUMENT) {
    result.status = QuerySelectionStatus::INVALID_ARGUMENT;
    result.reason = "DP rejected stale identity";
    return result;
  }
  if (dp.status == DpExecutionStatus::DEADLINE_EXPIRED) {
    result.status = QuerySelectionStatus::DEADLINE_EXPIRED;
    result.reason = "cycle deadline expired before DP";
    return result;
  }
  if (dp.status == DpExecutionStatus::DP_BUDGET_EXHAUSTED) {
    result.status = QuerySelectionStatus::DP_BUDGET_EXHAUSTED;
    result.reason = "working DP budget exhausted";
    return result;
  }
  if (!dp.competition || !dp.competition->has_exact_k_sequence ||
    dp.competition->selected_sequence.empty()) {
    result.status = QuerySelectionStatus::NO_EXACT_K;
    result.reason = "current matrix has no exact-K sequence";
    return result;
  }

  result.current_first_target = dp.competition->selected_first;
  result.current_selected_sequence = dp.competition->selected_sequence;
  if (competition_v3) {
    result.competitor_first_target = dp.competition->competitor_first;
    result.competition_gap = dp.competition->competition_gap;
    result.competitor_selected_sequence = dp.competition->competitor_sequence;
  }
  const bool sequence_changed = !state.last_sequence.empty() &&
    state.last_sequence != dp.competition->selected_sequence;
  if (paper_layered || competition_v3) {
    // The paper policy has no legacy prefix phase.  Keep the public phase
    // field explicit for downstream traces, but use a separate policy identity
    // so historical two-stage records retain their original semantics.
    state.phase = QuerySelectionPhase::PHASE2;
    state.entered_phase2 = true;
  } else if (state.phase == QuerySelectionPhase::PHASE1 &&
    (state.entered_phase2 || context.phase1_limit == 0U ||
    context.phase1_used >= context.phase1_limit || sequence_changed)) {
    state.phase = QuerySelectionPhase::PHASE2;
    state.entered_phase2 = true;
  }
  state.last_sequence = dp.competition->selected_sequence;
  state.last_first_target = dp.competition->selected_first;
  state.last_matrix_revision = frozen.matrix_revision;
  result.phase = state.phase;

  std::vector<Edge> candidates;
  std::vector<Edge> v3_incumbent_pool;
  std::vector<Edge> v3_competitor_pool;
  bool saw_deadline = false;
  bool saw_query_budget = false;
  const auto candidate_edges = paper_layered ? [&]() {
      std::vector<Edge> all;
      for (const auto & item : frozen.edge_states) {all.push_back(item.first);}
      return all;
    }() : sequence_edges(dp.competition->selected_sequence);
  if (competition_v3) {
    const auto relations = classify_competition_relations(*dp.competition);
    v3_incumbent_pool = relations.incumbent_only;
    append_unique(v3_incumbent_pool, relations.shared);
    v3_competitor_pool = relations.competitor_only;
    if (competition_only_v3) {v3_incumbent_pool.clear();}
    if (incumbent_only_v3) {v3_competitor_pool.clear();}
    result.incumbent_candidate_edges = v3_incumbent_pool;
    result.competitor_candidate_edges = v3_competitor_pool;
    result.shared_edges = relations.shared;
  }
  const auto legal_candidates = [&](const std::vector<Edge> & edges) {
      std::vector<Edge> legal;
      for (const auto & edge : edges) {
        const auto found = frozen.edge_states.find(edge);
        if (found == frozen.edge_states.end() || found->second.attempted ||
          found->second.admitted || !std::isfinite(frozen.C_work(edge.source, edge.target))) {
          continue;
        }
        const auto submit_status = can_submit_query(context, frozen, edge, false, now);
        if (submit_status == DecisionOperationStatus::ACCEPTED) {
          legal.push_back(edge);
        } else if (submit_status == DecisionOperationStatus::DEADLINE_EXPIRED) {
          saw_deadline = true;
        } else if (submit_status == DecisionOperationStatus::BUDGET_EXHAUSTED) {
          saw_query_budget = true;
        }
      }
      return legal;
    };
  std::vector<Edge> selected_pool;
  V3QueryRole active_v3_role = V3QueryRole::NONE;
  if (competition_v3) {
    active_v3_role = state.next_v3_role;
    const auto & preferred = active_v3_role == V3QueryRole::COMPETITOR_VERIFICATION ?
      v3_competitor_pool : v3_incumbent_pool;
    selected_pool = legal_candidates(preferred);
    if (selected_pool.empty()) {
      const auto alternate = alternate_v3_role(active_v3_role);
      const auto & fallback_pool = alternate == V3QueryRole::COMPETITOR_VERIFICATION ?
        v3_competitor_pool : v3_incumbent_pool;
      selected_pool = legal_candidates(fallback_pool);
      if (!selected_pool.empty()) {
        active_v3_role = alternate;
      }
    }
    if (selected_pool.empty()) {
      active_v3_role = V3QueryRole::DETERMINISTIC_FALLBACK;
      selected_pool = legal_candidates(sequence_edges(dp.competition->selected_sequence));
    }
  }
  const auto & selected_candidate_edges = competition_v3 ? selected_pool : candidate_edges;
  for (const auto & edge : selected_candidate_edges) {
    if (competition_v3) {
      candidates.push_back(edge);
      continue;
    }
    const auto found = frozen.edge_states.find(edge);
    if (found == frozen.edge_states.end() || found->second.attempted || found->second.admitted ||
      !std::isfinite(frozen.C_work(edge.source, edge.target))) {
      continue;
    }
    const auto submit_status = can_submit_query(
      context, frozen, edge, state.phase == QuerySelectionPhase::PHASE1, now);
    if (submit_status == DecisionOperationStatus::ACCEPTED) {
      candidates.push_back(edge);
    } else if (submit_status == DecisionOperationStatus::DEADLINE_EXPIRED) {
      saw_deadline = true;
    } else if (submit_status == DecisionOperationStatus::BUDGET_EXHAUSTED) {
      saw_query_budget = true;
    }
  }
  if (candidates.empty()) {
    result.status = saw_deadline ? QuerySelectionStatus::DEADLINE_EXPIRED :
      (saw_query_budget || context.submitted_q >= context.B_q ?
      QuerySelectionStatus::QUERY_BUDGET_EXHAUSTED : QuerySelectionStatus::NO_CANDIDATE);
    result.reason = "no legal unattempted edge on current sequence";
    return result;
  }
  result.candidate_trace.reserve(candidates.size());
  for (const auto & edge : candidates) {
    QuerySelectionResult::CandidateTrace trace;
    trace.edge = edge;
    if (!competition_v3) {
      const auto risk = risk_eligibility.find(edge);
      trace.risk_valid = risk != risk_eligibility.end() &&
        valid_risk(risk->second, frozen.source_identity, now);
      if (trace.risk_valid) {trace.risk_score = risk->second.score;}
    }
    trace.query_role = competition_v3 ? active_v3_role : V3QueryRole::NONE;
    result.candidate_trace.push_back(std::move(trace));
  }
  const std::size_t remaining_dp = context.B_dp > context.dp_solver_count ?
    context.B_dp - context.dp_solver_count : 0U;
  if (remaining_dp == 0U) {
    result.status = QuerySelectionStatus::DP_BUDGET_EXHAUSTED;
    result.reason = "no DP unit remains for post-query re-optimization";
    return result;
  }
  if (competition_v3) {
    state.mode = QuerySelectionMode::SENSITIVITY_ONLY;
    result.mode = state.mode;
    result.selected_query_role = active_v3_role;
    const std::size_t evaluation_limit = remaining_dp > 1U ? remaining_dp - 1U : 0U;
    std::vector<std::pair<Edge, EdgeSensitivity>> evaluated;
    std::vector<std::pair<Edge, DpExecutionResult>> structural;
    bool partial = false;
    std::size_t new_evaluations = 0U;
    std::size_t evaluated_count = 0U;
    for (std::size_t index = 0U; index < candidates.size(); ++index) {
      if (new_evaluations >= evaluation_limit) {
        partial = true;
        result.candidate_trace[index].not_evaluated = true;
        continue;
      }
      if (active_v3_role == V3QueryRole::COMPETITOR_VERIFICATION) {
        const auto competitor = dp.competition->competitor_first;
        if (!competitor) {
          partial = true;
          result.candidate_trace[index].not_evaluated = true;
          continue;
        }
        const auto importance = executor.evaluate_competitor_structural_importance(
          frozen, *competitor, candidates[index], now);
        if (importance.status == DpExecutionStatus::COMPUTED ||
          importance.status == DpExecutionStatus::CACHE_HIT) {
          ++evaluated_count;
          structural.emplace_back(candidates[index], importance);
          result.candidate_trace[index].competitor_structural_importance =
            importance.structural_importance;
          result.candidate_trace[index].competitor_has_finite_alternative =
            importance.structural_has_finite_alternative;
          if (importance.status == DpExecutionStatus::COMPUTED) {++new_evaluations;}
        } else {
          partial = true;
          result.candidate_trace[index].not_evaluated = true;
          break;
        }
      } else {
        const auto sensitivity = executor.evaluate_edge_sensitivity(
          frozen, candidates[index], now);
        if (sensitivity.status == DpExecutionStatus::COMPUTED ||
          sensitivity.status == DpExecutionStatus::CACHE_HIT) {
          ++evaluated_count;
          if (sensitivity.sensitivity) {
            evaluated.emplace_back(candidates[index], *sensitivity.sensitivity);
            result.candidate_trace[index].sensitivity_evaluated = true;
            result.candidate_trace[index].sensitivity_state = sensitivity.sensitivity->state;
            result.candidate_trace[index].sensitivity_score = sensitivity.sensitivity->score;
            result.candidate_trace[index].critical_delta = sensitivity.sensitivity->critical_delta;
          }
          if (sensitivity.status == DpExecutionStatus::COMPUTED) {++new_evaluations;}
        } else {
          partial = true;
          result.candidate_trace[index].not_evaluated = true;
          break;
        }
      }
    }
    partial = partial || evaluated_count < candidates.size();
    if (!evaluated.empty()) {
      std::sort(evaluated.begin(), evaluated.end(), [&](const auto & lhs, const auto & rhs) {
        const int lhs_rank = sensitivity_rank(lhs.second.state);
        const int rhs_rank = sensitivity_rank(rhs.second.state);
        if (lhs_rank != rhs_rank) {return lhs_rank < rhs_rank;}
        if (lhs.second.state == SensitivityState::STRICT_FLIP &&
          lhs.second.critical_delta != rhs.second.critical_delta) {
          return lhs.second.critical_delta < rhs.second.critical_delta;
        }
        if (risk_augmented_v3) {
          const auto lhs_risk = risk_eligibility.find(lhs.first);
          const auto rhs_risk = risk_eligibility.find(rhs.first);
          const bool lhs_valid = lhs_risk != risk_eligibility.end() &&
            valid_risk(lhs_risk->second, frozen.source_identity, now);
          const bool rhs_valid = rhs_risk != risk_eligibility.end() &&
            valid_risk(rhs_risk->second, frozen.source_identity, now);
          if (lhs_valid != rhs_valid) {return lhs_valid;}
          if (lhs_valid && rhs_valid && lhs.second.score != rhs.second.score) {
            const double lhs_score = lhs.second.score * *lhs_risk->second.score;
            const double rhs_score = rhs.second.score * *rhs_risk->second.score;
            if (lhs_score != rhs_score) {return lhs_score > rhs_score;}
          }
        }
        if (lhs.second.score != rhs.second.score) {return lhs.second.score > rhs.second.score;}
        return lhs.first < rhs.first;
      });
      result.selected_edge = evaluated.front().first;
      result.sensitivity = evaluated.front().second;
      result.sensitivity_partial = partial;
      result.basis = SelectionBasis::V3_INCUMBENT_SENSITIVITY;
    } else if (!structural.empty()) {
      std::sort(structural.begin(), structural.end(), [](const auto & lhs, const auto & rhs) {
        if (lhs.second.structural_has_finite_alternative !=
          rhs.second.structural_has_finite_alternative) {
          return lhs.second.structural_has_finite_alternative;
        }
        if (lhs.second.structural_importance && rhs.second.structural_importance &&
          *lhs.second.structural_importance != *rhs.second.structural_importance) {
          return *lhs.second.structural_importance > *rhs.second.structural_importance;
        }
        return lhs.first < rhs.first;
      });
      result.selected_edge = structural.front().first;
      result.competitor_structural_importance = structural.front().second.structural_importance;
      result.competitor_has_finite_alternative =
        structural.front().second.structural_has_finite_alternative;
      result.sensitivity_partial = partial;
      result.basis = SelectionBasis::V3_COMPETITOR_VERIFICATION;
    } else {
      result.selected_edge = candidates.front();
      result.sensitivity_partial = true;
      result.basis = SelectionBasis::V3_DETERMINISTIC_FALLBACK;
      active_v3_role = V3QueryRole::DETERMINISTIC_FALLBACK;
      result.selected_query_role = active_v3_role;
    }
    for (auto & trace : result.candidate_trace) {
      trace.query_role = active_v3_role;
      trace.selected = trace.edge == *result.selected_edge;
    }
    if (risk_augmented_v3 && result.selected_edge) {
      const auto selected_risk = risk_eligibility.find(*result.selected_edge);
      if (selected_risk != risk_eligibility.end() &&
        valid_risk(selected_risk->second, frozen.source_identity, now)) {
        result.risk_score = selected_risk->second.score;
      }
    }
    state.next_v3_role = active_v3_role == V3QueryRole::COMPETITOR_VERIFICATION ?
      V3QueryRole::INCUMBENT_SENSITIVITY : V3QueryRole::COMPETITOR_VERIFICATION;
    result.status = QuerySelectionStatus::SELECTED;
      result.reason = active_v3_role == V3QueryRole::COMPETITOR_VERIFICATION ?
      "V3 competitor verification by structural importance" :
      (active_v3_role == V3QueryRole::INCUMBENT_SENSITIVITY ?
      "V3 incumbent sensitivity ranking" : "V3 deterministic fallback");
    return result;
  }
  if (!paper_layered && state.phase == QuerySelectionPhase::PHASE1) {
    result.status = QuerySelectionStatus::SELECTED;
    result.selected_edge = candidates.front();
    result.candidate_trace.front().selected = true;
    result.basis = SelectionBasis::PHASE1_SEQUENCE_PREFIX;
    result.reason = "selected current optimal sequence prefix";
    return result;
  }

  bool all_risk_valid = true;
  for (const auto & edge : candidates) {
    const auto found = risk_eligibility.find(edge);
    if (found == risk_eligibility.end() || !valid_risk(found->second, frozen.source_identity, now)) {
      all_risk_valid = false;
      break;
    }
  }
  if (!paper_layered && (state.risk_mode_downgraded || !all_risk_valid)) {
    state.risk_mode_downgraded = true;
    state.mode = QuerySelectionMode::SENSITIVITY_ONLY;
  } else {
    state.mode = QuerySelectionMode::RISK_SENSITIVITY;
  }
  result.mode = state.mode;

  std::vector<std::pair<Edge, EdgeSensitivity>> evaluated;
  bool partial = false;
  std::size_t new_evaluations = 0U;
  const std::size_t new_evaluation_limit = remaining_dp > 1U ? remaining_dp - 1U : 0U;
  for (std::size_t index = 0U; index < candidates.size(); ++index) {
    if (!executor.has_edge_sensitivity_cache(frozen, candidates[index]) &&
      new_evaluations >= new_evaluation_limit) {
      partial = true;
      result.candidate_trace[index].not_evaluated = true;
      continue;
    }
    const auto sensitivity = executor.evaluate_edge_sensitivity(frozen, candidates[index], now);
    if (sensitivity.status == DpExecutionStatus::COMPUTED ||
      sensitivity.status == DpExecutionStatus::CACHE_HIT) {
      if (sensitivity.sensitivity) {
        evaluated.emplace_back(candidates[index], *sensitivity.sensitivity);
        auto & trace = result.candidate_trace[index];
        trace.sensitivity_evaluated = true;
        trace.sensitivity_state = sensitivity.sensitivity->state;
        trace.sensitivity_score = sensitivity.sensitivity->score;
        trace.critical_delta = sensitivity.sensitivity->critical_delta;
        trace.priority_tier = sensitivity_rank(sensitivity.sensitivity->state);
      }
      if (sensitivity.status == DpExecutionStatus::COMPUTED) {++new_evaluations;}
    } else if (sensitivity.status == DpExecutionStatus::DEADLINE_EXPIRED) {
      result.status = QuerySelectionStatus::DEADLINE_EXPIRED;
      result.reason = "cycle deadline expired during sensitivity evaluation";
      return result;
    } else {
      partial = true;
      result.candidate_trace[index].not_evaluated = true;
      break;
    }
  }
  partial = partial || evaluated.size() < candidates.size();
  result.sensitivity_partial = partial;
  if (evaluated.empty()) {
    if (remaining_dp < 1U) {
      result.status = QuerySelectionStatus::DP_BUDGET_EXHAUSTED;
      result.reason = "no sensitivity or post-query DP budget remains";
      return result;
    }
    result.status = QuerySelectionStatus::SELECTED;
    result.selected_edge = candidates.front();
    result.candidate_trace.front().selected = true;
    result.basis = paper_layered ? SelectionBasis::PAPER_LAYERED_FALLBACK :
      SelectionBasis::DETERMINISTIC_BUDGET_FALLBACK;
    result.mode = state.mode;
    result.reason = "sensitivity not evaluated; deterministic budget fallback";
    return result;
  }

  std::sort(evaluated.begin(), evaluated.end(), [&](const auto & lhs, const auto & rhs) {
    if (paper_layered) {
      const int lhs_paper_rank = paper_layer_rank(lhs.second.state);
      const int rhs_paper_rank = paper_layer_rank(rhs.second.state);
      if (lhs_paper_rank != rhs_paper_rank) {return lhs_paper_rank < rhs_paper_rank;}
      const auto lhs_risk = risk_eligibility.find(lhs.first);
      const auto rhs_risk = risk_eligibility.find(rhs.first);
      const bool lhs_valid = lhs_risk != risk_eligibility.end() &&
        valid_risk(lhs_risk->second, frozen.source_identity, now);
      const bool rhs_valid = rhs_risk != risk_eligibility.end() &&
        valid_risk(rhs_risk->second, frozen.source_identity, now);
      if (lhs_valid != rhs_valid) {return lhs_valid;}
      if (lhs_paper_rank == 0 && lhs_valid && rhs_valid) {
        const double lhs_score = lhs.second.score * *lhs_risk->second.score;
        const double rhs_score = rhs.second.score * *rhs_risk->second.score;
        if (lhs_score != rhs_score) {return lhs_score > rhs_score;}
      } else if (lhs_valid && rhs_valid &&
        *lhs_risk->second.score != *rhs_risk->second.score) {
        if (lhs_paper_rank > 0) {return *lhs_risk->second.score > *rhs_risk->second.score;}
      }
      return std::tie(lhs.first.source, lhs.first.target) <
        std::tie(rhs.first.source, rhs.first.target);
    }
    const int lhs_rank = sensitivity_rank(lhs.second.state);
    const int rhs_rank = sensitivity_rank(rhs.second.state);
    if (lhs_rank != rhs_rank) {return lhs_rank < rhs_rank;}
    double lhs_score = lhs.second.score;
    double rhs_score = rhs.second.score;
    if (state.mode == QuerySelectionMode::RISK_SENSITIVITY) {
      lhs_score *= *risk_eligibility.at(lhs.first).score;
      rhs_score *= *risk_eligibility.at(rhs.first).score;
    }
    if (lhs_score != rhs_score) {return lhs_score > rhs_score;}
    return std::tie(lhs.first.source, lhs.first.target) <
      std::tie(rhs.first.source, rhs.first.target);
  });
  const auto chosen = evaluated.front();
  result.status = QuerySelectionStatus::SELECTED;
  result.selected_edge = chosen.first;
  for (auto & trace : result.candidate_trace) {
    if (trace.edge == chosen.first) {
      trace.selected = true;
      if (trace.sensitivity_score) {
        double score = *trace.sensitivity_score;
        if ((!paper_layered && state.mode == QuerySelectionMode::RISK_SENSITIVITY) ||
          (paper_layered && trace.risk_valid)) {
          score *= *trace.risk_score;
        }
        trace.priority_score = score;
      }
    } else if (trace.sensitivity_score) {
      double score = *trace.sensitivity_score;
        if ((!paper_layered && state.mode == QuerySelectionMode::RISK_SENSITIVITY) ||
          (paper_layered && trace.risk_valid)) {
        score *= *trace.risk_score;
      }
      trace.priority_score = score;
    }
  }
  result.sensitivity = chosen.second;
  if (paper_layered) {
    const auto selected_risk = risk_eligibility.find(chosen.first);
    if (selected_risk != risk_eligibility.end() &&
      valid_risk(selected_risk->second, frozen.source_identity, now)) {
      result.risk_score = selected_risk->second.score;
      result.basis = SelectionBasis::PAPER_LAYERED_RISK_SENSITIVITY;
    } else {
      result.basis = SelectionBasis::PAPER_LAYERED_SENSITIVITY_ONLY;
    }
    result.reason = partial ? "paper layered ranking; partial sensitivity" :
      "paper layered risk/sensitivity ranking";
  } else if (state.mode == QuerySelectionMode::RISK_SENSITIVITY) {
    result.risk_score = risk_eligibility.at(chosen.first).score;
    result.basis = SelectionBasis::RISK_SENSITIVITY;
  } else {
    result.basis = SelectionBasis::SENSITIVITY_ONLY;
  }
  result.reason = partial ? "partially evaluated sensitivity ranking" : "sensitivity ranking";
  return result;
}

const char * to_string(QuerySelectionPhase value) noexcept
{
  return value == QuerySelectionPhase::PHASE1 ? "PHASE1" : "PHASE2";
}

const char * to_string(QuerySelectionMode value) noexcept
{
  switch (value) {
    case QuerySelectionMode::RISK_SENSITIVITY: return "RISK_SENSITIVITY";
    case QuerySelectionMode::SENSITIVITY_ONLY: return "SENSITIVITY_ONLY";
  }
  return "UNKNOWN";
}

const char * to_string(QuerySelectionPolicy value) noexcept
{
  switch (value) {
    case QuerySelectionPolicy::LEGACY_TWO_STAGE_OURS_V1: return "LEGACY_TWO_STAGE_OURS_V1";
    case QuerySelectionPolicy::PAPER_LAYERED_OURS_V2: return "PAPER_LAYERED_OURS_V2";
    case QuerySelectionPolicy::COMPETITION_SENSITIVITY_V3: return "COMPETITION_SENSITIVITY_V3";
    case QuerySelectionPolicy::COMPETITION_ONLY_V3: return "COMPETITION_ONLY_V3";
    case QuerySelectionPolicy::V3_INCUMBENT_SENS_ONLY: return "V3_INCUMBENT_SENS_ONLY";
    case QuerySelectionPolicy::V3_RISK_AUGMENTED: return "V3_RISK_AUGMENTED";
  }
  return "UNKNOWN";
}

const char * to_string(V3QueryRole value) noexcept
{
  switch (value) {
    case V3QueryRole::INCUMBENT_SENSITIVITY: return "INCUMBENT_SENSITIVITY";
    case V3QueryRole::COMPETITOR_VERIFICATION: return "COMPETITOR_VERIFICATION";
    case V3QueryRole::DETERMINISTIC_FALLBACK: return "DETERMINISTIC_FALLBACK";
    case V3QueryRole::NONE: return "NONE";
  }
  return "UNKNOWN";
}

const char * to_string(RiskEligibilityStatus value) noexcept
{
  switch (value) {
    case RiskEligibilityStatus::VALID: return "VALID";
    case RiskEligibilityStatus::MISSING: return "MISSING";
    case RiskEligibilityStatus::EXPIRED: return "EXPIRED";
    case RiskEligibilityStatus::IDENTITY_MISMATCH: return "IDENTITY_MISMATCH";
    case RiskEligibilityStatus::INVALID: return "INVALID";
  }
  return "UNKNOWN";
}

const char * to_string(QuerySelectionStatus value) noexcept
{
  switch (value) {
    case QuerySelectionStatus::SELECTED: return "SELECTED";
    case QuerySelectionStatus::NO_CANDIDATE: return "NO_CANDIDATE";
    case QuerySelectionStatus::QUERY_BUDGET_EXHAUSTED: return "QUERY_BUDGET_EXHAUSTED";
    case QuerySelectionStatus::DP_BUDGET_EXHAUSTED: return "DP_BUDGET_EXHAUSTED";
    case QuerySelectionStatus::DEADLINE_EXPIRED: return "DEADLINE_EXPIRED";
    case QuerySelectionStatus::INVALID_ARGUMENT: return "INVALID_ARGUMENT";
    case QuerySelectionStatus::HARD_INVALID: return "HARD_INVALID";
    case QuerySelectionStatus::NO_EXACT_K: return "NO_EXACT_K";
  }
  return "UNKNOWN";
}

const char * to_string(SelectionBasis value) noexcept
{
  switch (value) {
    case SelectionBasis::PHASE1_SEQUENCE_PREFIX: return "PHASE1_SEQUENCE_PREFIX";
    case SelectionBasis::RISK_SENSITIVITY: return "RISK_SENSITIVITY";
    case SelectionBasis::SENSITIVITY_ONLY: return "SENSITIVITY_ONLY";
    case SelectionBasis::DETERMINISTIC_BUDGET_FALLBACK: return "DETERMINISTIC_BUDGET_FALLBACK";
    case SelectionBasis::PAPER_LAYERED_RISK_SENSITIVITY: return "PAPER_LAYERED_RISK_SENSITIVITY";
    case SelectionBasis::PAPER_LAYERED_SENSITIVITY_ONLY: return "PAPER_LAYERED_SENSITIVITY_ONLY";
    case SelectionBasis::PAPER_LAYERED_FALLBACK: return "PAPER_LAYERED_FALLBACK";
    case SelectionBasis::V3_INCUMBENT_SENSITIVITY: return "V3_INCUMBENT_SENSITIVITY";
    case SelectionBasis::V3_COMPETITOR_VERIFICATION: return "V3_COMPETITOR_VERIFICATION";
    case SelectionBasis::V3_DETERMINISTIC_FALLBACK: return "V3_DETERMINISTIC_FALLBACK";
    case SelectionBasis::NONE: return "NONE";
  }
  return "UNKNOWN";
}

int sensitivity_priority_tier(SensitivityState state) noexcept
{
  return sensitivity_rank(state);
}

}  // namespace tag_ch2
