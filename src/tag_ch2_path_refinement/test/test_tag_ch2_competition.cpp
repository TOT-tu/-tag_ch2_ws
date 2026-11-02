#include "tag_ch2_path_refinement/tag_ch2_competition.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <random>
#include <stdexcept>
#include <vector>

namespace
{
using tag_ch2::CostMatrix;
using tag_ch2::Edge;
using tag_ch2::EdgeCostEnvelope;
using tag_ch2::SensitivityState;
using tag_ch2::kInfinity;

void require(bool condition, const std::string & message)
{
  if (!condition) {
    throw std::runtime_error(message);
  }
}

struct Route
{
  std::size_t first{};
  double cost{kInfinity};
  bool uses_edge{false};
};

void enumerate_suffix(
  const CostMatrix & costs, std::size_t horizon, const Edge & edge,
  std::vector<std::size_t> & sequence, std::vector<bool> & used,
  double cost, bool uses_edge, std::vector<Route> & routes)
{
  if (sequence.size() == horizon) {
    routes.push_back({sequence.front(), cost, uses_edge});
    return;
  }
  const std::size_t source = sequence.empty() ? 0U : sequence.back();
  for (std::size_t next = 1U; next <= costs.candidate_count(); ++next) {
    if (used[next] || !std::isfinite(costs(source, next))) {
      continue;
    }
    used[next] = true;
    sequence.push_back(next);
    enumerate_suffix(costs, horizon, edge, sequence, used,
      cost + costs(source, next), uses_edge || edge == Edge{source, next}, routes);
    sequence.pop_back();
    used[next] = false;
  }
}

std::vector<Route> enumerate_routes(const CostMatrix & costs, std::size_t horizon, const Edge & edge)
{
  std::vector<Route> routes;
  std::vector<std::size_t> sequence;
  std::vector<bool> used(costs.candidate_count() + 1U, false);
  enumerate_suffix(costs, horizon, edge, sequence, used, 0.0, false, routes);
  return routes;
}

std::vector<double> brute_first_costs(
  const CostMatrix & costs, std::size_t horizon, const Edge & edge, double delta)
{
  std::vector<double> values(costs.candidate_count() + 1U, kInfinity);
  for (const Route & route : enumerate_routes(costs, horizon, edge)) {
    values[route.first] = std::min(values[route.first], route.cost + (route.uses_edge ? delta : 0.0));
  }
  return values;
}

struct BruteSensitivity
{
  SensitivityState state{SensitivityState::NO_FINITE_CRITICAL};
  double critical{kInfinity};
};

BruteSensitivity brute_sensitivity(
  const CostMatrix & costs, std::size_t horizon, const Edge & edge, double epsilon)
{
  const std::vector<Route> routes = enumerate_routes(costs, horizon, edge);
  const std::vector<double> baseline = brute_first_costs(costs, horizon, edge, 0.0);
  double best = kInfinity;
  for (std::size_t first = 1U; first < baseline.size(); ++first) {
    best = std::min(best, baseline[first]);
  }
  if (!std::isfinite(best)) {
    return {SensitivityState::NO_COMPETITOR, kInfinity};
  }
  std::vector<std::size_t> winners;
  for (std::size_t first = 1U; first < baseline.size(); ++first) {
    if (std::abs(baseline[first] - best) <= epsilon) {
      winners.push_back(first);
    }
  }
  if (winners.size() > 1U) {
    return {SensitivityState::TIED, 0.0};
  }
  const std::size_t incumbent = winners.front();
  bool has_competitor = false;
  for (std::size_t first = 1U; first < baseline.size(); ++first) {
    has_competitor = has_competitor || (first != incumbent && std::isfinite(baseline[first]));
  }
  if (!has_competitor) {
    return {SensitivityState::NO_COMPETITOR, kInfinity};
  }

  std::vector<double> events{0.0};
  for (const Route & lhs : routes) {
    for (const Route & rhs : routes) {
      const int lhs_slope = lhs.uses_edge ? 1 : 0;
      const int rhs_slope = rhs.uses_edge ? 1 : 0;
      if (lhs_slope == rhs_slope) {
        continue;
      }
      const double delta = (rhs.cost - lhs.cost) /
        static_cast<double>(lhs_slope - rhs_slope);
      if (delta >= -epsilon && std::isfinite(delta)) {
        events.push_back(std::max(0.0, delta));
      }
    }
  }
  std::sort(events.begin(), events.end());
  events.erase(std::unique(events.begin(), events.end(),
      [epsilon](double lhs, double rhs) {return std::abs(lhs - rhs) <= epsilon;}), events.end());

  bool tied = false;
  double first_tie = kInfinity;
  bool flipped = false;
  for (std::size_t index = 0; index < events.size(); ++index) {
    const double point = events[index];
    const auto at_point = brute_first_costs(costs, horizon, edge, point);
    double point_best = kInfinity;
    for (std::size_t first = 1U; first < at_point.size(); ++first) {
      point_best = std::min(point_best, at_point[first]);
    }
    if (std::abs(at_point[incumbent] - point_best) <= epsilon) {
      for (std::size_t first = 1U; first < at_point.size(); ++first) {
        if (first != incumbent && std::abs(at_point[first] - point_best) <= epsilon) {
          tied = true;
          first_tie = std::min(first_tie, point);
        }
      }
    }
    const double next = index + 1U < events.size() ? events[index + 1U] : point + 10.0;
    const double probe = (point + next) * 0.5;
    const auto in_interval = brute_first_costs(costs, horizon, edge, probe);
    double other_best = kInfinity;
    for (std::size_t first = 1U; first < in_interval.size(); ++first) {
      if (first != incumbent) {
        other_best = std::min(other_best, in_interval[first]);
      }
    }
    if (other_best < in_interval[incumbent] - epsilon) {
      flipped = true;
      break;
    }
  }
  if (flipped) {
    return {SensitivityState::STRICT_FLIP, first_tie};
  }
  if (tied) {
    return {SensitivityState::TIE_ONLY, kInfinity};
  }
  return {SensitivityState::NO_FINITE_CRITICAL, kInfinity};
}

void compare_value(double lhs, double rhs, const std::string & message)
{
  require((std::isinf(lhs) && std::isinf(rhs)) || std::abs(lhs - rhs) < 1.0e-8, message);
}
}  // namespace

int main()
{
  using namespace tag_ch2;
  try {
    std::mt19937 generator(7U);
    std::uniform_int_distribution<int> cost_distribution(1, 15);
    std::bernoulli_distribution unreachable(0.18);
    for (int trial = 0; trial < 150; ++trial) {
      const std::size_t count = 2U + static_cast<std::size_t>(trial % 6);
      const std::size_t horizon = 1U + static_cast<std::size_t>(trial % std::min<std::size_t>(4U, count));
      CostMatrix costs(count);
      for (std::size_t source = 0; source <= count; ++source) {
        for (std::size_t target = 1; target <= count; ++target) {
          if (source != target) {
            costs(source, target) = unreachable(generator) ? kInfinity : cost_distribution(generator);
          }
        }
      }
      const auto reverse = compute_first_target_competition(costs, horizon);
      const auto exhaustive = brute_first_costs(costs, horizon, Edge{count, count}, 0.0);
      for (std::size_t first = 1; first <= count; ++first) {
        compare_value(reverse.costs[first], compute_fixed_first_cost_forward(costs, horizon, first),
          "reverse and forward fixed-first DP differ");
        compare_value(reverse.costs[first], exhaustive[first], "reverse DP and exhaustive oracle differ");
      }

      for (std::size_t source = 0; source <= count; ++source) {
        for (std::size_t target = 1; target <= count; ++target) {
          if (source == target) {
            continue;
          }
          const Edge edge{source, target};
          const auto envelopes = compute_edge_envelopes(costs, horizon, edge);
          for (double delta : {0.0, 0.5, 3.0, 20.0}) {
            const auto oracle = brute_first_costs(costs, horizon, edge, delta);
            for (std::size_t first = 1; first <= count; ++first) {
              compare_value(envelopes[first].value(delta), oracle[first],
                "single-edge envelope and exhaustive oracle differ");
            }
          }
          const auto actual = compute_edge_sensitivity(costs, horizon, edge);
          const auto expected = brute_sensitivity(costs, horizon, edge, 1.0e-9);
          require(actual.state == expected.state, "sensitivity state differs from exhaustive oracle");
          if (actual.state == SensitivityState::STRICT_FLIP) {
            compare_value(actual.critical_delta, expected.critical,
              "critical perturbation differs from exhaustive oracle");
          }
        }
      }
    }

    CostMatrix strict(3);
    strict(0, 1) = 0.0; strict(0, 2) = 2.0; strict(0, 3) = 20.0;
    strict(1, 2) = 1.0; strict(1, 3) = 5.0;
    strict(2, 1) = 0.0; strict(2, 3) = 20.0;
    strict(3, 1) = 20.0; strict(3, 2) = 20.0;
    const auto strict_result = compute_edge_sensitivity(strict, 2U, Edge{1U, 2U});
    require(strict_result.state == SensitivityState::STRICT_FLIP, "strict flip not detected");
    compare_value(strict_result.critical_delta, 1.0, "wrong strict-flip critical delta");
    const auto at_tie = evaluate_envelopes(strict_result.first_target_envelopes, 1.0);
    require(at_tie.tied_first_targets.size() == 2U, "critical equality not represented as a tie");
    const auto after_tie = evaluate_envelopes(strict_result.first_target_envelopes, 1.1);
    require(after_tie.selected_first == 2U, "strict flip did not occur above critical delta");

    CostMatrix no_route(2);
    no_route(0, 1) = 1.0;
    const auto absent = compute_first_target_competition(no_route, 2U);
    require(!absent.has_exact_k_sequence, "nonexistent exact-K route was accepted");
    const auto impossible_horizon = compute_first_target_competition(no_route, 3U);
    require(!impossible_horizon.has_exact_k_sequence, "K>N route was accepted");

    CostMatrix tied(2);
    tied(0, 1) = 1.0; tied(0, 2) = 1.0;
    require(compute_edge_sensitivity(tied, 1U, Edge{1U, 2U}).state == SensitivityState::TIED,
      "baseline first-target tie not detected");

    CostMatrix lone(2);
    lone(0, 1) = 1.0;
    require(compute_edge_sensitivity(lone, 1U, Edge{0U, 1U}).state ==
      SensitivityState::NO_COMPETITOR, "missing competitor not detected");

    CostMatrix never(2);
    never(0, 1) = 1.0; never(0, 2) = 5.0;
    require(compute_edge_sensitivity(never, 1U, Edge{1U, 2U}).state ==
      SensitivityState::NO_FINITE_CRITICAL, "irrelevant edge should have no finite critical delta");

    CostMatrix tie_only(3);
    tie_only(0, 1) = 0.0; tie_only(0, 2) = 3.0; tie_only(0, 3) = 20.0;
    tie_only(1, 2) = 1.0; tie_only(1, 3) = 3.0;
    tie_only(2, 1) = 0.0; tie_only(2, 3) = 20.0;
    tie_only(3, 1) = 20.0; tie_only(3, 2) = 20.0;
    const auto tie_only_result = compute_edge_sensitivity(tie_only, 2U, Edge{1U, 2U});
    require(tie_only_result.state == SensitivityState::TIE_ONLY,
      "critical tie without a strict flip was misclassified");
  } catch (const std::exception & error) {
    std::cerr << "test_tag_ch2_competition: " << error.what() << '\n';
    return 1;
  }
  std::cout << "test_tag_ch2_competition: PASS\n";
  return 0;
}
