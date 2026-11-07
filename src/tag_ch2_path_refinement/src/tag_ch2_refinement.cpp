#include "tag_ch2_path_refinement/tag_ch2_refinement.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <tuple>

namespace tag_ch2
{

namespace
{

std::uint64_t steady_milliseconds()
{
  return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
      std::chrono::steady_clock::now().time_since_epoch()).count());
}

int tier_for(SensitivityState state)
{
  switch (state) {
    case SensitivityState::STRICT_FLIP: return 1;
    case SensitivityState::TIED:
    case SensitivityState::TIE_ONLY:
    case SensitivityState::NO_COMPETITOR: return 2;
    case SensitivityState::NO_FINITE_CRITICAL: return 3;
  }
  return 3;
}

int state_order(SensitivityState state)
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

struct Certificate
{
  DecisionStatus status{DecisionStatus::NO_QUERY_CANDIDATE};
  std::size_t selected{0U};
  std::vector<std::size_t> ties;
  bool valid{false};
};

Certificate try_certificate(
  const CostMatrix & lower,
  const CostMatrix & verified,
  std::size_t horizon,
  bool lower_bound_valid,
  double epsilon)
{
  Certificate certificate;
  if (!lower_bound_valid) {
    return certificate;
  }
  const FirstTargetCompetition lower_competition =
    compute_first_target_competition(lower, horizon, epsilon);
  const FirstTargetCompetition upper_competition =
    compute_first_target_competition(verified, horizon, epsilon);
  if (!lower_competition.has_exact_k_sequence || !upper_competition.has_exact_k_sequence) {
    return certificate;
  }

  double best_upper = kInfinity;
  std::size_t best_first = 0U;
  for (std::size_t first = 1U; first < upper_competition.costs.size(); ++first) {
    const double upper = upper_competition.costs[first];
    if (upper < best_upper - epsilon) {
      best_upper = upper;
      best_first = first;
    }
  }
  if (!std::isfinite(best_upper)) {
    return certificate;
  }

  bool strictly_better = true;
  for (std::size_t other = 1U; other < lower_competition.costs.size(); ++other) {
    if (other == best_first) {
      continue;
    }
    if (!(best_upper < lower_competition.costs[other] - epsilon)) {
      strictly_better = false;
      break;
    }
  }
  if (strictly_better) {
    certificate.status = DecisionStatus::CERTIFIED;
    certificate.selected = best_first;
    certificate.valid = true;
    return certificate;
  }

  std::vector<std::size_t> exact_ties;
  for (std::size_t first = 1U; first < upper_competition.costs.size(); ++first) {
    if (approximately_equal(upper_competition.costs[first], best_upper, epsilon) &&
      approximately_equal(lower_competition.costs[first], best_upper, epsilon))
    {
      exact_ties.push_back(first);
    }
  }
  bool nobody_can_beat = true;
  for (std::size_t first = 1U; first < lower_competition.costs.size(); ++first) {
    if (lower_competition.costs[first] < best_upper - epsilon) {
      nobody_can_beat = false;
      break;
    }
  }
  if (exact_ties.size() >= 2U && nobody_can_beat) {
    certificate.status = DecisionStatus::CERTIFIED_TIE;
    certificate.selected = exact_ties.front();
    certificate.ties = std::move(exact_ties);
    certificate.valid = true;
  }
  return certificate;
}

}  // namespace

void sort_query_priorities(std::vector<QueryPriority> & priorities, double epsilon)
{
  // Epsilon remains part of the public interface because callers use it for
  // sensitivity computation. Pairwise epsilon comparisons are deliberately
  // forbidden here: they do not define a strict weak ordering for std::sort.
  static_cast<void>(epsilon);
  for (const QueryPriority & priority : priorities) {
    if (!std::isfinite(priority.primary_score) || !std::isfinite(priority.risk)) {
      throw std::invalid_argument("query priority scores must be finite for deterministic sorting");
    }
  }
  std::stable_sort(priorities.begin(), priorities.end(),
    [](const QueryPriority & lhs, const QueryPriority & rhs) {
      if (lhs.tier != rhs.tier) {
        return lhs.tier < rhs.tier;
      }
      if (lhs.primary_score != rhs.primary_score) {
        return lhs.primary_score > rhs.primary_score;
      }
      if (lhs.risk != rhs.risk) {
        return lhs.risk > rhs.risk;
      }
      const int lhs_state = state_order(lhs.sensitivity.state);
      const int rhs_state = state_order(rhs.sensitivity.state);
      if (lhs_state != rhs_state) {
        return lhs_state < rhs_state;
      }
      return lhs.edge < rhs.edge;
    });
}

std::vector<QueryPriority> rank_query_candidates(
  const CostMatrix & mixed_costs,
  std::size_t horizon,
  const RiskMap & risks,
  const std::set<Edge> & attempted,
  double epsilon)
{
  std::vector<QueryPriority> priorities;
  for (std::size_t source = 0U; source <= mixed_costs.candidate_count(); ++source) {
    for (std::size_t target = 1U; target <= mixed_costs.candidate_count(); ++target) {
      const Edge edge{source, target};
      if (source == target || attempted.count(edge) != 0U ||
        !std::isfinite(mixed_costs(source, target)))
      {
        continue;
      }
      QueryPriority priority;
      priority.edge = edge;
      const auto risk = risks.find(edge);
      priority.risk = risk == risks.end() ? 0.0 : risk->second;
      if (!std::isfinite(priority.risk) || priority.risk < 0.0) {
        throw std::invalid_argument("edge risk must be finite and non-negative");
      }
      priority.sensitivity = compute_edge_sensitivity(mixed_costs, horizon, edge, epsilon);
      priority.tier = tier_for(priority.sensitivity.state);
      priority.primary_score = priority.tier == 1 ?
        priority.risk * priority.sensitivity.score : priority.risk;
      priorities.push_back(std::move(priority));
    }
  }
  sort_query_priorities(priorities, epsilon);
  return priorities;
}

RefinementResult run_path_refinement(
  const CostMatrix & lower_costs,
  const RiskMap & risks,
  const SnapshotToken & snapshot,
  const RefinementConfig & config,
  PlannerCostOracle & planner,
  ClockFunction clock)
{
  RefinementResult result(lower_costs.candidate_count());
  result.mixed_costs = lower_costs;
  result.lower_bound_still_valid = config.lower_bound_guaranteed;
  if (!clock) {
    clock = steady_milliseconds;
  }
  if (config.horizon == 0U || config.horizon > lower_costs.candidate_count()) {
    result.status = DecisionStatus::NO_EXACT_K_SEQUENCE;
    return result;
  }
  const FirstTargetCompetition initial = compute_first_target_competition(
    result.mixed_costs, config.horizon, config.epsilon);
  if (!initial.has_exact_k_sequence) {
    result.status = result.lower_bound_still_valid ?
      DecisionStatus::NO_EXACT_K_SEQUENCE : DecisionStatus::LOWER_BOUND_NOT_GUARANTEED;
    return result;
  }

  const std::uint64_t start_ms = clock();
  std::set<Edge> attempted;
  while (true) {
    const FirstTargetCompetition current_lower = compute_first_target_competition(
      result.mixed_costs, config.horizon, config.epsilon);
    if (!current_lower.has_exact_k_sequence) {
      result.status = result.lower_bound_still_valid ?
        DecisionStatus::NO_EXACT_K_SEQUENCE :
        DecisionStatus::LOWER_BOUND_NOT_GUARANTEED;
      return result;
    }
    const Certificate certificate = try_certificate(
      result.mixed_costs, result.verified_costs, config.horizon,
      result.lower_bound_still_valid, config.epsilon);
    if (certificate.valid) {
      result.status = certificate.status;
      result.selected_first = certificate.selected;
      result.certified_tied_first_targets = certificate.ties;
      return result;
    }
    if (result.query_count >= config.max_queries) {
      result.status = result.lower_bound_still_valid ?
        DecisionStatus::QUERY_BUDGET_EXHAUSTED :
        DecisionStatus::LOWER_BOUND_NOT_GUARANTEED;
      return result;
    }
    const std::uint64_t now_ms = clock();
    const std::uint64_t elapsed_ms = now_ms >= start_ms ? now_ms - start_ms : 0U;
    if (elapsed_ms >= config.wall_time_budget_ms) {
      result.status = result.lower_bound_still_valid ?
        DecisionStatus::TIME_BUDGET_EXHAUSTED :
        DecisionStatus::LOWER_BOUND_NOT_GUARANTEED;
      return result;
    }

    std::vector<QueryPriority> priorities = rank_query_candidates(
      result.mixed_costs, config.horizon, risks, attempted, config.epsilon);
    if (priorities.empty()) {
      result.status = result.lower_bound_still_valid ?
        DecisionStatus::NO_QUERY_CANDIDATE :
        DecisionStatus::LOWER_BOUND_NOT_GUARANTEED;
      return result;
    }
    QueryPriority selected = priorities.front();
    attempted.insert(selected.edge);
    const std::uint64_t remaining_ms = config.wall_time_budget_ms - elapsed_ms;
    PlannerQueryResult response = planner.query(selected.edge, snapshot, remaining_ms);
    ++result.query_count;

    QueryRecord record;
    record.priority = selected;
    record.outcome = response.outcome;
    record.returned_cost = response.refined_cost;
    record.detail = response.detail;
    const std::uint64_t after_ms = clock();
    record.elapsed_ms_after_query = after_ms >= start_ms ? after_ms - start_ms : 0U;

    if (record.elapsed_ms_after_query > config.wall_time_budget_ms) {
      record.outcome = QueryOutcome::TIMEOUT;
      record.detail = "client wall-clock deadline expired; late result discarded";
      result.records.push_back(std::move(record));
      result.status = result.lower_bound_still_valid ?
        DecisionStatus::TIME_BUDGET_EXHAUSTED :
        DecisionStatus::LOWER_BOUND_NOT_GUARANTEED;
      return result;
    }
    const bool outcome_has_planner_result =
      response.outcome == QueryOutcome::VALID_PATH ||
      response.outcome == QueryOutcome::EXPLICIT_UNREACHABLE;
    if (response.outcome == QueryOutcome::STALE_RESULT ||
      (outcome_has_planner_result && response.snapshot != snapshot))
    {
      record.outcome = QueryOutcome::STALE_RESULT;
      if (record.detail.empty()) {
        record.detail = "planner result belongs to a different snapshot";
      }
      result.records.push_back(std::move(record));
      result.status = DecisionStatus::SNAPSHOT_CHANGED;
      return result;
    }

    if (response.outcome == QueryOutcome::VALID_PATH) {
      if (!std::isfinite(response.refined_cost) || response.refined_cost < 0.0) {
        record.outcome = QueryOutcome::SERVICE_ERROR;
        record.detail = "VALID_PATH carried a non-finite or negative cost";
      } else {
        const double previous_lower = result.mixed_costs(selected.edge.source, selected.edge.target);
        if (response.refined_cost < previous_lower - config.epsilon) {
          result.lower_bound_still_valid = false;
        }
        result.mixed_costs(selected.edge.source, selected.edge.target) = response.refined_cost;
        result.verified_costs(selected.edge.source, selected.edge.target) = response.refined_cost;
      }
    } else if (response.outcome == QueryOutcome::EXPLICIT_UNREACHABLE) {
      result.mixed_costs(selected.edge.source, selected.edge.target) = kInfinity;
      result.verified_costs(selected.edge.source, selected.edge.target) = kInfinity;
    }
    result.records.push_back(std::move(record));
  }
}

const char * to_string(QueryOutcome outcome)
{
  switch (outcome) {
    case QueryOutcome::VALID_PATH: return "VALID_PATH";
    case QueryOutcome::EXPLICIT_UNREACHABLE: return "EXPLICIT_UNREACHABLE";
    case QueryOutcome::TIMEOUT: return "TIMEOUT";
    case QueryOutcome::SERVICE_ERROR: return "SERVICE_ERROR";
    case QueryOutcome::STALE_RESULT: return "STALE_RESULT";
  }
  return "UNKNOWN";
}

const char * to_string(DecisionStatus status)
{
  switch (status) {
    case DecisionStatus::CERTIFIED: return "CERTIFIED";
    case DecisionStatus::CERTIFIED_TIE: return "CERTIFIED_TIE";
    case DecisionStatus::QUERY_BUDGET_EXHAUSTED: return "QUERY_BUDGET_EXHAUSTED";
    case DecisionStatus::TIME_BUDGET_EXHAUSTED: return "TIME_BUDGET_EXHAUSTED";
    case DecisionStatus::NO_QUERY_CANDIDATE: return "NO_QUERY_CANDIDATE";
    case DecisionStatus::NO_EXACT_K_SEQUENCE: return "NO_EXACT_K_SEQUENCE";
    case DecisionStatus::LOWER_BOUND_NOT_GUARANTEED: return "LOWER_BOUND_NOT_GUARANTEED";
    case DecisionStatus::SNAPSHOT_CHANGED: return "SNAPSHOT_CHANGED";
  }
  return "UNKNOWN";
}

}  // namespace tag_ch2
