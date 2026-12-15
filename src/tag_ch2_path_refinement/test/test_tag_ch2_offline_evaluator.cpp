#include "tag_ch2_path_refinement/tag_ch2_offline_evaluator.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <functional>
#include <iostream>
#include <set>

using namespace tag_ch2;

namespace
{
CandidatePoolSnapshot pool()
{
  CandidatePoolBuildRequest r;
  r.candidate_pool_snapshot_id = 1U;
  r.map_geometry = {100U, 100U, 1.0, {-20.0, -20.0}, 0.0};
  r.map_frame_id = "map";
  r.robot_pose = {{0.0, 0.0}, 0.0, "map", 1, "offline-test", 1U};
  r.batch_metadata.source_kind = CandidateSourceKind::SYNTHETIC;
  r.batch_metadata.source_label = "offline-test";
  r.batch_metadata.schema_version = 1U;
  r.batch_metadata.source_revision = "offline-evaluator";
  r.batch_metadata.session_id = "offline-fixed-problem";
  r.batch_metadata.batch_id = 1U;
  r.batch_metadata.parameter_fingerprint = 1U;
  r.batch_metadata.suppression_status = SuppressionFilterStatus::CONFIRMED_FILTERED;
  r.max_candidates = 3U;
  r.unified_cost = {1.0, 0.0, 0.0, EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED,
    0.0, 0.0, 1.0e-9};
  r.unified_cost.profile = UnifiedCostProfile::LEGACY_HISTORICAL_V1;
  r.parameter_version = 1U;
  const std::vector<Point2d> points{{1.0, 0.0}, {2.0, 0.0}, {3.0, 1.0}};
  for (std::size_t i = 0U; i < points.size(); ++i) {
    CandidateInput c;
    c.source_index = i; c.centroid = points[i]; c.center_point = points[i];
    c.goal_point = points[i]; c.frontier_size = 10 + static_cast<int>(i);
    c.source_frame_id = "map"; c.source_kind = CandidateSourceKind::SYNTHETIC;
    c.suppression_status = SuppressionFilterStatus::CONFIRMED_FILTERED;
    r.candidates.push_back(c);
  }
  const auto b = build_candidate_pool_snapshot(r);
  assert(b.status == CandidatePoolBuildStatus::VALID && b.snapshot);
  assert(b.snapshot->unified_cost().profile == UnifiedCostProfile::LEGACY_HISTORICAL_V1);
  return *b.snapshot;
}

FrozenSourceIdentity identity()
{
  FrozenSourceIdentity i;
  i.run_id = 9001U; i.decision_id = 1U; i.freeze_id = 1U;
  i.joint_snapshot_id = 1U; i.candidate_pool_snapshot_id = 1U;
  i.map_snapshot_id = 1U; i.occupancy_content_version = 1U; i.cost_content_version = 1U;
  i.candidate_session_id = "offline-fixed-problem"; i.candidate_batch_id = 1U;
  i.source_revision = "offline-evaluator"; i.explorer_parameter_fingerprint = 1U;
  i.local_parameter_version = 1U;
  i.planner = {"OFFLINE_REFERENCE_REPLAY", "NONE", true, "offline-fixed-context", "test", 1U};
  return i;
}

CostMatrix heuristic()
{
  CostMatrix c(3U);
  const std::vector<Point2d> p{{0, 0}, {1, 0}, {2, 0}, {3, 1}};
  for (std::size_t s = 0; s <= 3; ++s) for (std::size_t t = 1; t <= 3; ++t) {
    if (s != t) {c(s, t) = euclidean_distance(p[s], p[t]);}
  }
  return c;
}

CostMatrix reference()
{
  auto c = heuristic();
  c(0, 1) = 8.0;
  c(1, 2) = 6.0;
  c(0, 2) = 2.2;
  c(2, 1) = 1.0;
  c(2, 3) = 1.0;
  return c;
}

OfflineProblem problem(CostMatrix ref = reference())
{
  return {"synthetic-nontrivial", pool(), identity(), heuristic(), std::move(ref),
    {{{0, 1}, 0.2}, {{0, 2}, 0.9}, {{0, 3}, 0.1}, {{1, 2}, 0.8},
      {{1, 3}, 0.3}, {{2, 1}, 0.7}, {{2, 3}, 0.4}, {{3, 1}, 0.6}, {{3, 2}, 0.5}},
    2U, 1.0e-9};
}

double brute_fixed(const CostMatrix & costs, std::size_t k, std::size_t first)
{
  double best = kInfinity;
  std::vector<std::size_t> seq{first};
  std::set<std::size_t> used{first};
  std::function<void()> visit = [&]() {
      if (seq.size() == k) {
        double value = 0.0; std::size_t source = 0U;
        for (const auto target : seq) {value += costs(source, target); source = target;}
        best = std::min(best, value); return;
      }
      for (std::size_t target = 1U; target < costs.node_count(); ++target) {
        if (used.count(target)) {continue;}
        used.insert(target); seq.push_back(target); visit(); seq.pop_back(); used.erase(target);
      }
    };
  visit(); return best;
}
}

int main()
{
  // DE-T1: production DP metrics are independently checked by permutation enumeration.
  const auto p = problem();
  const auto answer = compute_offline_reference_answer(p);
  assert(answer.competition.has_exact_k_sequence);
  for (std::size_t first = 1U; first <= 3U; ++first) {
    assert(std::abs(answer.fixed_first_costs[first] - brute_fixed(p.reference_costs, 2U, first)) < 1e-9);
  }
  assert(answer.competition.selected_first == 2U);
  assert(answer.competition.tied_first_targets == std::vector<std::size_t>{2U});

  // DE-T4: an observed NO_VALID_PATH is a consumed query, not a finite cost.
  auto unreachable_reference = reference();
  unreachable_reference(0U, 1U) = kInfinity;
  FixedReferenceDecisionOracle unreachable_oracle(
    {identity(), pool()}, unreachable_reference, p.risks, SteadyTimePoint{}, 1U);
  const auto unreachable = unreachable_oracle.submit_query(
    {0U, 1U}, identity(), SteadyTimePoint{});
  assert(unreachable.query_submitted && unreachable.query_finished);
  assert(!unreachable.admitted_cost && unreachable.original_b3_status == OracleB3Status::FAILURE);
  assert(unreachable.failure_kind == OracleFailureKind::TRUSTED_EXPLICIT_UNREACHABLE &&
    unreachable.trusted_explicit_unreachable());
  assert(unreachable.reason == "NO_VALID_PATH");
  assert(!unreachable_oracle.submit_query({0U, 2U}, identity(), SteadyTimePoint{}).query_submitted);
  const auto unreachable_run = run_offline_strategy(
    problem(unreachable_reference), {OfflineStrategy::FULL_QUERY_REFERENCE, 0U, 32U, 0.4, 0U});
  assert(unreachable_run.reference_optimal_first_targets.size() == 1U);

  // DE-T5: if every exact-K sequence uses an unreachable edge, the reference
  // answer is explicitly infeasible and never receives a penalty number.
  auto infeasible_reference = reference();
  // A two-edge sequence may use any first target and any other second target;
  // invalidate the complete inter-candidate relation set rather than only one
  // pair, otherwise the fixture still has a valid exact-K sequence.
  for (std::size_t source = 1U; source <= 3U; ++source) {
    for (std::size_t target = 1U; target <= 3U; ++target) {
      if (source != target) {infeasible_reference(source, target) = kInfinity;}
    }
  }
  const auto infeasible = compute_offline_reference_answer(problem(infeasible_reference));
  assert(!infeasible.competition.has_exact_k_sequence);
  assert(!std::isfinite(infeasible.optimal_cost));
  const auto heuristic_run = run_offline_strategy(p, {OfflineStrategy::HEURISTIC_DP, 0U, 32U, 0.4, 0U});
  assert(heuristic_run.selected_first && *heuristic_run.selected_first == 1U);
  assert(heuristic_run.decision_loss && *heuristic_run.decision_loss > 0.0);
  assert(heuristic_run.sequence_reference_cost && *heuristic_run.sequence_reference_cost >= *heuristic_run.selected_first_reference_cost);

  // B3-T1: the paper policy is a separate strategy identity and does not
  // overwrite the legacy two-stage result identity.
  const auto legacy_run = run_offline_strategy(
    p, {OfflineStrategy::TWO_STAGE_OURS, 3U, 32U, 0.4, 0U});
  const auto paper_run = run_offline_strategy(
    p, {OfflineStrategy::PAPER_LAYERED_OURS_V2, 3U, 32U, 0.4, 0U});
  assert(legacy_run.strategy == OfflineStrategy::TWO_STAGE_OURS);
  assert(paper_run.strategy == OfflineStrategy::PAPER_LAYERED_OURS_V2);
  assert(paper_run.decision_mode == "PAPER_LAYERED_OURS_V2");
  assert(legacy_run.decision_mode != paper_run.decision_mode);

  // DA-ETPP-T1/T2: the new strategies share one complete M^2 directed
  // relation matrix, and the DP-only variant must reproduce the frozen
  // reference first-target answer.
  auto da_problem = p;
  // The production admission contract rejects a planner result below its
  // frozen lower bound; make this synthetic replay respect that invariant.
  da_problem.reference_costs(2U, 3U) = 2.0;
  da_problem.points = {{0.0, 0.0}, {1.0, 0.0}, {2.0, 0.0}, {3.0, 1.0}};
  da_problem.physical_distance_source = "TEST_EUCLIDEAN_PROXY";
  for (const auto strategy : {OfflineStrategy::FULL_MATRIX_QUERY_V1,
      OfflineStrategy::FULL_MATRIX_DA_V1, OfflineStrategy::FULL_MATRIX_DIRECTION_V1,
      OfflineStrategy::FULL_MATRIX_DA_DIRECTION_V1}) {
    const auto full = run_offline_strategy(da_problem, {strategy, 9U, 32U, 0.4, 0U});
    assert(full.matrix_query_status == "FULL_MATRIX_RESOLVED");
    assert(full.expected_relation_count == 9U && full.resolved_relation_count == 9U);
    assert(full.queries_used == 9U && full.unique_queried_relations == 9U);
    assert(full.sensitivity_evaluation_count == 0U && full.sensitivity_compute_count == 0U);
    assert(full.physical_distance_source == "TEST_EUCLIDEAN_PROXY");
    assert(full.first_goal_scores.size() == 3U);
    for (std::size_t i = 0U; i < full.query_trace.size(); ++i) {
      for (std::size_t j = i + 1U; j < full.query_trace.size(); ++j) {
        assert(!(full.query_trace[i].edge == full.query_trace[j].edge));
      }
    }
  }
  const auto full_dp = run_offline_strategy(
    da_problem, {OfflineStrategy::FULL_MATRIX_QUERY_V1, 9U, 32U, 0.4, 0U});
  const auto da_answer = compute_offline_reference_answer(da_problem);
  assert(full_dp.full_matrix_dp_matches_reference);
  assert(full_dp.selected_first == da_answer.competition.selected_first);
  assert(full_dp.additional_dp_budget_units == 1U);

  // DA-ETPP-T3: an incomplete matrix never fabricates missing costs or emits
  // a selected target, while a trusted unreachable edge is resolved as such.
  const auto partial = run_offline_strategy(
    da_problem, {OfflineStrategy::FULL_MATRIX_DA_DIRECTION_V1, 2U, 32U, 0.4, 0U});
  assert(partial.matrix_query_status == "PARTIAL_MATRIX");
  assert(partial.resolved_relation_count == 2U && !partial.selected_first);
  assert(partial.fallback_reason == "PARTIAL_MATRIX_NO_ESTIMATE");
  auto no_path = da_problem;
  no_path.reference_costs(0U, 1U) = kInfinity;
  const auto trusted_unreachable = run_offline_strategy(
    no_path, {OfflineStrategy::FULL_MATRIX_QUERY_V1, 9U, 32U, 0.4, 0U});
  assert(trusted_unreachable.matrix_query_status == "FULL_MATRIX_RESOLVED");
  assert(trusted_unreachable.no_valid_path_queries == 1U);
  assert(trusted_unreachable.resolved_relation_count == 9U);

  auto no_exact_k = da_problem;
  for (std::size_t source = 1U; source <= 3U; ++source) {
    for (std::size_t target = 1U; target <= 3U; ++target) {
      if (source != target) {no_exact_k.reference_costs(source, target) = kInfinity;}
    }
  }
  const auto no_sequence = run_offline_strategy(
    no_exact_k, {OfflineStrategy::FULL_MATRIX_QUERY_V1, 9U, 32U, 0.4, 0U});
  assert(no_sequence.matrix_query_status == "FULL_MATRIX_RESOLVED");
  assert(no_sequence.selection_status == "NO_VALID_DECISION");
  assert(no_sequence.stop_reason == "NO_EXACT_K_SEQUENCE");

  // Tie and M>K coverage.
  auto tied_ref = reference(); tied_ref(0, 1) = 2.2; tied_ref(1, 2) = 1.0;
  const auto tied = compute_offline_reference_answer(problem(tied_ref));
  assert(tied.competition.tied_first_targets.size() >= 2U);

  // DE-T2: edge-addressed Oracle, duplicate/illegal rejection, budget and hidden-reference isolation.
  FixedReferenceDecisionOracle oracle({identity(), pool()}, reference(), p.risks, SteadyTimePoint{});
  const auto q02 = oracle.submit_query({0U, 2U}, identity(), SteadyTimePoint{});
  assert(q02.query_submitted && q02.admitted_cost && *q02.admitted_cost == reference()(0, 2));
  assert(!oracle.submit_query({0U, 2U}, identity(), SteadyTimePoint{}).query_submitted);
  assert(!oracle.submit_query({1U, 0U}, identity(), SteadyTimePoint{}).query_submitted);
  FixedReferenceDecisionOracle bounded_oracle(
    {identity(), pool()}, reference(), p.risks, SteadyTimePoint{}, 1U);
  assert(bounded_oracle.submit_query({0U, 1U}, identity(), SteadyTimePoint{}).query_submitted);
  assert(!bounded_oracle.submit_query({0U, 2U}, identity(), SteadyTimePoint{}).query_submitted);
  auto mismatched = identity(); ++mismatched.freeze_id;
  assert(!oracle.submit_query({0U, 3U}, mismatched, SteadyTimePoint{}).query_submitted);
  auto hidden = reference(); hidden(3, 2) = 1000.0;
  const auto hidden_problem = problem(hidden);
  for (const auto s : {OfflineStrategy::HEURISTIC_DP, OfflineStrategy::RANDOM,
      OfflineStrategy::RISK_ONLY, OfflineStrategy::SENSITIVITY_ONLY,
      OfflineStrategy::ONE_STAGE_ADAPTIVE, OfflineStrategy::TWO_STAGE_OURS}) {
    const auto a = run_offline_strategy(p, {s, 0U, 32U, 0.4, 7U});
    const auto b = run_offline_strategy(hidden_problem, {s, 0U, 32U, 0.4, 7U});
    assert(a.selected_first == b.selected_first && a.selected_sequence == b.selected_sequence);
    assert(a.queries_used == 0U && b.queries_used == 0U);
  }
  for (const auto s : {OfflineStrategy::RANDOM, OfflineStrategy::RISK_ONLY,
      OfflineStrategy::SENSITIVITY_ONLY, OfflineStrategy::ONE_STAGE_ADAPTIVE,
      OfflineStrategy::TWO_STAGE_OURS}) {
    auto a = run_offline_strategy(p, {s, 2U, 32U, 0.4, 7U});
    auto b = run_offline_strategy(hidden_problem, {s, 2U, 32U, 0.4, 7U});
    const auto contains_hidden = [](const OfflineRunResult & r) {
        return std::any_of(r.query_trace.begin(), r.query_trace.end(),
          [](const OfflineQueryTrace & q) {return q.edge == Edge{3U, 2U};});
      };
    assert(!contains_hidden(a) && !contains_hidden(b));
    assert(a.query_trace.size() == b.query_trace.size());
    for (std::size_t i = 0; i < a.query_trace.size(); ++i) {
      assert(a.query_trace[i].edge == b.query_trace[i].edge &&
        a.query_trace[i].returned_reference_cost == b.query_trace[i].returned_reference_cost &&
        a.query_trace[i].matrix_revision == b.query_trace[i].matrix_revision);
    }
    assert(a.selected_sequence == b.selected_sequence);
  }
  // A changed hidden value must remain invisible until its edge is actually
  // queried, then the production Oracle must return the changed value.
  for (const auto s : {OfflineStrategy::ONE_STAGE_ADAPTIVE,
      OfflineStrategy::TWO_STAGE_OURS}) {
    const auto base = run_offline_strategy(p, {s, 1U, 32U, 0.4, 7U});
    assert(base.query_trace.size() == 1U);
    auto changed_reference = reference();
    const auto queried_edge = base.query_trace.front().edge;
    changed_reference(queried_edge.source, queried_edge.target) += 10.0;
    const auto changed = run_offline_strategy(
      problem(changed_reference), {s, 1U, 32U, 0.4, 7U});
    assert(changed.query_trace.size() == 1U);
    assert(changed.query_trace.front().edge == queried_edge);
    assert(base.query_trace.front().returned_reference_cost !=
      changed.query_trace.front().returned_reference_cost);
    assert(base.query_trace.front().cost_after != changed.query_trace.front().cost_after);
  }
  // DE-T3: all seven strategies execute; production modes retain their phase semantics.
  for (const auto s : {OfflineStrategy::HEURISTIC_DP, OfflineStrategy::RANDOM,
      OfflineStrategy::RISK_ONLY, OfflineStrategy::SENSITIVITY_ONLY,
      OfflineStrategy::ONE_STAGE_ADAPTIVE, OfflineStrategy::TWO_STAGE_OURS,
      OfflineStrategy::FULL_QUERY_REFERENCE}) {
    const auto r = run_offline_strategy(p, {s, 3U, 32U, 0.5, 11U});
    assert(r.selected_first && !r.selected_sequence.empty());
    assert(r.queries_used <= 3U && r.additional_dp_budget_units <= 32U);
    assert(r.unique_queried_relations == r.queries_used);
    if (s == OfflineStrategy::ONE_STAGE_ADAPTIVE) {assert(r.phase1_queries == 0U);}
    if (s == OfflineStrategy::TWO_STAGE_OURS) {
      assert(r.phase1_queries > 0U && r.phase2_queries > 0U);
      FixedReferenceDecisionOracle direct_oracle(
        {identity(), pool()}, reference(), p.risks, SteadyTimePoint{});
      DecisionCycleConfig direct_config;
      direct_config.query_budget = 3U; direct_config.dp_budget = 32U;
      direct_config.phase1_alpha = 0.5; direct_config.horizon = 2U;
      direct_config.max_refreezes = 0U;
      direct_config.prepare_duration = std::chrono::seconds(1);
      direct_config.cycle_duration = std::chrono::hours(1);
      direct_config.cost_max_age = std::chrono::hours(1);
      const auto parity = run_decision_cycle(direct_oracle, direct_config, 1U);
      assert(r.selected_first == parity.selected_first && r.selected_sequence == parity.selected_sequence);
      assert(r.queries_used == parity.submitted_q && r.phase1_queries == parity.phase1_used);
      assert(r.additional_dp_budget_units == parity.dp_solver_count);
      assert(r.stop_reason == to_string(parity.stop_reason));
      assert(r.query_trace.size() == parity.query_trace.size());
      for (std::size_t i = 0; i < r.query_trace.size(); ++i) {
        assert(r.query_trace[i].edge == parity.query_trace[i].edge &&
          r.query_trace[i].phase == parity.query_trace[i].phase &&
          r.query_trace[i].cost_after == *parity.query_trace[i].cost_after);
      }
    }
  }

  // Low DP budgets stop safely without exceeding the production accounting unit.
  for (std::size_t budget = 0U; budget <= 2U; ++budget) {
    const auto r = run_offline_strategy(p,
      {OfflineStrategy::SENSITIVITY_ONLY, 3U, budget, 0.4, 0U});
    assert(r.additional_dp_budget_units <= budget);
  }
  const auto reserved = run_offline_strategy(p,
    {OfflineStrategy::RANDOM, 2U, 1U, 0.4, 7U});
  assert(reserved.queries_used == 1U);
  assert(reserved.additional_dp_budget_units == 1U);
  assert(reserved.working_dp_compute_count == 1U);
  assert(reserved.first_target_cache_hit_count > 0U);
  assert(reserved.stop_reason == "DP_BUDGET_RESERVED_FOR_REOPTIMIZATION");
  assert(!reserved.query_trace.empty() && reserved.query_trace.back().matrix_revision == 1U);
  const auto fallback = run_offline_strategy(p,
    {OfflineStrategy::SENSITIVITY_ONLY, 2U, 1U, 0.4, 7U});
  assert(fallback.queries_used <= 1U && fallback.additional_dp_budget_units <= 1U);
  assert(fallback.baseline_dp_compute_count == 1U);
  assert(fallback.dp_compute_time_ms >= 0.0 && fallback.oracle_replay_time_ms >= 0.0);
  assert(fallback.oracle_measurement_call_count == fallback.queries_used);
  assert(fallback.dp_measurement_call_count == fallback.baseline_dp_compute_count +
    fallback.working_dp_compute_count + fallback.sensitivity_evaluation_count +
    fallback.first_target_cache_hit_count);
  assert(fallback.sensitivity_evaluation_count == fallback.sensitivity_compute_count +
    fallback.sensitivity_cache_hit_count);
  assert(fallback.dp_compute_time_ms == fallback.baseline_dp_compute_time_ms +
    fallback.working_dp_compute_time_ms + fallback.sensitivity_compute_time_ms);
  const auto early = run_offline_strategy(p,
    {OfflineStrategy::HEURISTIC_DP, 0U, 32U, 0.4, 0U});
  assert(early.baseline_dp_compute_count == 1U);
  assert(early.dp_measurement_call_count == 1U);
  assert(early.baseline_dp_compute_time_ms > 0.0);
  assert(early.dp_compute_time_ms == early.baseline_dp_compute_time_ms);
  assert(early.strategy_total_wall_time_ms >= early.dp_compute_time_ms);
  // The production adaptive path must report the sticky risk downgrade from
  // its actual Phase-2 candidate trace, not infer it from unrelated edges.
  auto partial_risk = p;
  partial_risk.risks.clear();
  for (const auto strategy : {OfflineStrategy::ONE_STAGE_ADAPTIVE,
      OfflineStrategy::TWO_STAGE_OURS}) {
    const auto downgraded = run_offline_strategy(partial_risk,
      {strategy, 3U, 32U, 0.4, 0U});
    assert(!downgraded.risk_valid);
    assert(downgraded.risk_mode_downgraded);
    assert(downgraded.decision_mode == "SENSITIVITY_ONLY");
    assert(!downgraded.selection_trace.empty());
  }
  std::cout << "DE-T1 PASS\nDE-T2 PASS\nDE-T3 PASS\nDE-T4 NO_VALID_PATH PASS\n"
            << "DE-T5 INFEASIBLE_REFERENCE PASS\n"
            << "production_two_stage_parity PASS\nlow_dp_budget PASS\n"
            << "production_risk_downgrade PASS\n";
  return 0;
}
