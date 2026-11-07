#include "tag_ch2_path_refinement/tag_ch2_refinement.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <iostream>
#include <random>
#include <set>
#include <stdexcept>
#include <utility>
#include <vector>

namespace
{
using namespace tag_ch2;

void require(bool condition, const std::string & message)
{
  if (!condition) {
    throw std::runtime_error(message);
  }
}

class FunctionalOracle : public PlannerCostOracle
{
public:
  using Function = std::function<PlannerQueryResult(const Edge &, const SnapshotToken &, std::uint64_t)>;
  explicit FunctionalOracle(Function function) : function_(std::move(function)) {}

  PlannerQueryResult query(
    const Edge & edge, const SnapshotToken & snapshot, std::uint64_t remaining_ms) override
  {
    queried.push_back(edge);
    return function_(edge, snapshot, remaining_ms);
  }

  std::vector<Edge> queried;

private:
  Function function_;
};

QueryPriority priority(Edge edge, int tier, double score, double risk, SensitivityState state)
{
  QueryPriority value;
  value.edge = edge;
  value.tier = tier;
  value.primary_score = score;
  value.risk = risk;
  value.sensitivity.state = state;
  return value;
}

RefinementConfig base_config(std::size_t horizon, std::size_t max_queries)
{
  RefinementConfig config;
  config.horizon = horizon;
  config.max_queries = max_queries;
  config.wall_time_budget_ms = 100000U;
  config.lower_bound_guaranteed = true;
  return config;
}

void enumerate_exact(
  const CostMatrix & costs, std::size_t horizon, std::vector<bool> & used,
  std::size_t current, std::size_t depth, std::size_t first, double accumulated,
  std::vector<double> & first_costs)
{
  if (depth == horizon) {
    first_costs[first] = std::min(first_costs[first], accumulated);
    return;
  }
  for (std::size_t next = 1U; next <= costs.candidate_count(); ++next) {
    if (used[next] || !std::isfinite(costs(current, next))) {
      continue;
    }
    used[next] = true;
    enumerate_exact(costs, horizon, used, next, depth + 1U,
      depth == 0U ? next : first, accumulated + costs(current, next), first_costs);
    used[next] = false;
  }
}

std::vector<double> exhaustive_first_costs(const CostMatrix & costs, std::size_t horizon)
{
  std::vector<double> result(costs.candidate_count() + 1U, kInfinity);
  std::vector<bool> used(costs.candidate_count() + 1U, false);
  enumerate_exact(costs, horizon, used, 0U, 0U, 0U, 0.0, result);
  return result;
}
}  // namespace

int main()
{
  try {
    const SnapshotToken snapshot{11U, 22U, 33U};

    std::vector<QueryPriority> priorities{
      priority({2, 1}, 3, 100.0, 100.0, SensitivityState::NO_FINITE_CRITICAL),
      priority({0, 2}, 2, 5.0, 5.0, SensitivityState::TIE_ONLY),
      priority({0, 1}, 1, 2.0, 2.0, SensitivityState::STRICT_FLIP),
      priority({1, 2}, 1, 8.0, 1.0, SensitivityState::STRICT_FLIP),
      priority({2, 3}, 2, 5.0, 5.0, SensitivityState::NO_COMPETITOR),
      priority({1, 3}, 3, 7.0, 7.0, SensitivityState::NO_FINITE_CRITICAL)};
    sort_query_priorities(priorities);
    require(priorities[0].edge == Edge{1, 2} && priorities[1].edge == Edge{0, 1},
      "tier-1 R*S ordering failed");
    require(priorities[2].edge == Edge{0, 2} && priorities[3].edge == Edge{2, 3},
      "tier-2 deterministic ordering failed");
    require(priorities[4].edge == Edge{2, 1} && priorities[5].edge == Edge{1, 3},
      "tier-3 risk ordering failed");

    // A4's prior epsilon counterexample must now have one deterministic order.
    const std::array<QueryPriority, 3U> weak_order_counterexample{{
        priority({0, 1}, 1, 0.2, 1.0, SensitivityState::STRICT_FLIP),
        priority({0, 2}, 1, 0.2 + 0.75e-9, 1.0, SensitivityState::STRICT_FLIP),
        priority({0, 3}, 1, 0.2 + 1.5e-9, 1.0, SensitivityState::STRICT_FLIP)}};
    const std::vector<Edge> strict_order{{0, 3}, {0, 2}, {0, 1}};
    std::array<int, 3U> permutation{{0, 1, 2}};
    do {
      std::vector<QueryPriority> permuted;
      for (const int index : permutation) {
        permuted.push_back(weak_order_counterexample[static_cast<std::size_t>(index)]);
      }
      sort_query_priorities(permuted, 1.0e-9);
      std::vector<Edge> actual;
      for (const QueryPriority & item : permuted) {actual.push_back(item.edge);}
      require(actual == strict_order,
        "epsilon counterexample did not produce one permutation-invariant strict order");
    } while (std::next_permutation(permutation.begin(), permutation.end()));

    std::vector<QueryPriority> pair_ab{
      weak_order_counterexample[0], weak_order_counterexample[1]};
    std::vector<QueryPriority> pair_ba{
      weak_order_counterexample[1], weak_order_counterexample[0]};
    sort_query_priorities(pair_ab, 1.0e-9);
    sort_query_priorities(pair_ba, 1.0e-9);
    require(pair_ab[0].edge == Edge{0, 2} && pair_ba[0].edge == Edge{0, 2},
      "pair ordering is not antisymmetric under input reversal");

    std::vector<QueryPriority> non_finite_priority{
      priority({0, 1}, 1, std::numeric_limits<double>::infinity(), 1.0,
        SensitivityState::STRICT_FLIP)};
    bool non_finite_rejected = false;
    try {
      sort_query_priorities(non_finite_priority);
    } catch (const std::invalid_argument &) {
      non_finite_rejected = true;
    }
    require(non_finite_rejected, "non-finite priority score was not rejected");

    CostMatrix budget_lower(2);
    budget_lower(0, 1) = 1.0; budget_lower(0, 2) = 3.0;
    budget_lower(1, 2) = 2.0; budget_lower(2, 1) = 2.0;
    int outcome_index = 0;
    FunctionalOracle failures([&](const Edge &, const SnapshotToken & token, std::uint64_t) {
      const QueryOutcome outcomes[] = {
        QueryOutcome::TIMEOUT, QueryOutcome::SERVICE_ERROR, QueryOutcome::EXPLICIT_UNREACHABLE};
      const QueryOutcome outcome = outcomes[outcome_index++];
      const SnapshotToken response_token =
        outcome == QueryOutcome::EXPLICIT_UNREACHABLE ? token : SnapshotToken{};
      return PlannerQueryResult{outcome, kInfinity, response_token, "simulated"};
    });
    const RefinementResult budget_result = run_path_refinement(
      budget_lower, {}, snapshot, base_config(1U, 3U), failures, []() {return 0U;});
    require(budget_result.status == DecisionStatus::QUERY_BUDGET_EXHAUSTED,
      "query budget termination failed");
    require(budget_result.records.size() == 3U, "wrong query count");
    std::set<Edge> unique_queries(failures.queried.begin(), failures.queried.end());
    require(unique_queries.size() == failures.queried.size(), "an edge was queried repeatedly");
    const Edge timeout_edge = failures.queried[0];
    const Edge service_edge = failures.queried[1];
    const Edge unreachable_edge = failures.queried[2];
    require(std::isfinite(budget_result.mixed_costs(timeout_edge.source, timeout_edge.target)),
      "timeout was converted to unreachable");
    require(std::isfinite(budget_result.mixed_costs(service_edge.source, service_edge.target)),
      "service error was converted to unreachable");
    require(std::isinf(budget_result.mixed_costs(unreachable_edge.source, unreachable_edge.target)),
      "explicit unreachable did not invalidate the edge");

    std::uint64_t fake_time = 100U;
    FunctionalOracle late([&](const Edge &, const SnapshotToken & token, std::uint64_t remaining) {
      require(remaining == 10U, "planner did not receive remaining wall-clock budget");
      fake_time += 11U;
      return PlannerQueryResult{QueryOutcome::VALID_PATH, 9.0, token, "late"};
    });
    RefinementConfig timed = base_config(1U, 5U);
    timed.wall_time_budget_ms = 10U;
    const RefinementResult timed_result = run_path_refinement(
      budget_lower, {}, snapshot, timed, late, [&]() {return fake_time;});
    require(timed_result.status == DecisionStatus::TIME_BUDGET_EXHAUSTED,
      "wall-clock budget termination failed");
    require(timed_result.records.front().outcome == QueryOutcome::TIMEOUT,
      "late result was not classified as client timeout");
    const Edge late_edge = late.queried.front();
    require(timed_result.mixed_costs(late_edge.source, late_edge.target) ==
      budget_lower(late_edge.source, late_edge.target), "late result changed the matrix");

    FunctionalOracle stale([](const Edge &, const SnapshotToken & token, std::uint64_t) {
      SnapshotToken old = token;
      ++old.map_version;
      return PlannerQueryResult{QueryOutcome::VALID_PATH, 2.0, old, "old map"};
    });
    const RefinementResult stale_result = run_path_refinement(
      budget_lower, {}, snapshot, base_config(1U, 2U), stale, []() {return 0U;});
    require(stale_result.status == DecisionStatus::SNAPSHOT_CHANGED,
      "stale snapshot was not rejected");
    const Edge stale_edge = stale.queried.front();
    require(stale_result.mixed_costs(stale_edge.source, stale_edge.target) ==
      budget_lower(stale_edge.source, stale_edge.target), "stale result changed the matrix");

    CostMatrix reorder_lower(3);
    for (std::size_t source = 0; source <= 3U; ++source) {
      for (std::size_t target = 1; target <= 3U; ++target) {
        if (source != target) {
          reorder_lower(source, target) = static_cast<double>(source + target + 1U);
        }
      }
    }
    FunctionalOracle reordering([](const Edge & edge, const SnapshotToken & token, std::uint64_t) {
      return PlannerQueryResult{
        QueryOutcome::VALID_PATH, static_cast<double>(edge.source + edge.target + 11U), token, {}};
    });
    const RefinementResult reordered = run_path_refinement(
      reorder_lower, {}, snapshot, base_config(2U, 2U), reordering, []() {return 0U;});
    require(reordered.records.size() == 2U, "re-prioritization scenario did not issue two queries");
    CostMatrix after_first = reorder_lower;
    const Edge first_edge = reordered.records[0].priority.edge;
    after_first(first_edge.source, first_edge.target) = reordered.records[0].returned_cost;
    const std::set<Edge> first_attempted{first_edge};
    const auto expected_second = rank_query_candidates(after_first, 2U, {}, first_attempted);
    require(!expected_second.empty() && reordered.records[1].priority.edge == expected_second.front().edge,
      "priority was not recomputed after a valid cost update");

    CostMatrix one_route(2);
    one_route(0, 1) = 1.0; one_route(1, 2) = 1.0;
    FunctionalOracle blocks_route([](const Edge &, const SnapshotToken & token, std::uint64_t) {
      return PlannerQueryResult{QueryOutcome::EXPLICIT_UNREACHABLE, kInfinity, token, {}};
    });
    const RefinementResult no_route = run_path_refinement(
      one_route, {}, snapshot, base_config(2U, 2U), blocks_route, []() {return 0U;});
    require(no_route.status == DecisionStatus::NO_EXACT_K_SEQUENCE,
      "loss of the last exact-K route was not reported");

    CostMatrix cert_lower(2);
    cert_lower(0, 1) = 1.0; cert_lower(0, 2) = 3.0;
    RiskMap cert_risk{{Edge{0, 1}, 10.0}};
    FunctionalOracle cert([](const Edge & edge, const SnapshotToken & token, std::uint64_t) {
      const double value = edge == Edge{0, 1} ? 2.0 : 100.0;
      return PlannerQueryResult{QueryOutcome::VALID_PATH, value, token, {}};
    });
    const RefinementResult certified = run_path_refinement(
      cert_lower, cert_risk, snapshot, base_config(1U, 4U), cert, []() {return 0U;});
    require(certified.status == DecisionStatus::CERTIFIED && certified.selected_first == 1U,
      "strict first-target certificate did not trigger");

    CostMatrix tie_lower(2);
    tie_lower(0, 1) = 1.0; tie_lower(0, 2) = 1.0;
    FunctionalOracle exact_tie([](const Edge & edge, const SnapshotToken & token, std::uint64_t) {
      const double value = edge.source == 0U ? 1.0 : 10.0;
      return PlannerQueryResult{QueryOutcome::VALID_PATH, value, token, {}};
    });
    const RefinementResult tied = run_path_refinement(
      tie_lower, {}, snapshot, base_config(1U, 4U), exact_tie, []() {return 0U;});
    require(tied.status == DecisionStatus::CERTIFIED_TIE,
      "exact tie certificate did not trigger");
    require(tied.certified_tied_first_targets == std::vector<std::size_t>({1U, 2U}),
      "wrong certified tie set");

    std::mt19937 generator(123U);
    std::uniform_int_distribution<int> lower_distribution(1, 20);
    std::uniform_int_distribution<int> increment_distribution(0, 8);
    for (int trial = 0; trial < 80; ++trial) {
      const std::size_t count = 2U + static_cast<std::size_t>(trial % 4);
      const std::size_t horizon = 1U + static_cast<std::size_t>(trial % count);
      CostMatrix lower(count);
      CostMatrix exact(count);
      RiskMap risk;
      for (std::size_t source = 0; source <= count; ++source) {
        for (std::size_t target = 1; target <= count; ++target) {
          if (source == target) {
            continue;
          }
          lower(source, target) = lower_distribution(generator);
          exact(source, target) = lower(source, target) + increment_distribution(generator);
          risk[Edge{source, target}] = static_cast<double>((source + 1U) * (target + 2U));
        }
      }
      FunctionalOracle full([&exact](const Edge & edge, const SnapshotToken & token, std::uint64_t) {
        return PlannerQueryResult{
          QueryOutcome::VALID_PATH, exact(edge.source, edge.target), token, {}};
      });
      const RefinementResult answer = run_path_refinement(
        lower, risk, snapshot, base_config(horizon, count * count), full, []() {return 0U;});
      require(answer.status == DecisionStatus::CERTIFIED ||
        answer.status == DecisionStatus::CERTIFIED_TIE, "full finite refinement did not certify");
      const std::vector<double> oracle_costs = exhaustive_first_costs(exact, horizon);
      const double oracle_best = *std::min_element(oracle_costs.begin() + 1, oracle_costs.end());
      std::vector<std::size_t> oracle_winners;
      for (std::size_t first = 1U; first < oracle_costs.size(); ++first) {
        if (std::abs(oracle_costs[first] - oracle_best) <= 1.0e-9) {
          oracle_winners.push_back(first);
        }
      }
      require(answer.selected_first == oracle_winners.front(),
        "refinement certificate disagrees with fully refined exhaustive objective");
      if (answer.status == DecisionStatus::CERTIFIED) {
        require(oracle_winners.size() == 1U, "strict certificate hid an exact tie");
      }
    }

    CostMatrix invalid_lower(2);
    invalid_lower(0, 1) = 5.0; invalid_lower(0, 2) = 6.0;
    RiskMap invalid_risk{{Edge{0, 1}, 100.0}};
    FunctionalOracle violates([](const Edge &, const SnapshotToken & token, std::uint64_t) {
      return PlannerQueryResult{QueryOutcome::VALID_PATH, 4.0, token, "below alleged lower bound"};
    });
    const RefinementResult invalid = run_path_refinement(
      invalid_lower, invalid_risk, snapshot, base_config(1U, 1U), violates, []() {return 0U;});
    require(invalid.status == DecisionStatus::LOWER_BOUND_NOT_GUARANTEED,
      "invalid lower bound did not suppress certification");
    require(!invalid.lower_bound_still_valid, "lower-bound violation flag was not cleared");

    RefinementConfig untrusted = base_config(1U, 0U);
    untrusted.lower_bound_guaranteed = false;
    FunctionalOracle unused([](const Edge &, const SnapshotToken & token, std::uint64_t) {
      return PlannerQueryResult{QueryOutcome::VALID_PATH, 1.0, token, {}};
    });
    const RefinementResult no_assumption = run_path_refinement(
      cert_lower, {}, snapshot, untrusted, unused, []() {return 0U;});
    require(no_assumption.status == DecisionStatus::LOWER_BOUND_NOT_GUARANTEED,
      "missing lower-bound premise did not disable certification");
  } catch (const std::exception & error) {
    std::cerr << "test_tag_ch2_refinement: " << error.what() << '\n';
    return 1;
  }
  std::cout << "test_tag_ch2_refinement: PASS\n";
  return 0;
}
