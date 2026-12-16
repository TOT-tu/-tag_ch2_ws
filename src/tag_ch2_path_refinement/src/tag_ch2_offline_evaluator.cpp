#include "tag_ch2_path_refinement/tag_ch2_offline_evaluator.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <random>
#include <set>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace tag_ch2
{
namespace
{
bool finite_nonnegative(double value) {return std::isfinite(value) && value >= 0.0;}

std::vector<Edge> sequence_edges(const std::vector<std::size_t> & sequence)
{
  std::vector<Edge> result;
  std::size_t source = 0U;
  for (const auto target : sequence) {
    result.push_back({source, target});
    source = target;
  }
  return result;
}

double sequence_cost(const CostMatrix & costs, const std::vector<std::size_t> & sequence)
{
  double result = 0.0;
  std::size_t source = 0U;
  for (const auto target : sequence) {
    const double value = costs(source, target);
    if (!finite_nonnegative(value)) {return kInfinity;}
    result += value;
    source = target;
  }
  return result;
}

void validate_problem(const OfflineProblem & problem)
{
  const auto m = problem.candidate_pool.candidates().size();
  if (m == 0U || problem.horizon == 0U || problem.horizon > m ||
    problem.heuristic_costs.candidate_count() != m ||
    problem.reference_costs.candidate_count() != m) {
    throw std::invalid_argument("invalid offline problem dimensions");
  }
  std::set<Edge> expected;
  for (std::size_t target = 1U; target <= m; ++target) {expected.insert({0U, target});}
  for (std::size_t source = 1U; source <= m; ++source) {
    for (std::size_t target = 1U; target <= m; ++target) {
      if (source != target) {expected.insert({source, target});}
    }
  }
  for (const auto & edge : expected) {
    if (!finite_nonnegative(problem.heuristic_costs(edge.source, edge.target))) {
      throw std::invalid_argument("offline problem has an invalid heuristic relation cost");
    }
  }
  CostMatrix derived(m);
  for (const auto & relation : problem.candidate_pool.relations()) {
    if (relation.target_node_id == 0U || relation.source_node_id == relation.target_node_id) {continue;}
    const auto target = std::find_if(problem.candidate_pool.candidates().begin(),
      problem.candidate_pool.candidates().end(), [&](const CandidatePoolEntry & entry) {
        return entry.candidate_id == relation.target_candidate.candidate_id;
      });
    if (target == problem.candidate_pool.candidates().end()) {continue;}
    derived(relation.source_node_id, relation.target_node_id) = transform_path_length(
      euclidean_distance(relation.source_position, relation.target_position),
      static_cast<double>(target->candidate.source.frontier_size),
      problem.candidate_pool.unified_cost());
  }
  for (const auto & edge : expected) {
    if (!approximately_equal(derived(edge.source, edge.target),
      problem.heuristic_costs(edge.source, edge.target), problem.tie_epsilon)) {
      throw std::invalid_argument(
              "strategy heuristic matrix does not match production freeze semantics");
    }
  }
}

void score_result(
  const OfflineProblem & problem, const OfflineReferenceAnswer & reference,
  OfflineRunResult & result)
{
  if (!result.selected_first || *result.selected_first == 0U ||
    *result.selected_first >= reference.fixed_first_costs.size()) {
    result.selection_status = "NO_VALID_DECISION";
    return;
  }
  const double chosen = reference.fixed_first_costs[*result.selected_first];
  if (!std::isfinite(chosen) || !std::isfinite(reference.optimal_cost)) {
    result.selection_status = "NO_VALID_DECISION";
    return;
  }
  result.selected_first_reference_cost = chosen;
  double loss = chosen - reference.optimal_cost;
  if (loss < 0.0 && std::abs(loss) <= problem.tie_epsilon) {loss = 0.0;}
  if (loss < 0.0) {throw std::runtime_error("negative decision loss exceeds tolerance");}
  result.decision_loss = loss;
  if (reference.optimal_cost > problem.tie_epsilon) {
    result.relative_decision_loss = loss / reference.optimal_cost;
  }
  result.first_target_consistent = std::find(
    reference.competition.tied_first_targets.begin(),
    reference.competition.tied_first_targets.end(), *result.selected_first) !=
    reference.competition.tied_first_targets.end();
  const double selected_sequence_cost = sequence_cost(problem.reference_costs, result.selected_sequence);
  if (std::isfinite(selected_sequence_cost)) {
    result.sequence_reference_cost = selected_sequence_cost;
  }
}

void score_with_reference(const OfflineProblem & problem, OfflineRunResult & result)
{
  const auto start = std::chrono::steady_clock::now();
  const auto reference = compute_offline_reference_answer(problem);
  result.reference_evaluation_time_ms += std::chrono::duration<double, std::milli>(
    std::chrono::steady_clock::now() - start).count();
  result.reference_fixed_first_costs = reference.fixed_first_costs;
  result.reference_optimal_first_targets = reference.competition.tied_first_targets;
  result.reference_optimal_cost = reference.optimal_cost;
  score_result(problem, reference, result);
}

std::vector<Edge> available_sequence_edges(
  const FirstTargetCompetition & competition, const std::set<Edge> & queried)
{
  auto edges = sequence_edges(competition.selected_sequence);
  edges.erase(std::remove_if(edges.begin(), edges.end(), [&](const Edge & edge) {
      return queried.count(edge) != 0U;
    }), edges.end());
  return edges;
}

bool sensitivity_less(const std::pair<Edge, EdgeSensitivity> & lhs,
  const std::pair<Edge, EdgeSensitivity> & rhs)
{
  const int lt = sensitivity_priority_tier(lhs.second.state);
  const int rt = sensitivity_priority_tier(rhs.second.state);
  if (lt != rt) {return lt < rt;}
  if (lhs.second.score != rhs.second.score) {return lhs.second.score > rhs.second.score;}
  return lhs.first < rhs.first;
}

std::vector<Edge> full_matrix_edges(std::size_t candidate_count)
{
  std::vector<Edge> edges;
  edges.reserve(candidate_count * candidate_count);
  for (std::size_t source = 0U; source <= candidate_count; ++source) {
    for (std::size_t target = 1U; target <= candidate_count; ++target) {
      if (source != target) {edges.push_back({source, target});}
    }
  }
  return edges;
}

std::vector<Point2d> physical_points(const StrategyVisibleInput & visible)
{
  const auto m = visible.candidate_pool.candidates().size();
  if (visible.points.size() == m + 1U) {return visible.points;}
  std::vector<Point2d> points(m + 1U);
  points[0] = visible.candidate_pool.robot_pose().position;
  for (const auto & entry : visible.candidate_pool.candidates()) {
    if (entry.candidate_id <= m) {
      points[entry.candidate_id] = entry.candidate.representative_position;
    }
  }
  return points;
}

CostMatrix physical_path_matrix(const StrategyVisibleInput & visible)
{
  const auto m = visible.candidate_pool.candidates().size();
  if (visible.physical_path_lengths_m &&
    visible.physical_path_lengths_m->candidate_count() == m) {
    return *visible.physical_path_lengths_m;
  }
  const auto points = physical_points(visible);
  CostMatrix result(m);
  for (std::size_t source = 0U; source <= m; ++source) {
    for (std::size_t target = 1U; target <= m; ++target) {
      if (source != target) {result(source, target) = euclidean_distance(points[source], points[target]);}
    }
  }
  return result;
}

struct FixedSequenceAnswer
{
  double cost{kInfinity};
  std::vector<std::size_t> sequence;
};

FixedSequenceAnswer solve_fixed_first_sequence(
  const CostMatrix & costs, std::size_t horizon, std::size_t first,
  double epsilon = kDefaultEpsilon)
{
  if (first == 0U || first >= costs.node_count() || horizon == 0U ||
    horizon > costs.candidate_count()) {
    return {};
  }
  using Key = std::tuple<std::uint64_t, std::size_t, std::size_t>;
  std::map<Key, FixedSequenceAnswer> memo;
  const auto solve = [&](auto && self, std::uint64_t mask, std::size_t current,
      std::size_t remaining) -> FixedSequenceAnswer {
      if (remaining == 0U) {return {0.0, {}};}
      const Key key{mask, current, remaining};
      const auto found = memo.find(key);
      if (found != memo.end()) {return found->second;}
      FixedSequenceAnswer best;
      for (std::size_t target = 1U; target < costs.node_count(); ++target) {
        const auto bit = std::uint64_t{1} << (target - 1U);
        if ((mask & bit) != 0U || !finite_nonnegative(costs(current, target))) {continue;}
        const auto suffix = self(self, mask | bit, target, remaining - 1U);
        if (!std::isfinite(suffix.cost)) {continue;}
        const double candidate_cost = costs(current, target) + suffix.cost;
        if (candidate_cost < best.cost - epsilon ||
          (std::abs(candidate_cost - best.cost) <= epsilon &&
          (best.sequence.empty() || target < best.sequence.front()))) {
          best.cost = candidate_cost;
          best.sequence.clear();
          best.sequence.push_back(target);
          best.sequence.insert(best.sequence.end(), suffix.sequence.begin(), suffix.sequence.end());
        }
      }
      memo.emplace(key, best);
      return best;
    };
  const auto suffix = solve(solve, std::uint64_t{1} << (first - 1U), first, horizon - 1U);
  if (!std::isfinite(suffix.cost)) {return {};}  // No exact-K continuation.
  FixedSequenceAnswer answer;
  answer.cost = costs(0U, first) + suffix.cost;
  answer.sequence.push_back(first);
  answer.sequence.insert(answer.sequence.end(), suffix.sequence.begin(), suffix.sequence.end());
  return answer;
}

OfflineRunResult run_full_matrix(
  const StrategyVisibleInput & visible, FixedReferenceDecisionOracle & oracle,
  const OfflineRunConfig & config)
{
  const auto wall_start = std::chrono::steady_clock::now();
  OfflineRunResult result;
  result.strategy = config.strategy;
  result.decision_mode = to_string(config.strategy);
  result.matrix_query_status = "PARTIAL_MATRIX";
  result.physical_distance_source = visible.physical_distance_source;
  const auto m = visible.candidate_pool.candidates().size();
  const auto expected_edges = full_matrix_edges(m);
  result.expected_relation_count = expected_edges.size();
  auto context = make_decision_context(
    9001U, visible.source_identity.decision_id, config.query_budget, config.dp_budget,
    0.0, visible.horizon, 0U, std::chrono::seconds(1), std::chrono::hours(1),
    SteadyTimePoint{});
  auto identity = visible.source_identity;
  identity.run_id = context.run_id;
  context.current_freeze_id = identity.freeze_id;
  context.last_frozen_source_identity = identity;
  context.used_freeze_ids.insert(identity.freeze_id);
  context.cycle_deadline = SteadyTimePoint{} + std::chrono::hours(1);
  FrozenDecisionContext frozen(identity, visible.horizon,
    visible.candidate_pool.unified_cost(), visible.heuristic_costs);
  std::set<Edge> queried;
  for (const auto & edge : expected_edges) {
    const auto admission = can_submit_query(context, frozen, edge, false, SteadyTimePoint{});
    if (admission != DecisionOperationStatus::ACCEPTED ||
      record_query_submitted(context, frozen, edge, false, SteadyTimePoint{}) !=
      DecisionOperationStatus::ACCEPTED) {
      result.stop_reason = admission == DecisionOperationStatus::BUDGET_EXHAUSTED ?
        "QUERY_BUDGET_EXHAUSTED" : "QUERY_REJECTED";
      break;
    }
    queried.insert(edge);
    const double before = frozen.C_work(edge.source, edge.target);
    const auto oracle_start = std::chrono::steady_clock::now();
    const auto response = oracle.submit_query(edge, identity, SteadyTimePoint{});
    result.oracle_replay_time_ms += std::chrono::duration<double, std::milli>(
      std::chrono::steady_clock::now() - oracle_start).count();
    if (!response.query_submitted || !response.query_finished || !response.contract_valid) {
      result.stop_reason = "QUERY_FAILURE";
      result.query_trace.push_back({result.query_trace.size(), edge, QuerySelectionPhase::PHASE2,
        before, kInfinity, before, "QUERY_FAILURE", AdmissionKind::NO_RESULT,
        frozen.matrix_revision, context.submitted_q});
      break;
    }
    if (response.trusted_explicit_unreachable()) {
      const auto applied = apply_trusted_explicit_unreachable(
        frozen, edge, identity, response.reason);
      if (applied != DecisionOperationStatus::ACCEPTED) {
        result.stop_reason = "ADMISSION_REJECTED";
        ++result.rejected_admissions;
        break;
      }
      ++result.no_valid_path_queries;
      ++result.resolved_relation_count;
      result.query_trace.push_back({result.query_trace.size(), edge, QuerySelectionPhase::PHASE2,
        before, kInfinity, frozen.C_work(edge.source, edge.target), "NO_VALID_PATH",
        AdmissionKind::NO_RESULT, frozen.matrix_revision, context.submitted_q});
      continue;
    }
    if (!response.admitted_cost) {
      result.stop_reason = "QUERY_FAILURE";
      result.query_trace.push_back({result.query_trace.size(), edge, QuerySelectionPhase::PHASE2,
        before, kInfinity, before, "QUERY_FAILURE", AdmissionKind::NO_RESULT,
        frozen.matrix_revision, context.submitted_q});
      break;
    }
    const auto applied = apply_admitted_cost(
      frozen, edge, AdmissionKind::B3_CURRENT, *response.admitted_cost,
      SteadyTimePoint{}, SteadyTimePoint{}, identity, std::chrono::hours(1));
    if (applied != DecisionOperationStatus::ACCEPTED) {
      result.stop_reason = "ADMISSION_REJECTED";
      ++result.rejected_admissions;
      break;
    }
    ++result.successful_admissions;
    ++result.resolved_relation_count;
    result.query_trace.push_back({result.query_trace.size(), edge, QuerySelectionPhase::PHASE2,
      before, *response.admitted_cost, frozen.C_work(edge.source, edge.target), "SUCCESS",
      AdmissionKind::B3_CURRENT, frozen.matrix_revision, context.submitted_q});
  }
  result.queries_used = context.submitted_q;
  result.unique_queried_relations = queried.size();
  result.phase2_queries = result.queries_used;
  if (result.resolved_relation_count != result.expected_relation_count) {
    result.fallback_reason = "PARTIAL_MATRIX_NO_ESTIMATE";
    result.selection_status = "NO_VALID_DECISION";
    if (result.stop_reason.empty()) {result.stop_reason = "PARTIAL_MATRIX";}
  } else {
    result.matrix_query_status = "FULL_MATRIX_RESOLVED";
    DpBudgetExecutor executor(context);
    const auto dp_start = std::chrono::steady_clock::now();
    const auto dp = executor.solve_first_target(frozen, true, SteadyTimePoint{});
    result.dp_compute_time_ms = std::chrono::duration<double, std::milli>(
      std::chrono::steady_clock::now() - dp_start).count();
    result.baseline_dp_count = context.baseline_dp_count;
    result.baseline_dp_compute_count = context.baseline_dp_count;
    result.working_dp_compute_count = context.working_dp_compute_count;
    result.additional_dp_budget_units = context.dp_solver_count;
    result.dp_measurement_call_count = context.baseline_dp_count +
      context.working_dp_compute_count + context.first_target_cache_hit_count;
    if (!dp.competition || !dp.competition->has_exact_k_sequence) {
      result.stop_reason = dp.status == DpExecutionStatus::DP_BUDGET_EXHAUSTED ?
        "DP_BUDGET_EXHAUSTED" : "NO_EXACT_K_SEQUENCE";
      result.selection_status = "NO_VALID_DECISION";
    } else {
      std::vector<double> fixed(m + 1U, kInfinity);
      for (std::size_t first = 1U; first <= m; ++first) {
        fixed[first] = compute_fixed_first_cost_forward(frozen.C_work, visible.horizon, first);
      }
      const auto points = physical_points(visible);
      const auto paths = physical_path_matrix(visible);
      FirstGoalFusionMode fusion = FirstGoalFusionMode::DP_ONLY;
      if (config.strategy == OfflineStrategy::FULL_MATRIX_DA_V1) {
        fusion = FirstGoalFusionMode::DISTANCE_ADVANTAGE;
      } else if (config.strategy == OfflineStrategy::FULL_MATRIX_DIRECTION_V1) {
        fusion = FirstGoalFusionMode::DIRECTION_ONLY;
      } else if (config.strategy == OfflineStrategy::FULL_MATRIX_DA_DIRECTION_V1) {
        fusion = FirstGoalFusionMode::DISTANCE_AND_DIRECTION;
      }
      const auto evaluation = evaluate_distance_orientation(
        frozen.C_work, paths, points, fixed, visible.motion_heading_rad,
        visible.motion_heading_valid, {}, DistanceReferenceMode::FRONTIER_PROXY, fusion,
        {}, visible.physical_distance_source);
      result.first_goal_scores = evaluation.candidates;
      if (evaluation.feasible) {
        result.selected_first = evaluation.selected_first;
        const auto selected = solve_fixed_first_sequence(
          frozen.C_work, visible.horizon, evaluation.selected_first);
        result.selected_sequence = selected.sequence;
        result.selection_status = "SELECTED";
        result.selection_basis = to_string(fusion);
        for (const auto & score : evaluation.candidates) {
          if (score.first == evaluation.selected_first) {
            result.selected_distance_advantage_m = score.distance_advantage_m;
            result.selected_direction_cos = score.direction_cos;
            result.selected_combined_score = score.combined_score;
            break;
          }
        }
      } else {
        result.selection_status = "NO_VALID_DECISION";
        result.stop_reason = "NO_EXACT_K_SEQUENCE";
      }
      const auto reference = compute_first_target_competition(
        frozen.C_work, visible.horizon);
      result.full_matrix_dp_matches_reference = reference.has_exact_k_sequence &&
        reference.selected_first == dp.competition->selected_first;
      result.stop_reason = result.stop_reason.empty() ? "COMPLETED" : result.stop_reason;
    }
  }
  result.baseline_dp_compute_time_ms = std::chrono::duration<double, std::milli>(
    context.baseline_dp_compute_duration).count();
  result.working_dp_compute_time_ms = std::chrono::duration<double, std::milli>(
    context.working_dp_compute_duration).count();
  result.strategy_total_wall_time_ms = std::chrono::duration<double, std::milli>(
    std::chrono::steady_clock::now() - wall_start).count();
  result.oracle_measurement_call_count = oracle.query_measurement_count();
  result.strategy_non_dp_non_oracle_time_ms = result.strategy_total_wall_time_ms -
    result.dp_compute_time_ms - result.oracle_replay_time_ms;
  result.process_end_to_end_time_ms = result.strategy_total_wall_time_ms;
  return result;
}

OfflineRunResult run_manual(
  const StrategyVisibleInput & visible, FixedReferenceDecisionOracle & oracle,
  const OfflineRunConfig & config)
{
  const auto wall_start = std::chrono::steady_clock::now();
  OfflineRunResult result;
  result.strategy = config.strategy;
  result.decision_mode = to_string(config.strategy);
  auto context = make_decision_context(
    9001U, 1U, config.query_budget, config.dp_budget, 0.0, visible.horizon, 0U,
    std::chrono::seconds(1), std::chrono::hours(1), SteadyTimePoint{});
  auto identity = visible.source_identity;
  identity.run_id = context.run_id;
  identity.decision_id = context.decision_id;
  context.current_freeze_id = identity.freeze_id;
  context.last_frozen_source_identity = identity;
  context.used_freeze_ids.insert(identity.freeze_id);
  context.cycle_deadline = SteadyTimePoint{} + std::chrono::hours(1);
  FrozenDecisionContext frozen(identity, visible.horizon,
    visible.candidate_pool.unified_cost(), visible.heuristic_costs);
  DpBudgetExecutor executor(context);
  std::set<Edge> queried;
  double dp_elapsed_ms = 0.0;
  std::mt19937_64 generator(config.random_seed);
  const auto baseline_start = std::chrono::steady_clock::now();
  const auto baseline = executor.solve_first_target(frozen, false, SteadyTimePoint{});
  dp_elapsed_ms += std::chrono::duration<double, std::milli>(
    std::chrono::steady_clock::now() - baseline_start).count();
  if (!baseline.competition || !baseline.competition->has_exact_k_sequence) {
    result.stop_reason = "NO_EXACT_K_SEQUENCE";
    result.baseline_dp_count = context.baseline_dp_count;
    result.baseline_dp_compute_count = context.baseline_dp_count;
    result.baseline_dp_compute_time_ms = std::chrono::duration<double, std::milli>(
      context.baseline_dp_compute_duration).count();
    result.dp_compute_time_ms = result.baseline_dp_compute_time_ms;
    result.dp_measurement_call_count = result.baseline_dp_compute_count;
    result.strategy_total_wall_time_ms = std::chrono::duration<double, std::milli>(
      std::chrono::steady_clock::now() - wall_start).count();
    result.strategy_non_dp_non_oracle_time_ms =
      result.strategy_total_wall_time_ms - result.dp_compute_time_ms;
    result.process_end_to_end_time_ms = result.strategy_total_wall_time_ms;
    return result;
  }
  if (config.strategy == OfflineStrategy::HEURISTIC_DP || config.query_budget == 0U) {
    result.selected_first = baseline.competition->selected_first;
    result.selected_sequence = baseline.competition->selected_sequence;
    result.selection_status = "SELECTED";
    result.stop_reason = config.query_budget == 0U ? "QUERY_BUDGET_EXHAUSTED" : "COMPLETED";
    result.baseline_dp_count = context.baseline_dp_count;
    result.baseline_dp_compute_count = context.baseline_dp_count;
    result.baseline_dp_compute_time_ms = std::chrono::duration<double, std::milli>(
      context.baseline_dp_compute_duration).count();
    result.dp_compute_time_ms = result.baseline_dp_compute_time_ms;
    result.dp_measurement_call_count = result.baseline_dp_compute_count;
    result.strategy_total_wall_time_ms = std::chrono::duration<double, std::milli>(
      std::chrono::steady_clock::now() - wall_start).count();
    result.strategy_non_dp_non_oracle_time_ms =
      result.strategy_total_wall_time_ms - result.dp_compute_time_ms;
    result.process_end_to_end_time_ms = result.strategy_total_wall_time_ms;
    return result;
  }

  while (context.submitted_q < context.B_q) {
    // Every refinement query must leave one additional DP unit available for
    // the post-admission working-matrix optimization.
    if (context.dp_solver_count >= context.B_dp) {
      result.stop_reason = "DP_BUDGET_RESERVED_FOR_REOPTIMIZATION";
      break;
    }
    const bool working = frozen.matrix_revision != 0U;
    const auto current_start = std::chrono::steady_clock::now();
    const auto current = executor.solve_first_target(frozen, working, SteadyTimePoint{});
    dp_elapsed_ms += std::chrono::duration<double, std::milli>(
      std::chrono::steady_clock::now() - current_start).count();
    if (current.status == DpExecutionStatus::CACHE_HIT) {++result.dp_cache_hit_count;}
    if (current.status == DpExecutionStatus::DP_BUDGET_EXHAUSTED) {
      result.stop_reason = "DP_BUDGET_EXHAUSTED";
      break;
    }
    if (!current.competition || !current.competition->has_exact_k_sequence) {
      result.stop_reason = "NO_EXACT_K_SEQUENCE";
      break;
    }
    // The current working-matrix solve may itself consume the last extra DP
    // unit.  Re-check after that solve and before recording/submitting a new
    // query; otherwise Bq=2,Bdp=1 could submit a second query with no budget
    // left for its post-admission re-optimization.
    if (context.dp_solver_count + 1U > context.B_dp) {
      result.stop_reason = "DP_BUDGET_RESERVED_FOR_REOPTIMIZATION";
      break;
    }
    auto candidates = available_sequence_edges(*current.competition, queried);
    if (candidates.empty()) {result.stop_reason = "NO_QUERY_CANDIDATE"; break;}
    Edge chosen{};
    if (config.strategy == OfflineStrategy::RANDOM) {
      auto random_candidates = candidates;
      std::sort(random_candidates.begin(), random_candidates.end());
      std::uniform_int_distribution<std::size_t> distribution(0U, random_candidates.size() - 1U);
      chosen = random_candidates[distribution(generator)];
    } else if (config.strategy == OfflineStrategy::RISK_ONLY) {
      bool all_risk_valid = true;
      for (const auto & edge : candidates) {
        const auto risk = visible.risks.find(edge);
        if (risk == visible.risks.end() || !finite_nonnegative(risk->second) ||
          risk->second > 1.0) {
          all_risk_valid = false;
          break;
        }
      }
      if (!all_risk_valid) {
        result.risk_valid = false;
        result.risk_mode_downgraded = true;
        result.fallback_reason = "MISSING_RISK_FALLBACK";
        result.selection_basis = "DETERMINISTIC_MISSING_RISK_FALLBACK";
        chosen = candidates.front();
      } else {
        chosen = *std::max_element(candidates.begin(), candidates.end(), [&](const Edge & lhs, const Edge & rhs) {
            const double l = visible.risks.at(lhs), r = visible.risks.at(rhs);
            if (l != r) {return l < r;}
            return rhs < lhs;
          });
      }
    } else {
      std::vector<std::pair<Edge, EdgeSensitivity>> evaluated;
      const auto remaining = context.B_dp > context.dp_solver_count ?
        context.B_dp - context.dp_solver_count : 0U;
      const std::size_t evaluation_limit = remaining > 1U ? remaining - 1U : 0U;
      for (const auto & edge : candidates) {
        if (evaluated.size() >= evaluation_limit) {break;}
        const auto sensitivity_start = std::chrono::steady_clock::now();
        const auto sensitivity = executor.evaluate_edge_sensitivity(frozen, edge, SteadyTimePoint{});
        dp_elapsed_ms += std::chrono::duration<double, std::milli>(
          std::chrono::steady_clock::now() - sensitivity_start).count();
        if (sensitivity.status == DpExecutionStatus::CACHE_HIT) {++result.dp_cache_hit_count;}
        if (sensitivity.sensitivity) {
          evaluated.emplace_back(edge, *sensitivity.sensitivity);
          ++result.sensitivity_evaluation_count;
        }
      }
      if (evaluated.empty()) {
        // Match the production selector's bounded fallback: when no new
        // sensitivity result is affordable, retain sequence order and use the
        // first legal unqueried relation, provided one re-optimization unit is
        // still reserved.
        if (context.dp_solver_count + 1U > context.B_dp) {
          result.stop_reason = "DP_BUDGET_EXHAUSTED";
          break;
        }
        result.selection_basis = "DETERMINISTIC_BUDGET_FALLBACK";
        chosen = candidates.front();
      } else {
        std::sort(evaluated.begin(), evaluated.end(), sensitivity_less);
        chosen = evaluated.front().first;
      }
    }
    if (queried.count(chosen) != 0U ||
      record_query_submitted(context, frozen, chosen, false, SteadyTimePoint{}) !=
      DecisionOperationStatus::ACCEPTED) {
      result.stop_reason = "QUERY_REJECTED";
      break;
    }
    queried.insert(chosen);
    const double before = frozen.C_work(chosen.source, chosen.target);
    const auto oracle_start = std::chrono::steady_clock::now();
    const auto response = oracle.submit_query(chosen, identity, SteadyTimePoint{});
    result.oracle_replay_time_ms += std::chrono::duration<double, std::milli>(
      std::chrono::steady_clock::now() - oracle_start).count();
    if (!response.query_submitted || !response.query_finished) {
      result.stop_reason = "QUERY_REJECTED";
      break;
    }
    if (!response.admitted_cost) {
      ++result.no_valid_path_queries;
      result.query_trace.push_back({result.query_trace.size(), chosen, QuerySelectionPhase::PHASE2,
        before, kInfinity, before, "NO_VALID_PATH", AdmissionKind::NO_RESULT,
        frozen.matrix_revision, context.submitted_q});
      continue;
    }
    const double returned = *response.admitted_cost;
    const auto admission = apply_admitted_cost(
      frozen, chosen, AdmissionKind::ONLINE_ESTIMATE, returned, SteadyTimePoint{},
      SteadyTimePoint{}, identity, std::chrono::hours(1));
    if (admission != DecisionOperationStatus::ACCEPTED) {
      ++result.rejected_admissions;
      result.stop_reason = "ADMISSION_REJECTED";
      break;
    }
    ++result.successful_admissions;
    result.query_trace.push_back({result.query_trace.size(), chosen,
      QuerySelectionPhase::PHASE2, before, returned,
      frozen.C_work(chosen.source, chosen.target), "SUCCESS", AdmissionKind::ONLINE_ESTIMATE,
      frozen.matrix_revision, context.submitted_q});
  }
  if (result.stop_reason.empty()) {
    result.stop_reason = context.submitted_q >= context.B_q ?
      "QUERY_BUDGET_EXHAUSTED" : "COMPLETED";
  }
  const auto final_start = std::chrono::steady_clock::now();
  const auto final_dp = executor.solve_first_target(frozen, frozen.matrix_revision != 0U, SteadyTimePoint{});
  dp_elapsed_ms += std::chrono::duration<double, std::milli>(
    std::chrono::steady_clock::now() - final_start).count();
  if (final_dp.status == DpExecutionStatus::CACHE_HIT) {++result.dp_cache_hit_count;}
  auto final = final_dp.competition ? final_dp.competition : baseline.competition;
  if (final && final->has_exact_k_sequence) {
    result.selected_first = final->selected_first;
    result.selected_sequence = final->selected_sequence;
    result.selection_status = "SELECTED";
  } else {
    result.selection_status = "NO_VALID_DECISION";
  }
  result.queries_used = context.submitted_q;
  result.unique_queried_relations = queried.size();
  result.phase2_queries = context.submitted_q;
  result.baseline_dp_count = context.baseline_dp_count;
  result.baseline_dp_compute_count = context.baseline_dp_count;
  result.working_dp_compute_count = context.working_dp_compute_count;
  result.sensitivity_evaluation_count = context.sensitivity_compute_count +
    context.sensitivity_cache_hit_count;
  result.sensitivity_compute_count = context.sensitivity_compute_count;
  result.sensitivity_cache_hit_count = context.sensitivity_cache_hit_count;
  result.first_target_cache_hit_count = context.first_target_cache_hit_count;
  result.additional_dp_budget_units = context.dp_solver_count;
  result.baseline_dp_compute_time_ms = std::chrono::duration<double, std::milli>(
    context.baseline_dp_compute_duration).count();
  result.working_dp_compute_time_ms = std::chrono::duration<double, std::milli>(
    context.working_dp_compute_duration).count();
  result.sensitivity_compute_time_ms = std::chrono::duration<double, std::milli>(
    context.sensitivity_compute_duration).count();
  result.dp_compute_time_ms = result.baseline_dp_compute_time_ms +
    result.working_dp_compute_time_ms + result.sensitivity_compute_time_ms;
  result.dp_measurement_call_count = result.baseline_dp_compute_count +
    result.working_dp_compute_count + result.sensitivity_evaluation_count +
    result.first_target_cache_hit_count;
  result.reference_evaluation_time_ms = 0.0;
  result.strategy_total_wall_time_ms = std::chrono::duration<double, std::milli>(
    std::chrono::steady_clock::now() - wall_start).count();
  result.oracle_replay_time_ms = oracle.query_time_ms();
  result.oracle_measurement_call_count = oracle.query_measurement_count();
  result.strategy_non_dp_non_oracle_time_ms = result.strategy_total_wall_time_ms -
    result.dp_compute_time_ms - result.oracle_replay_time_ms;
  result.process_end_to_end_time_ms = result.strategy_total_wall_time_ms +
    result.reference_evaluation_time_ms;
  return result;
}

OfflineRunResult run_production(
  const StrategyVisibleInput & visible, FixedReferenceDecisionOracle & oracle,
  const OfflineRunConfig & config)
{
  const auto wall_start = std::chrono::steady_clock::now();
  DecisionCycleConfig cycle;
  cycle.query_budget = config.query_budget;
  cycle.dp_budget = config.dp_budget;
  cycle.phase1_alpha = config.strategy == OfflineStrategy::ONE_STAGE_ADAPTIVE ?
    0.0 : config.phase1_alpha;
  if (config.strategy == OfflineStrategy::PAPER_LAYERED_OURS_V2) {
    cycle.phase1_alpha = 0.0;
    cycle.query_selection_policy = QuerySelectionPolicy::PAPER_LAYERED_OURS_V2;
  }
  cycle.horizon = visible.horizon;
  cycle.max_refreezes = 0U;
  cycle.prepare_duration = std::chrono::seconds(1);
  cycle.cycle_duration = std::chrono::hours(1);
  cycle.cost_max_age = std::chrono::hours(1);
  const auto production = run_decision_cycle(oracle, cycle, visible.source_identity.decision_id);
  OfflineRunResult result;
  result.strategy = config.strategy;
  result.decision_mode = config.strategy == OfflineStrategy::PAPER_LAYERED_OURS_V2 ?
    to_string(config.strategy) : to_string(production.decision_mode);
  result.selection_basis = to_string(production.selection_basis);
  std::size_t selection_index = 0U;
  for (const auto & trace : production.selection_trace) {
    if (result.selection_basis == "NONE") {result.selection_basis = to_string(trace.basis);}
    result.sensitivity_partial = result.sensitivity_partial || trace.sensitivity_partial;
    bool current_candidates_risk_valid = true;
    if (trace.risk_score) {
      current_candidates_risk_valid = current_candidates_risk_valid &&
        std::isfinite(*trace.risk_score);
    }
    OfflineSelectionTrace projected;
    projected.selection_index = selection_index++;
    projected.phase = to_string(trace.phase);
    projected.mode = to_string(trace.mode);
    projected.selection_basis = to_string(trace.basis);
    projected.sensitivity_state = trace.sensitivity_state ?
      to_string(*trace.sensitivity_state) : "NOT_COMPUTED";
    projected.sensitivity_score = trace.sensitivity_score;
    projected.critical_delta = trace.critical_delta;
    projected.sensitivity_partial = trace.sensitivity_partial;
    projected.matrix_revision = trace.matrix_revision_before;
    if (trace.selected_edge) {projected.selected_edge = trace.selected_edge;}
    for (const auto & candidate : trace.phase2_candidates) {
      projected.candidate_relations.push_back(candidate.edge);
      if (!candidate.risk_valid) {
        current_candidates_risk_valid = false;
        projected.missing_or_invalid_risk_relations.push_back(candidate.edge);
      }
    }
    result.risk_valid = result.risk_valid && current_candidates_risk_valid;
    result.risk_mode_downgraded = result.risk_mode_downgraded ||
      (!current_candidates_risk_valid && trace.mode == QuerySelectionMode::SENSITIVITY_ONLY);
    result.selection_trace.push_back(std::move(projected));
  }
  result.selected_first = production.selected_first;
  result.selected_sequence = production.selected_sequence;
  result.queries_used = production.submitted_q;
  result.phase1_queries = production.phase1_used;
  result.phase2_queries = production.submitted_q - production.phase1_used;
  result.baseline_dp_count = production.baseline_dp_count;
  result.additional_dp_budget_units = production.dp_solver_count;
  result.baseline_dp_compute_count = production.baseline_dp_count;
  result.working_dp_compute_count = production.working_dp_compute_count;
  result.sensitivity_evaluation_count = production.sensitivity_compute_count +
    production.sensitivity_cache_hit_count;
  result.sensitivity_compute_count = production.sensitivity_compute_count;
  result.sensitivity_cache_hit_count = production.sensitivity_cache_hit_count;
  result.first_target_cache_hit_count = production.first_target_cache_hit_count;
  result.baseline_dp_compute_time_ms = std::chrono::duration<double, std::milli>(
    production.baseline_dp_compute_duration).count();
  result.working_dp_compute_time_ms = std::chrono::duration<double, std::milli>(
    production.working_dp_compute_duration).count();
  result.sensitivity_compute_time_ms = std::chrono::duration<double, std::milli>(
    production.sensitivity_compute_duration).count();
  result.dp_compute_time_ms = result.baseline_dp_compute_time_ms +
    result.working_dp_compute_time_ms + result.sensitivity_compute_time_ms;
  result.dp_measurement_call_count = result.baseline_dp_compute_count +
    result.working_dp_compute_count + result.sensitivity_evaluation_count +
    result.first_target_cache_hit_count;
  result.strategy_total_wall_time_ms = std::chrono::duration<double, std::milli>(
    std::chrono::steady_clock::now() - wall_start).count();
  result.oracle_replay_time_ms = oracle.query_time_ms();
  result.oracle_measurement_call_count = oracle.query_measurement_count();
  result.strategy_non_dp_non_oracle_time_ms = result.strategy_total_wall_time_ms -
    result.dp_compute_time_ms - result.oracle_replay_time_ms;
  result.process_end_to_end_time_ms = result.strategy_total_wall_time_ms;
  result.selection_status = to_string(production.selection_status);
  result.stop_reason = to_string(production.stop_reason);
  std::set<Edge> unique;
  for (const auto & trace : production.query_trace) {
    if (!trace.submitted) {++result.rejected_admissions; continue;}
    if (!trace.cost_after) {
      ++result.no_valid_path_queries;
      result.query_trace.push_back({result.query_trace.size(), trace.edge, trace.phase,
        trace.cost_before, kInfinity, trace.cost_before, "NO_VALID_PATH", AdmissionKind::NO_RESULT,
        trace.matrix_revision, result.query_trace.size() + 1U});
      unique.insert(trace.edge);
      continue;
    }
    unique.insert(trace.edge);
    ++result.successful_admissions;
    result.query_trace.push_back({result.query_trace.size(), trace.edge, trace.phase,
      trace.cost_before, *trace.cost_after, *trace.cost_after, "SUCCESS", trace.admission_kind,
      trace.matrix_revision, result.query_trace.size() + 1U});
  }
  result.unique_queried_relations = unique.size();
  result.strategy_total_wall_time_ms = std::chrono::duration<double, std::milli>(
    std::chrono::steady_clock::now() - wall_start).count();
  result.strategy_non_dp_non_oracle_time_ms = result.strategy_total_wall_time_ms -
    result.dp_compute_time_ms - result.oracle_replay_time_ms;
  result.process_end_to_end_time_ms = result.strategy_total_wall_time_ms;
  return result;
}
}  // namespace

FixedReferenceDecisionOracle::FixedReferenceDecisionOracle(
  DecisionFreezeInput freeze, CostMatrix reference_costs,
  std::map<Edge, double> risks, SteadyTimePoint start, std::size_t query_budget)
: now_(start), freeze_(std::move(freeze)), reference_costs_(std::move(reference_costs)),
  risks_(std::move(risks)), query_budget_(query_budget)
{
  identity_ = freeze_->source_identity;
}

std::optional<DecisionFreezeInput> FixedReferenceDecisionOracle::acquire_initial_freeze()
{
  auto value = freeze_;
  freeze_.reset();
  return value;
}

RefreezeAcquireResult FixedReferenceDecisionOracle::acquire_refreeze(
  const FrozenSourceIdentity &, SteadyTimePoint)
{
  return {RefreezeAcquireStatus::MAX_REFREEZES_REACHED, std::nullopt,
    "offline fixed problem does not refreeze"};
}

RefreezeActivationResult FixedReferenceDecisionOracle::activate_refreeze(
  const FrozenSourceIdentity &, SteadyTimePoint)
{
  return {RefreezeActivationStatus::NO_PENDING_FREEZE, "offline fixed problem"};
}

OracleCurrencyObservation FixedReferenceDecisionOracle::observe_currency(
  const FrozenSourceIdentity &, SteadyTimePoint) {return {};}

std::map<Edge, RiskEligibility> FixedReferenceDecisionOracle::observe_risks(
  const FrozenSourceIdentity & identity, SteadyTimePoint at)
{
  std::map<Edge, RiskEligibility> result;
  for (const auto & item : risks_) {
    result.emplace(item.first, RiskEligibility{RiskEligibilityStatus::VALID, item.second,
      identity, at, std::chrono::hours(2)});
  }
  return result;
}

OracleQueryResponse FixedReferenceDecisionOracle::submit_query(
  const Edge & edge, const FrozenSourceIdentity & identity, SteadyTimePoint at)
{
  const auto measure_start = std::chrono::steady_clock::now();
  const auto finish_measurement = [&]() {
      oracle_query_time_ms_ += std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - measure_start).count();
      ++oracle_query_measurement_count_;
    };
  OracleQueryResponse response;
  if (!same_frozen_source_identity(identity, identity_) ||
    requested_edges_.size() >= query_budget_ ||
    std::find(requested_edges_.begin(), requested_edges_.end(), edge) != requested_edges_.end() ||
    edge.source > reference_costs_.candidate_count() ||
    edge.target > reference_costs_.candidate_count() || edge.target == 0U ||
    edge.source == edge.target) {
    response.reason = "offline reference edge rejected";
    finish_measurement();
    return response;
  }
  requested_edges_.push_back(edge);
  response.state = OracleQueryState::COMPLETED;
  response.query_submitted = true;
  response.query_finished = true;
  response.source_identity = identity;
  response.verified_edge = edge;
  response.verified_session_id = identity.candidate_session_id;
  response.verified_batch_id = identity.candidate_batch_id;
  response.verified_frame_id = "map";
  response.verified_epoch = identity.map_epoch;
  response.identity_verified = true;
  response.contract_valid = true;
  if (finite_nonnegative(reference_costs_(edge.source, edge.target))) {
    response.original_b3_status = OracleB3Status::SUCCESS;
    // Internal compatibility with the production admission contract.  The CLI
    // and artifacts label this source OFFLINE_REFERENCE_REPLAY, never real B3
    // evidence.
    response.admission_kind = AdmissionKind::B3_CURRENT;
    response.admitted_cost = reference_costs_(edge.source, edge.target);
    response.reason = "OFFLINE_REFERENCE_REPLAY";
  } else {
    response.original_b3_status = OracleB3Status::FAILURE;
    response.admission_kind = AdmissionKind::NO_RESULT;
    response.failure_kind = OracleFailureKind::TRUSTED_EXPLICIT_UNREACHABLE;
    response.reason = "NO_VALID_PATH";
  }
  response.source_identity = identity;
  response.submitted_at = at;
  response.completed_at = at + std::chrono::microseconds(1);
  now_ = response.completed_at;
  finish_measurement();
  return response;
}

OfflineReferenceAnswer compute_offline_reference_answer(const OfflineProblem & problem)
{
  validate_problem(problem);
  OfflineReferenceAnswer answer;
  answer.competition = compute_first_target_competition(
    problem.reference_costs, problem.horizon, problem.tie_epsilon);
  answer.fixed_first_costs.assign(problem.reference_costs.node_count(), kInfinity);
  double numeric_optimum = kInfinity;
  for (std::size_t first = 1U; first < problem.reference_costs.node_count(); ++first) {
    answer.fixed_first_costs[first] = compute_fixed_first_cost_forward(
      problem.reference_costs, problem.horizon, first);
    numeric_optimum = std::min(numeric_optimum, answer.fixed_first_costs[first]);
  }
  if (answer.competition.has_exact_k_sequence) {
    answer.optimal_cost = numeric_optimum;
    answer.competition.tied_first_targets.clear();
    for (std::size_t first = 1U; first < answer.fixed_first_costs.size(); ++first) {
      if (std::isfinite(answer.fixed_first_costs[first]) &&
        answer.fixed_first_costs[first] - answer.optimal_cost <= problem.tie_epsilon) {
        answer.competition.tied_first_targets.push_back(first);
      }
    }
  }
  return answer;
}

OfflineRunResult run_offline_strategy(
  const OfflineProblem & problem, const OfflineRunConfig & config)
{
  validate_problem(problem);
  if (config.strategy == OfflineStrategy::FULL_QUERY_REFERENCE) {
    const auto reference_started = std::chrono::steady_clock::now();
    const auto answer = compute_offline_reference_answer(problem);
    OfflineRunResult result;
    result.strategy = config.strategy;
    if (answer.competition.has_exact_k_sequence) {
      result.selected_first = answer.competition.selected_first;
      result.selected_sequence = answer.competition.selected_sequence;
      result.selection_status = "REFERENCE_SELECTED";
      result.stop_reason = "COMPLETED";
    }
    result.reference_fixed_first_costs = answer.fixed_first_costs;
    result.reference_optimal_first_targets = answer.competition.tied_first_targets;
    result.reference_optimal_cost = answer.optimal_cost;
    result.reference_evaluation_time_ms = std::chrono::duration<double, std::milli>(
      std::chrono::steady_clock::now() - reference_started).count();
    result.process_end_to_end_time_ms = result.reference_evaluation_time_ms;
    score_result(problem, answer, result);
    return result;
  }
  if (config.strategy == OfflineStrategy::ONE_STAGE_ADAPTIVE ||
    config.strategy == OfflineStrategy::TWO_STAGE_OURS ||
    config.strategy == OfflineStrategy::PAPER_LAYERED_OURS_V2) {
    StrategyVisibleInput visible{
      problem.candidate_pool, problem.source_identity, problem.heuristic_costs,
      problem.risks, problem.horizon, problem.physical_path_lengths_m, problem.points,
      problem.motion_heading_rad, problem.motion_heading_valid,
      problem.physical_distance_source};
    FixedReferenceDecisionOracle oracle(
      {problem.source_identity, problem.candidate_pool}, problem.reference_costs,
      problem.risks, SteadyTimePoint{}, config.query_budget);
    auto result = run_production(visible, oracle, config);
    score_with_reference(problem, result);
    result.process_end_to_end_time_ms = result.strategy_total_wall_time_ms +
      result.reference_evaluation_time_ms;
    return result;
  }
  if (config.strategy == OfflineStrategy::FULL_MATRIX_QUERY_V1 ||
    config.strategy == OfflineStrategy::FULL_MATRIX_DA_V1 ||
    config.strategy == OfflineStrategy::FULL_MATRIX_DIRECTION_V1 ||
    config.strategy == OfflineStrategy::FULL_MATRIX_DA_DIRECTION_V1) {
    StrategyVisibleInput visible{
      problem.candidate_pool, problem.source_identity, problem.heuristic_costs,
      problem.risks, problem.horizon, problem.physical_path_lengths_m, problem.points,
      problem.motion_heading_rad, problem.motion_heading_valid,
      problem.physical_distance_source};
    FixedReferenceDecisionOracle oracle(
      {problem.source_identity, problem.candidate_pool}, problem.reference_costs,
      problem.risks, SteadyTimePoint{}, config.query_budget);
    auto result = run_full_matrix(visible, oracle, config);
    score_with_reference(problem, result);
    result.process_end_to_end_time_ms = result.strategy_total_wall_time_ms +
      result.reference_evaluation_time_ms;
    return result;
  }
  StrategyVisibleInput visible{
    problem.candidate_pool, problem.source_identity, problem.heuristic_costs,
    problem.risks, problem.horizon, problem.physical_path_lengths_m, problem.points,
    problem.motion_heading_rad, problem.motion_heading_valid,
    problem.physical_distance_source};
  FixedReferenceDecisionOracle oracle(
    {problem.source_identity, problem.candidate_pool}, problem.reference_costs,
    problem.risks, SteadyTimePoint{}, config.query_budget);
  auto result = run_manual(visible, oracle, config);
  score_with_reference(problem, result);
  result.oracle_replay_time_ms = oracle.query_time_ms();
  result.oracle_measurement_call_count = oracle.query_measurement_count();
  result.process_end_to_end_time_ms = result.strategy_total_wall_time_ms +
    result.reference_evaluation_time_ms;
  return result;
}

const char * to_string(OfflineStrategy strategy) noexcept
{
  switch (strategy) {
    case OfflineStrategy::HEURISTIC_DP: return "HEURISTIC_DP";
    case OfflineStrategy::RANDOM: return "RANDOM";
    case OfflineStrategy::RISK_ONLY: return "RISK_ONLY";
    case OfflineStrategy::SENSITIVITY_ONLY: return "SENSITIVITY_ONLY";
    case OfflineStrategy::ONE_STAGE_ADAPTIVE: return "ONE_STAGE_ADAPTIVE";
    case OfflineStrategy::TWO_STAGE_OURS: return "TWO_STAGE_OURS";
    case OfflineStrategy::PAPER_LAYERED_OURS_V2: return "PAPER_LAYERED_OURS_V2";
    case OfflineStrategy::FULL_MATRIX_QUERY_V1: return "FULL_MATRIX_QUERY_V1";
    case OfflineStrategy::FULL_MATRIX_DA_V1: return "FULL_MATRIX_DA_V1";
    case OfflineStrategy::FULL_MATRIX_DIRECTION_V1: return "FULL_MATRIX_DIRECTION_V1";
    case OfflineStrategy::FULL_MATRIX_DA_DIRECTION_V1: return "FULL_MATRIX_DA_DIRECTION_V1";
    case OfflineStrategy::FULL_QUERY_REFERENCE: return "FULL_QUERY_REFERENCE";
  }
  return "UNKNOWN";
}

}  // namespace tag_ch2
