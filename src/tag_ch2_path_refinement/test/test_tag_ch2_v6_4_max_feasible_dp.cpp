#include "tag_ch2_path_refinement/tag_ch2_competition.hpp"
#include "tag_ch2_path_refinement/tag_ch2_da_etpp.hpp"
#include "tag_ch2_path_refinement/tag_ch2_decision_cycle.hpp"
#include "tag_ch2_path_refinement/tag_ch2_full_plancost.hpp"

#ifdef NDEBUG
#error "test_tag_ch2_v6_4_max_feasible_dp must compile with NDEBUG undefined so assert() is active"
#endif

#include <algorithm>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <numeric>
#include <optional>
#include <random>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace
{
using namespace tag_ch2;

constexpr double kTol = 1.0e-9;

bool approx_eq(double a, double b, double tol = kTol)
{
  if (!std::isfinite(a) && !std::isfinite(b)) {return true;}
  if (!std::isfinite(a) || !std::isfinite(b)) {return false;}
  return std::abs(a - b) <= tol * std::max({1.0, std::abs(a), std::abs(b)});
}

struct ExhaustiveLayerOracle
{
  std::size_t horizon{};
  bool feasible{};
  double minimum_cost{kInfinity};
  std::vector<double> first_costs;  // 1..M (index 0 unused)
  std::map<std::size_t, std::vector<std::size_t>> best_sequence_per_first;
  std::size_t feasible_sequence_count{};
};

// Independent permutation-enumeration oracle for M in [1, 4], k in [1, M].
// Never calls ReverseSolver or compute_first_target_competition.
ExhaustiveLayerOracle solve_layer_by_permutation_enumeration(
  const CostMatrix & matrix, std::size_t horizon)
{
  const std::size_t m = matrix.candidate_count();
  ExhaustiveLayerOracle out;
  out.horizon = horizon;
  out.first_costs.assign(m + 1U, kInfinity);
  if (horizon == 0U || horizon > m) {return out;}

  std::vector<std::size_t> perm(m);
  std::iota(perm.begin(), perm.end(), 1U);
  std::set<std::vector<std::size_t>> visited_prefixes;
  do {
    std::vector<std::size_t> prefix(perm.begin(), perm.begin() + static_cast<std::ptrdiff_t>(horizon));
    if (!visited_prefixes.insert(prefix).second) {continue;}

    std::size_t cur = 0U;
    double cost = 0.0;
    bool ok = true;
    for (const std::size_t nxt : prefix) {
      const double w = matrix(cur, nxt);
      if (!std::isfinite(w) || w < 0.0) {
        ok = false;
        break;
      }
      cost += w;
      cur = nxt;
    }
    if (!ok) {continue;}
    ++out.feasible_sequence_count;
    out.feasible = true;
    out.minimum_cost = std::min(out.minimum_cost, cost);
    const std::size_t first = prefix.front();
    const double cur_best = out.first_costs[first];
    const double eps = 1.0e-12 * std::max({1.0, std::abs(cost), std::isfinite(cur_best) ? std::abs(cur_best) : 1.0});
    if (!std::isfinite(cur_best) || cost < cur_best - eps ||
      (std::abs(cost - cur_best) <= eps && prefix < out.best_sequence_per_first[first]))
    {
      out.first_costs[first] = std::min(cur_best, cost);
      out.best_sequence_per_first[first] = prefix;
    }
  } while (std::next_permutation(perm.begin(), perm.end()));

  return out;
}

FullPlancostInput make_input(
  const std::vector<Point2d> & candidate_points,
  Point2d robot_pos = {0.0, 0.0},
  bool heading_valid = true,
  double heading_rad = 0.0,
  std::uint64_t batch_id = 1U,
  std::uint64_t decision_id = 1U)
{
  FullPlancostInput input;
  input.session_id = "v64-core-session";
  input.batch_id = batch_id;
  input.decision_id = decision_id;
  input.snapshot_id = batch_id * 10U + decision_id;
  input.source_revision = std::string(40U, 'a');
  input.frame_id = "map";
  input.epoch = 1U;
  input.geometry = {200U, 200U, 0.05, -5.0, -5.0, 0.0, "map"};
  input.robot_position = robot_pos;
  input.robot_heading_rad = heading_rad;
  input.robot_heading_valid = heading_valid;
  for (std::size_t i = 0U; i < candidate_points.size(); ++i) {
    input.candidates.push_back({i, candidate_points[i]});
  }
  return input;
}

FullPlancostQuery query_from_cost_matrix(const CostMatrix & matrix)
{
  return [&matrix](std::size_t source, std::size_t target, const FullPlancostInput & current) {
      FullPlancostRelationResult r;
      r.query_id = source * 10U + target;
      r.source_node = source;
      r.target_node = target;
      r.session_id = current.session_id;
      r.batch_id = current.batch_id;
      r.frame_id = current.frame_id;
      r.epoch = current.epoch;
      r.action_submitted = true;
      r.action_terminal_confirmed = true;
      r.cleanup_confirmed = true;
      r.identity_verified = true;
      r.verified_start = source == 0U ? current.robot_position : current.candidates.at(source - 1U).position;
      r.verified_goal = current.candidates.at(target - 1U).position;
      const double w = matrix(source, target);
      if (std::isfinite(w) && w >= 0.0) {
        r.status = FullPlancostRelationStatus::PLANNED;
        r.path_length_m = w;
        r.reason = "PLANNED_OK";
      } else {
        r.status = FullPlancostRelationStatus::TRUSTED_UNREACHABLE;
        r.path_length_m = kInfinity;
        r.reason = "TRUSTED_EXPLICIT_UNREACHABLE";
      }
      return r;
    };
}

double sequence_cost(const CostMatrix & matrix, const std::vector<std::size_t> & seq)
{
  if (seq.empty()) {return kInfinity;}
  std::set<std::size_t> seen;
  std::size_t cur = 0U;
  double total = 0.0;
  for (const std::size_t nxt : seq) {
    if (nxt == 0U || nxt > matrix.candidate_count() || !seen.insert(nxt).second) {
      return kInfinity;
    }
    const double w = matrix(cur, nxt);
    if (!std::isfinite(w) || w < 0.0) {return kInfinity;}
    total += w;
    cur = nxt;
  }
  return total;
}

struct TimingComparisonStats
{
  std::size_t sample_count{};
  std::size_t legacy_fixed_total_dp_calls{};
  std::size_t v64_total_dp_calls{};
  double legacy_fixed_total_dp_only_us{};
  double v64_total_dp_only_us{};
  double v64_total_full_plancost_simulated_wall_us{};
  std::size_t legacy_fixed_feasible_count{};
  std::size_t v64_feasible_count{};
};

// Group 1: Independent mathematical reference across dense, sparse, asymmetric,
// tied, zero-length legal edges, and fixed-seed random matrices (M = 1..4).
TimingComparisonStats test_group1_independent_exhaustive_oracle()
{
  std::vector<std::pair<std::string, CostMatrix>> cases;

  // 1) Dense asymmetric M = 4
  {
    CostMatrix c(4U);
    const double raw[5][5] = {
      {0, 2.4, 2.5, 3.1, 4.0},
      {0, 0,   1.7, 5.2, 2.1},
      {0, 3.9, 0,   1.2, 4.4},
      {0, 2.2, 2.8, 0,   1.5},
      {0, 1.9, 3.3, 2.7, 0  }
    };
    for (std::size_t s = 0U; s <= 4U; ++s) {
      for (std::size_t t = 1U; t <= 4U; ++t) {
        if (s != t) {c(s, t) = raw[s][t];}
      }
    }
    cases.emplace_back("dense_asymmetric_m4", c);
  }

  // 2) Sparse directed M = 4 (max depth = 2)
  {
    CostMatrix c(4U);
    c(0U, 1U) = 2.8;
    c(0U, 2U) = 5.1;
    c(0U, 3U) = 8.4;
    c(0U, 4U) = 9.9;
    c(1U, 2U) = 3.6;
    c(1U, 3U) = 8.1;
    c(1U, 4U) = 6.4;
    cases.emplace_back("sparse_depth2_m4", c);
  }

  // 3) Tied exact costs M = 4
  {
    CostMatrix c(4U);
    for (std::size_t s = 0U; s <= 4U; ++s) {
      for (std::size_t t = 1U; t <= 4U; ++t) {
        if (s != t) {c(s, t) = 2.0;}
      }
    }
    cases.emplace_back("all_tied_m4", c);
  }

  // 4) Zero-length legal planned edges M = 3
  {
    CostMatrix c(3U);
    c(0U, 1U) = 0.0;
    c(0U, 2U) = 0.5;
    c(0U, 3U) = 0.0;
    c(1U, 2U) = 0.0;
    c(2U, 3U) = 0.0;
    c(3U, 1U) = 0.25;
    cases.emplace_back("zero_length_edges_m3", c);
  }

  // 5) Fixed-seed random directed matrices across M = 1..4 (480 random instances)
  std::mt19937_64 rng(20261216ULL);
  std::uniform_real_distribution<double> weight_dist(0.0, 15.0);
  std::uniform_real_distribution<double> prob_dist(0.0, 1.0);
  for (std::size_t m = 1U; m <= 4U; ++m) {
    for (std::size_t idx = 0U; idx < 120U; ++idx) {
      const double edge_prob = 0.15 + 0.25 * static_cast<double>(idx % 4U);
      CostMatrix c(m);
      for (std::size_t s = 0U; s <= m; ++s) {
        for (std::size_t t = 1U; t <= m; ++t) {
          if (s == t) {continue;}
          if (prob_dist(rng) < edge_prob) {
            c(s, t) = (idx % 17U == 0U && s == 1U) ? 0.0 :
              std::round(weight_dist(rng) * 10000.0) / 10000.0;
          }
        }
      }
      cases.emplace_back("rand_m" + std::to_string(m) + "_" + std::to_string(idx), c);
    }
  }

  const std::vector<FullPlancostMode> modes = {
    FullPlancostMode::DP,
    FullPlancostMode::DISTANCE_ADVANTAGE,
    FullPlancostMode::DIRECTION,
    FullPlancostMode::DISTANCE_AND_DIRECTION
  };

  TimingComparisonStats timing{};

  for (const auto & [label, matrix] : cases) {
    const std::size_t m = matrix.candidate_count();
    std::vector<Point2d> pts;
    for (std::size_t i = 1U; i <= m; ++i) {
      pts.push_back({1.5 * static_cast<double>(i), 0.7 * static_cast<double>((i * 2U) % 5U) - 0.8});
    }
    const auto input = make_input(pts, {0.2, -0.1}, true, 0.35);

    // Precompute independent exhaustive layers for k = 1..m
    std::vector<ExhaustiveLayerOracle> layers(m + 1U);
    for (std::size_t k = 1U; k <= m; ++k) {
      layers[k] = solve_layer_by_permutation_enumeration(matrix, k);
    }

    for (std::size_t k_max = 1U; k_max <= 4U; ++k_max) {
      const std::size_t h = std::min(k_max, m);
      std::size_t expected_k_star = 0U;
      for (std::size_t k = h; k > 0U; --k) {
        if (layers[k].feasible) {
          expected_k_star = k;
          break;
        }
      }

      // Benchmark fixed-H DP vs V6.4 MAX_FEASIBLE_EXACT_K_V1 on the exact same input
      if (k_max == 3U) {
        ++timing.sample_count;
        const auto t0 = std::chrono::steady_clock::now();
        const auto fixed_comp = compute_first_target_competition(matrix, h);
        std::size_t fixed_calls = 1U;
        if (fixed_comp.has_exact_k_sequence) {
          ++timing.legacy_fixed_feasible_count;
          (void)compute_fixed_first_sequence(matrix, h, fixed_comp.selected_first);
          ++fixed_calls;
        }
        const auto t1 = std::chrono::steady_clock::now();
        timing.legacy_fixed_total_dp_calls += fixed_calls;
        timing.legacy_fixed_total_dp_only_us +=
          std::chrono::duration<double, std::micro>(t1 - t0).count();
      }

      for (const auto mode : modes) {
        FullPlancostConfig cfg;
        cfg.planning_horizon = k_max;
        cfg.mode = mode;
        cfg.relative_cost_slack = 0.10;
        cfg.orientation_weight = 0.20;

        const auto t_v0 = std::chrono::steady_clock::now();
        const auto res = run_full_plancost(input, cfg, query_from_cost_matrix(matrix));
        const auto t_v1 = std::chrono::steady_clock::now();

        if (k_max == 3U && mode == FullPlancostMode::DISTANCE_AND_DIRECTION) {
          timing.v64_total_dp_calls += res.dp_solve_calls;
          timing.v64_total_dp_only_us += res.dp_compute_time_ms * 1000.0;
          timing.v64_total_full_plancost_simulated_wall_us +=
            std::chrono::duration<double, std::micro>(t_v1 - t_v0).count();
          if (res.status == FullPlancostDecisionStatus::DECISION_SELECTED) {
            ++timing.v64_feasible_count;
          }
        }

        assert(res.horizon_policy == "MAX_FEASIBLE_EXACT_K_V1");
        assert(res.configured_horizon == k_max);
        assert(res.batch_horizon_cap == h);
        assert(res.horizon_clamped_by_candidate_count == (h < k_max));
        assert(res.submitted_queries == m * m);

        if (expected_k_star == 0U) {
          assert(res.status == FullPlancostDecisionStatus::NO_SAFE_TARGET);
          assert(res.reason == "NO_EXACT_K_SEQUENCE:ALL_POSITIVE_HORIZONS_INFEASIBLE");
          assert(res.effective_horizon == 0U);
          assert(!res.solved_horizon.has_value());
          assert(res.selected_first == 0U);
          assert(res.selected_sequence.empty());
          assert(res.horizon_attempts.size() == h);
          for (std::size_t idx = 0U; idx < h; ++idx) {
            assert(res.horizon_attempts[idx].horizon == h - idx);
            assert(!res.horizon_attempts[idx].feasible);
          }
        } else {
          assert(res.status == FullPlancostDecisionStatus::DECISION_SELECTED);
          assert(res.effective_horizon == expected_k_star);
          assert(res.solved_horizon.has_value() && *res.solved_horizon == expected_k_star);
          assert(res.horizon_shortened_by_infeasibility == (expected_k_star < h));
          assert(res.horizon_attempts.size() == (h - expected_k_star + 1U));

          for (std::size_t idx = 0U; idx < res.horizon_attempts.size(); ++idx) {
            const std::size_t layer_k = h - idx;
            const auto & att = res.horizon_attempts[idx];
            assert(att.horizon == layer_k);
            assert(att.feasible == layers[layer_k].feasible);
            assert(approx_eq(att.minimum_cost, layers[layer_k].minimum_cost));
            assert(att.first_target_costs.size() == m);
            for (std::size_t f = 1U; f <= m; ++f) {
              assert(approx_eq(att.first_target_costs[f - 1U], layers[layer_k].first_costs[f]));
            }
          }

          assert(res.selected_first >= 1U && res.selected_first <= m);
          assert(res.selected_sequence.size() == expected_k_star);
          assert(res.selected_sequence.front() == res.selected_first);
          const double actual_seq_cost = sequence_cost(matrix, res.selected_sequence);
          assert(std::isfinite(actual_seq_cost));
          assert(approx_eq(actual_seq_cost, layers[expected_k_star].first_costs[res.selected_first]));

          if (mode == FullPlancostMode::DP) {
            assert(approx_eq(actual_seq_cost, layers[expected_k_star].minimum_cost));
          } else {
            const double band_limit = (1.0 + cfg.relative_cost_slack) *
              layers[expected_k_star].minimum_cost + 1.0e-9;
            assert(actual_seq_cost <= band_limit);
          }
        }
      }
    }
  }
  return timing;
}

// Group 2: Horizon boundary tests (M=4 depth 4->stops at 3, depth 2, depth 1, depth 0;
// M=1, M=2 clamping; M=0 & K_max=0; cross-round 2->3 recovery; rebuild M change; exact-H equivalence).
void test_group2_horizon_boundaries()
{
  const std::vector<Point2d> pts4 = {{2.0, 0.0}, {2.0, 2.0}, {0.0, 2.0}, {-2.0, 2.0}};
  const auto in4 = make_input(pts4, {0.0, 0.0}, true, 0.0);
  FullPlancostConfig cfg;
  cfg.planning_horizon = 3U;
  cfg.mode = FullPlancostMode::DP;

  // 1) M=4, 4-step path exists, K_max=3 -> stops immediately at k*=3 (does NOT visit 4)
  {
    CostMatrix c(4U);
    for (std::size_t s = 0U; s <= 4U; ++s) {
      for (std::size_t t = 1U; t <= 4U; ++t) {
        if (s != t) {c(s, t) = 1.0 + 0.1 * static_cast<double>(s + t);}
      }
    }
    const auto res = run_full_plancost(in4, cfg, query_from_cost_matrix(c));
    assert(res.status == FullPlancostDecisionStatus::DECISION_SELECTED);
    assert(res.configured_horizon == 3U);
    assert(res.batch_horizon_cap == 3U);
    assert(res.effective_horizon == 3U);
    assert(res.solved_horizon == std::optional<std::size_t>(3U));
    assert(!res.horizon_clamped_by_candidate_count);
    assert(!res.horizon_shortened_by_infeasibility);
    assert(res.horizon_shortening_reason == "NONE");
    assert(res.horizon_attempts.size() == 1U);
    assert(res.horizon_attempts[0].horizon == 3U && res.horizon_attempts[0].feasible);
    assert(res.selected_sequence.size() == 3U);

    // Exact-H equivalence with compute_first_target_competition(c, 3)
    const auto exact3 = compute_first_target_competition(c, 3U);
    assert(res.selected_first == exact3.selected_first);
    assert(res.selected_sequence == exact3.selected_sequence);
  }

  // 2) M=4, K_max=3, max depth = 2 -> attempts [3(false), 2(true)], k*=2
  {
    CostMatrix c(4U);
    c(0U, 1U) = 2.0; c(0U, 2U) = 3.0; c(0U, 3U) = 4.0; c(0U, 4U) = 5.0;
    c(1U, 3U) = 1.5;
    const auto res = run_full_plancost(in4, cfg, query_from_cost_matrix(c));
    assert(res.status == FullPlancostDecisionStatus::DECISION_SELECTED);
    assert(res.batch_horizon_cap == 3U);
    assert(res.effective_horizon == 2U);
    assert(res.solved_horizon == std::optional<std::size_t>(2U));
    assert(!res.horizon_clamped_by_candidate_count);
    assert(res.horizon_shortened_by_infeasibility);
    assert(res.horizon_shortening_reason == "EXACT_H_INFEASIBLE_SHORTENED_TO_MAX_FEASIBLE_K");
    assert(res.horizon_attempts.size() == 2U);
    assert(res.horizon_attempts[0].horizon == 3U && !res.horizon_attempts[0].feasible);
    assert(res.horizon_attempts[1].horizon == 2U && res.horizon_attempts[1].feasible);
    assert((res.selected_sequence == std::vector<std::size_t>{1U, 3U}));

    // Cross-round recovery: next round on same config with full connectivity recovers to k*=3
    CostMatrix c_next(4U);
    for (std::size_t s = 0U; s <= 4U; ++s) {
      for (std::size_t t = 1U; t <= 4U; ++t) {
        if (s != t) {c_next(s, t) = 2.0;}
      }
    }
    const auto res_next = run_full_plancost(
      make_input(pts4, {0.5, 0.0}, true, 0.0, 2U, 2U), cfg, query_from_cost_matrix(c_next));
    assert(res_next.status == FullPlancostDecisionStatus::DECISION_SELECTED);
    assert(cfg.planning_horizon == 3U);
    assert(res_next.configured_horizon == 3U);
    assert(res_next.effective_horizon == 3U);
    assert(res_next.solved_horizon == std::optional<std::size_t>(3U));
    assert(!res_next.horizon_shortened_by_infeasibility);
    assert(res_next.horizon_shortening_reason == "NONE");
  }

  // 3) M=4, K_max=3, max depth = 1 -> attempts [3(false), 2(false), 1(true)], k*=1
  {
    CostMatrix c(4U);
    c(0U, 2U) = 4.2;
    c(0U, 4U) = 2.9;
    const auto res = run_full_plancost(in4, cfg, query_from_cost_matrix(c));
    assert(res.status == FullPlancostDecisionStatus::DECISION_SELECTED);
    assert(res.effective_horizon == 1U);
    assert(res.solved_horizon == std::optional<std::size_t>(1U));
    assert(res.horizon_attempts.size() == 3U);
    assert((res.selected_sequence == std::vector<std::size_t>{4U}));
  }

  // 4) M=4, K_max=3, all positive horizons infeasible (inter-candidate edges exist, 0->i all inf)
  {
    CostMatrix c(4U);
    c(1U, 2U) = 1.0; c(2U, 3U) = 1.0; c(3U, 4U) = 1.0;
    const auto res = run_full_plancost(in4, cfg, query_from_cost_matrix(c));
    assert(res.status == FullPlancostDecisionStatus::NO_SAFE_TARGET);
    assert(res.reason == "NO_EXACT_K_SEQUENCE:ALL_POSITIVE_HORIZONS_INFEASIBLE");
    assert(res.effective_horizon == 0U);
    assert(!res.solved_horizon.has_value());
    assert(res.horizon_shortened_by_infeasibility);
    assert(res.horizon_shortening_reason == "ALL_POSITIVE_HORIZONS_INFEASIBLE");
    assert(res.horizon_attempts.size() == 3U);
    assert(res.selected_first == 0U);
    assert(res.selected_sequence.empty());
  }

  // 5) M=1 and M=2 truncation vs infeasibility distinction
  {
    CostMatrix c1(1U);
    c1(0U, 1U) = 3.25;
    const auto res1 = run_full_plancost(make_input({{3.25, 0.0}}), cfg, query_from_cost_matrix(c1));
    assert(res1.status == FullPlancostDecisionStatus::DECISION_SELECTED);
    assert(res1.configured_horizon == 3U);
    assert(res1.batch_horizon_cap == 1U);
    assert(res1.effective_horizon == 1U);
    assert(res1.horizon_clamped_by_candidate_count);
    assert(!res1.horizon_shortened_by_infeasibility);
    assert(res1.horizon_shortening_reason == "CANDIDATE_COUNT_BELOW_K_MAX");
    assert(res1.horizon_attempts.size() == 1U);

    CostMatrix c2_short(2U);
    c2_short(0U, 1U) = 2.0;
    c2_short(0U, 2U) = 1.5;
    // 1->2 and 2->1 both unreachable -> H=2 clamped AND shortened to k*=1
    const auto res2 = run_full_plancost(
      make_input({{2.0, 0.0}, {0.0, 1.5}}), cfg, query_from_cost_matrix(c2_short));
    assert(res2.status == FullPlancostDecisionStatus::DECISION_SELECTED);
    assert(res2.configured_horizon == 3U);
    assert(res2.batch_horizon_cap == 2U);
    assert(res2.effective_horizon == 1U);
    assert(res2.horizon_clamped_by_candidate_count);
    assert(res2.horizon_shortened_by_infeasibility);
    assert(res2.horizon_shortening_reason == "CANDIDATE_COUNT_BELOW_K_MAX_AND_EXACT_H_INFEASIBLE");
    assert(res2.horizon_attempts.size() == 2U);
  }

  // 6) M=0 and K_max=0 rejected cleanly
  {
    bool threw_empty = false;
    try {
      (void)run_full_plancost(make_input({}), cfg, query_from_cost_matrix(CostMatrix(1U)));
    } catch (const std::invalid_argument &) {
      threw_empty = true;
    }
    assert(threw_empty);

    bool threw_zero_k = false;
    FullPlancostConfig zero_cfg = cfg;
    zero_cfg.planning_horizon = 0U;
    try {
      (void)run_full_plancost(in4, zero_cfg, query_from_cost_matrix(CostMatrix(4U)));
    } catch (const std::invalid_argument &) {
      threw_zero_k = true;
    }
    assert(threw_zero_k);
  }

  // 7) Internal geometry rebuild changing M from 4 -> 2 recomputes H and clears stale attempts
  {
    CostMatrix c4(4U);
    for (std::size_t s = 0U; s <= 4U; ++s) {
      for (std::size_t t = 1U; t <= 4U; ++t) {if (s != t) {c4(s, t) = 2.0;}}
    }
    CostMatrix c2(2U);
    c2(0U, 1U) = 1.8; c2(0U, 2U) = 2.4; c2(1U, 2U) = 1.2; c2(2U, 1U) = 1.9;

    std::size_t call_idx = 0U;
    bool rebuilt = false;
    auto query_fn = [&](std::size_t s, std::size_t t, const FullPlancostInput & cur) {
        ++call_idx;
        if (cur.candidates.size() == 4U) {
          return query_from_cost_matrix(c4)(s, t, cur);
        }
        return query_from_cost_matrix(c2)(s, t, cur);
      };
    auto probe_fn = [&]() {
        RollingDecisionValidity v;
        v.frozen_geometry = {200U, 200U, 0.05, -5.0, -5.0, 0.0, "map"};
        v.current_geometry = (!rebuilt && call_idx >= 5U) ?
          RollingGeometry{240U, 220U, 0.05, -5.0, -5.0, 0.0, "map"} :
          (rebuilt ? RollingGeometry{240U, 220U, 0.05, -5.0, -5.0, 0.0, "map"} : v.frozen_geometry);
        if (rebuilt) {
          v.frozen_geometry = v.current_geometry;
        }
        return v;
      };
    auto refresh_fn = [&]() -> std::optional<FullPlancostInput> {
        rebuilt = true;
        auto fresh = make_input({{1.8, 0.0}, {2.4, 1.0}}, {0.0, 0.0}, true, 0.0, 2U, 1U);
        fresh.geometry = {240U, 220U, 0.05, -5.0, -5.0, 0.0, "map"};
        return fresh;
      };
    const auto res = run_full_plancost(in4, cfg, query_fn, probe_fn, refresh_fn, []() {return true;});
    assert(res.status == FullPlancostDecisionStatus::DECISION_SELECTED);
    assert(res.geometry_rebuild_count == 1U);
    assert(res.discarded_query_count == 5U);
    assert(res.actually_submitted_query_count == 5U + 4U);
    assert(res.candidate_count == 2U);
    assert(res.batch_horizon_cap == 2U);
    assert(res.effective_horizon == 2U);
    assert(res.solved_horizon == std::optional<std::size_t>(2U));
    assert(res.horizon_clamped_by_candidate_count);
    assert(!res.horizon_shortened_by_infeasibility);
    assert((res.selected_sequence == std::vector<std::size_t>{1U, 2U}));
  }
}

// Group 3: DA and direction scoring at shortened layer k* across all 4 production modes.
void test_group3_da_and_direction_on_shortened_horizon()
{
  // Hand-crafted M=4, K_max=3 -> H=3 is infeasible, k*=2 is feasible!
  // Robot at (0, 0), heading = 0 rad (+x direction).
  // Candidates:
  //   1: (0.0, 3.0)  -> angle = +pi/2 -> cos = 0.0
  //   2: (4.0, 0.0)  -> angle = 0     -> cos = 1.0
  //   3: (-3.0, 0.0) -> angle = pi    -> cos = -1.0
  //   4: (0.0, -3.0) -> angle = -pi/2 -> cos = 0.0
  //
  // Directed edges (only 0->1..4, 1->4, 2->4, 3->4 are finite; node 4 has NO outgoing edges,
  // so max simple path length from 0 is k*=2):
  //   0->1 = 3.0,  1->4 = 7.0   => C_2(1) = 10.0  (minimum C_2 = 10.0, band <= 11.0)
  //   0->2 = 4.0,  2->4 = 6.5   => C_2(2) = 10.5  (in band: 10.5 <= 11.0)
  //   0->3 = 2.0,  3->4 = 10.0  => C_2(3) = 12.0  (OUT of band: 12.0 > 11.0, even though huge DA=8.0)
  //   0->4 = 1.0,  no 4->j      => C_2(4) = +inf  (feasible ONLY at shorter layer k=1 with C_1(4)=1.0,
  //                                                MUST BE EXCLUDED at k*=2!)
  //
  // At k*=2, in-band candidates are {1, 2}:
  //   distance_normalizer_m = max(direct(1), direct(2)) = max(3.0, 4.0) = 4.0
  //   Candidate 1: finite outgoing from 1 is {1->4 = 7.0} -> mean_ref = 7.0,
  //     DA(1) = 7.0 - 3.0 = 4.0, norm_DA(1) = 4.0 / 4.0 = 1.0, cos(1) = 0.0
  //   Candidate 2: finite outgoing from 2 is {2->4 = 6.5} -> mean_ref = 6.5,
  //     DA(2) = 6.5 - 4.0 = 2.5, norm_DA(2) = 2.5 / 4.0 = 0.625, cos(2) = 1.0
  //
  // If we instead set 2->4 = 6.5 AND add NO other outgoing from 2? Wait: we want DA or DIRECTION
  // to flip pure DP (which picks 1 because 10.0 < 10.5)!
  // Let's check scores if:
  //   1->4 = 5.0, 0->1 = 5.0 => C_2(1) = 10.0 (pure DP winner!)
  //     direct(1) = 5.0, mean_ref(1) = 5.0 => DA(1) = 0.0, norm_DA(1) = 0.0, cos(1) = 0.0
  //     DA_DIR score(1) = 0.0 + 0.2 * 0.0 = 0.0
  //   2->4 = 6.5, 0->2 = 4.0 => C_2(2) = 10.5 (in 10% band <= 11.0!)
  //     direct(2) = 4.0, mean_ref(2) = 6.5 => DA(2) = 2.5
  //     normalizer = max(direct(1)=5.0, direct(2)=4.0) = 5.0
  //     norm_DA(2) = 2.5 / 5.0 = 0.5, cos(2) = 1.0
  //     DA_only score(2) = 0.5 > 0.0 => picks 2, sequence [2, 4]!
  //     DIR_only score(2) = 1.0 > 0.0 => picks 2, sequence [2, 4]!
  //     DA_DIR score(2) = 0.5 + 0.2 * 1.0 = 0.7 > 0.0 => picks 2, sequence [2, 4]!
  //   3: at (3.0, 0.0) (cos = +1.0!), 0->3 = 1.5, 3->4 = 11.0 => C_2(3) = 12.5 > 11.0 (OUT OF BAND!
  //     Would have DA = 9.5 and cos = 1.0, must be excluded!)
  //   4: at (2.0, 0.0) (cos = +1.0!), 0->4 = 0.8, no outgoing => C_2(4) = inf (only k=1 feasible,
  //     must be excluded from k*=2!)

  // Note: build_candidate_pool_snapshot orders pool entries by ascending Euclidean distance from robot!
  // So place candidates at increasing Euclidean distances from (0, 0) so pool order 1..4 == input order:
  //   1: (2.0, 0.0) [dist 2.0, +x, cos = +1.0] -- wait: make 1 on +y so cos(1) = 0.0:
  //      1: (0.0, 2.0)  [dist 2.0, cos = 0.0]
  //      2: (3.0, 0.0)  [dist 3.0, cos = +1.0]
  //      3: (4.0, 0.0)  [dist 4.0, cos = +1.0, out of band]
  //      4: (5.0, 0.0)  [dist 5.0, cos = +1.0, only k=1 feasible]
  CostMatrix mat(4U);
  mat(0U, 1U) = 5.0; mat(1U, 4U) = 5.0;
  mat(0U, 2U) = 4.0; mat(2U, 4U) = 6.5;
  mat(0U, 3U) = 1.5; mat(3U, 4U) = 11.0;
  mat(0U, 4U) = 0.8;

  const std::vector<Point2d> pts = {
    {0.0, 2.0},   // 1: +y (cos = 0, Euclidean dist 2.0 -> pool slot 1)
    {3.0, 0.0},   // 2: +x (cos = 1, Euclidean dist 3.0 -> pool slot 2)
    {4.0, 0.0},   // 3: +x (cos = 1, Euclidean dist 4.0 -> pool slot 3, out of band)
    {5.0, 0.0}    // 4: +x (cos = 1, Euclidean dist 5.0 -> pool slot 4, only k=1 feasible)
  };

  auto make_oracle_for_matrix = [&](
    const CostMatrix & c, const std::vector<Point2d> & cand_pts,
    bool heading_valid, double heading_rad)
  {
    struct MatrixOracle final : public DecisionOracle
    {
      SteadyTimePoint clock{std::chrono::steady_clock::now()};
      std::optional<DecisionFreezeInput> freeze;
      CostMatrix costs{1U};
      MotionHeadingObservation heading;

      SteadyTimePoint now() const override {return clock;}
      std::optional<DecisionFreezeInput> acquire_initial_freeze() override {return freeze;}
      RefreezeAcquireResult acquire_refreeze(const FrozenSourceIdentity &, SteadyTimePoint) override
      {
        return {};
      }
      RefreezeActivationResult activate_refreeze(const FrozenSourceIdentity &, SteadyTimePoint) override
      {
        return {};
      }
      OracleCurrencyObservation observe_currency(const FrozenSourceIdentity &, SteadyTimePoint) override
      {
        return {};
      }
      std::map<Edge, RiskEligibility> observe_risks(const FrozenSourceIdentity &, SteadyTimePoint) override
      {
        return {};
      }
      MotionHeadingObservation observe_motion_heading(
        const FrozenSourceIdentity &, SteadyTimePoint) override
      {
        return heading;
      }
      OracleQueryResponse submit_query(
        const Edge & edge, const FrozenSourceIdentity & id, SteadyTimePoint at) override
      {
        OracleQueryResponse r;
        r.state = OracleQueryState::COMPLETED;
        r.query_submitted = true;
        r.query_finished = true;
        r.contract_valid = true;
        r.identity_verified = true;
        r.source_identity = id;
        r.query_id = edge.source * 10U + edge.target;
        r.verified_edge = edge;
        r.verified_session_id = id.candidate_session_id;
        r.verified_batch_id = id.candidate_batch_id;
        r.verified_frame_id = "map";
        r.verified_epoch = id.map_epoch;
        r.submitted_at = at;
        r.completed_at = at + std::chrono::milliseconds(1);
        r.cleanup = OracleCleanupStatus::CONFIRMED;
        const double w = costs(edge.source, edge.target);
        if (std::isfinite(w)) {
          r.original_b3_status = OracleB3Status::SUCCESS;
          r.failure_kind = OracleFailureKind::NONE;
          r.admission_kind = AdmissionKind::B3_CURRENT;
          r.admitted_cost = w;
          r.physical_path_length_m = w;
          r.reason = "OK";
        } else {
          r.original_b3_status = OracleB3Status::FAILURE;
          r.failure_kind = OracleFailureKind::TRUSTED_EXPLICIT_UNREACHABLE;
          r.admission_kind = AdmissionKind::NO_RESULT;
          r.reason = "NO_VALID_PATH_208";
        }
        return r;
      }
    };

    auto oracle = std::make_unique<MatrixOracle>();
    oracle->costs = c;
    oracle->heading = {heading_rad, heading_valid, heading_valid ? "TEST_VALID" : "TEST_EMPTY", 0.0};

    FrozenSourceIdentity id;
    id.run_id = 1U;
    id.decision_id = 1U;
    id.freeze_id = 1U;
    id.joint_snapshot_id = 1U;
    id.candidate_pool_snapshot_id = 1U;
    id.map_snapshot_id = 1U;
    id.map_epoch = 1U;
    id.candidate_session_id = "v64-cycle-session";
    id.candidate_batch_id = 1U;
    id.source_revision = std::string(40U, 'c');
    id.planner = {"/compute_path_to_pose", "GridBased", true, "cfg", "test", 1U};

    CandidatePoolBuildRequest preq;
    preq.candidate_pool_snapshot_id = 1U;
    preq.map_frame_id = "map";
    preq.map_geometry = {200U, 200U, 0.05, {-5.0, -5.0}, 0.0};
    preq.robot_pose = {{0.0, 0.0}, 0.0, "map", 10, "test", 1U};
    preq.batch_metadata.source_kind = CandidateSourceKind::SYNTHETIC;
    preq.batch_metadata.source_label = "synthetic";
    preq.batch_metadata.schema_version = 1U;
    preq.batch_metadata.source_revision = id.source_revision;
    preq.batch_metadata.session_id = id.candidate_session_id;
    preq.batch_metadata.batch_id = id.candidate_batch_id;
    preq.batch_metadata.parameter_fingerprint = 7U;
    preq.batch_metadata.processing_mode = CandidateProcessingMode::NORMAL;
    preq.batch_metadata.suppression_status = SuppressionFilterStatus::CONFIRMED_FILTERED;
    preq.max_candidates = cand_pts.size();
    preq.parameter_version = 9U;
    preq.unified_cost = {1.0, 0.0, 1.0, EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED, 0.0, 0.0, 1.0e-9};
    preq.map_association.status = SourceAssociationStatus::NOT_VERIFIED;
    for (std::size_t i = 0U; i < cand_pts.size(); ++i) {
      CandidateInput c_in;
      c_in.source_index = i;
      c_in.source_id = "cand_" + std::to_string(i);
      c_in.centroid = cand_pts[i];
      c_in.center_point = cand_pts[i];
      c_in.goal_point = cand_pts[i];
      c_in.frontier_size = 10;
      c_in.source_frame_id = "map";
      c_in.source_kind = CandidateSourceKind::SYNTHETIC;
      c_in.processing_mode = CandidateProcessingMode::NORMAL;
      c_in.suppression_status = SuppressionFilterStatus::CONFIRMED_FILTERED;
      preq.candidates.push_back(c_in);
    }
    const auto built_pool = build_candidate_pool_snapshot(preq);
    assert(built_pool.status == CandidatePoolBuildStatus::VALID && built_pool.snapshot != nullptr);

    oracle->freeze.emplace(DecisionFreezeInput{id, *built_pool.snapshot});
    return oracle;
  };

  struct ModeExpectation
  {
    QuerySelectionPolicy policy;
    std::size_t expected_first;
    std::vector<std::size_t> expected_seq;
    double expected_score_2;
  };
  const std::vector<ModeExpectation> mode_cases = {
    {QuerySelectionPolicy::FULL_PLANCOST_DP_V1, 1U, {1U, 4U}, -10.5},
    {QuerySelectionPolicy::FULL_PLANCOST_DA_V1, 2U, {2U, 4U}, 0.5},
    {QuerySelectionPolicy::FULL_PLANCOST_DIRECTION_V1, 2U, {2U, 4U}, 1.0},
    {QuerySelectionPolicy::FULL_PLANCOST_DA_DIRECTION_V1, 2U, {2U, 4U}, 0.7},
  };

  for (const auto & mc : mode_cases) {
    auto oracle = make_oracle_for_matrix(mat, pts, true, 0.0);
    DecisionCycleConfig dcfg;
    dcfg.horizon = 3U;
    dcfg.full_plancost_rolling_decision = true;
    dcfg.query_selection_policy = mc.policy;
    dcfg.relative_cost_slack = 0.10;
    dcfg.orientation_weight = 0.20;

    const auto res = run_full_plancost_rolling_decision(*oracle, dcfg, 1U);
    assert(res.selection_status == DecisionSelectionStatus::ONLINE_SELECTED);
    assert(res.full_plancost_status == FullPlancostDecisionStatus::DECISION_SELECTED);
    assert(res.horizon_policy == "MAX_FEASIBLE_EXACT_K_V1");
    assert(res.configured_horizon == 3U);
    assert(res.batch_horizon_cap == 3U);
    assert(res.effective_horizon == 2U);
    assert(res.solved_horizon == std::optional<std::size_t>(2U));
    assert(res.horizon_shortened_by_infeasibility);
    assert(res.submitted_q == 16U);
    assert(res.selected_first == std::optional<std::size_t>(mc.expected_first));
    assert(res.selected_sequence == mc.expected_seq);

    // Check solved_layer_first_targets:
    // - In DP mode, in_cost_band marks exact-minimum DP winners ({1} with 10.0)
    // - In DA / DIRECTION / DA_DIRECTION modes, in_cost_band marks (1 + 0.10)*10.0 <= 11.0 ({1, 2}),
    //   while 3 (12.5) is out of band and 4 (+inf) is infeasible at k*=2!
    assert(res.solved_layer_first_targets.size() == 4U);
    assert(res.solved_layer_first_targets[0].in_cost_band);
    assert(approx_eq(res.solved_layer_first_targets[0].fixed_first_cost, 10.0));
    assert(approx_eq(res.solved_layer_first_targets[1].fixed_first_cost, 10.5));
    if (mc.policy == QuerySelectionPolicy::FULL_PLANCOST_DP_V1) {
      assert(!res.solved_layer_first_targets[1].in_cost_band);
    } else {
      assert(res.solved_layer_first_targets[1].in_cost_band);
    }
    assert(!res.solved_layer_first_targets[2].in_cost_band);
    assert(res.solved_layer_first_targets[2].feasible_at_solved_horizon);
    assert(approx_eq(res.solved_layer_first_targets[2].fixed_first_cost, 12.5));
    assert(!res.solved_layer_first_targets[3].feasible_at_solved_horizon);
    assert(!res.solved_layer_first_targets[3].in_cost_band);
    assert(!std::isfinite(res.solved_layer_first_targets[3].fixed_first_cost));

    if (mc.policy != QuerySelectionPolicy::FULL_PLANCOST_DP_V1) {
      assert(approx_eq(res.solved_layer_first_targets[1].distance_advantage_m, 2.5));
      assert(approx_eq(res.solved_layer_first_targets[1].direction_cos, 1.0));
      assert(approx_eq(res.solved_layer_first_targets[1].combined_score, mc.expected_score_2));
    }
  }

  // k* = 1 with zero outgoing edges between candidates:
  // DA is 0 for every in-band candidate (mean_ref == direct), NOT a greedy nearest-point shortcut!
  // Let C_1(1) = 4.0 (at (0, 4), cos=0), C_1(2) = 4.2 (at (4.2, 0), cos=1, within 10% band <= 4.4),
  // C_1(3) = 5.0 (out of band). Because DA(1)=0 and DA(2)=0:
  //   - DA_V1 ties on combined_score=0 -> tie-breaker picks lower fixed_first_cost -> first=1 (4.0)!
  //   - DA_DIRECTION_V1 gives score(2)=0 + 0.2*1.0 = 0.2 > score(1)=0 -> picks first=2 (4.2)!
  {
    CostMatrix c_k1(3U);
    c_k1(0U, 1U) = 4.0;
    c_k1(0U, 2U) = 4.2;
    c_k1(0U, 3U) = 5.0;
    const std::vector<Point2d> pts_k1 = {{0.0, 4.0}, {4.2, 0.0}, {5.0, 0.0}};

    auto oracle_da = make_oracle_for_matrix(c_k1, pts_k1, true, 0.0);
    DecisionCycleConfig cfg_da;
    cfg_da.horizon = 3U;
    cfg_da.full_plancost_rolling_decision = true;
    cfg_da.query_selection_policy = QuerySelectionPolicy::FULL_PLANCOST_DA_V1;
    const auto res_da = run_full_plancost_rolling_decision(*oracle_da, cfg_da, 2U);
    assert(res_da.effective_horizon == 1U);
    assert(res_da.selected_first == std::optional<std::size_t>(1U));
    assert(approx_eq(*res_da.selected_distance_advantage_m, 0.0));

    auto oracle_dadir = make_oracle_for_matrix(c_k1, pts_k1, true, 0.0);
    DecisionCycleConfig cfg_dadir = cfg_da;
    cfg_dadir.query_selection_policy = QuerySelectionPolicy::FULL_PLANCOST_DA_DIRECTION_V1;
    const auto res_dadir = run_full_plancost_rolling_decision(*oracle_dadir, cfg_dadir, 3U);
    assert(res_dadir.effective_horizon == 1U);
    assert(res_dadir.selected_first == std::optional<std::size_t>(2U));
    assert(approx_eq(*res_dadir.selected_distance_advantage_m, 0.0));
    assert(approx_eq(*res_dadir.selected_direction_cos, 1.0));
    assert(approx_eq(*res_dadir.selected_combined_score, 0.2));

    // Invalid motion heading -> direction_cos is neutral 0.0 -> tie broken by lower cost -> first=1,
    // and identical fixed_first_cost ties broken by smaller index!
    auto oracle_no_hdg = make_oracle_for_matrix(c_k1, pts_k1, false, 1.23);
    const auto res_no_hdg = run_full_plancost_rolling_decision(*oracle_no_hdg, cfg_dadir, 4U);
    assert(res_no_hdg.selected_first == std::optional<std::size_t>(1U));
    assert(approx_eq(*res_no_hdg.selected_direction_cos, 0.0));

    CostMatrix c_tie(2U);
    c_tie(0U, 1U) = 4.0;
    c_tie(0U, 2U) = 4.0;
    auto oracle_tie = make_oracle_for_matrix(c_tie, {{0.0, 4.0}, {4.0, 0.0}}, false, 0.0);
    const auto res_tie = run_full_plancost_rolling_decision(*oracle_tie, cfg_dadir, 5U);
    assert(res_tie.selected_first == std::optional<std::size_t>(1U));
  }
}

// Group 4: Safety gates, inter-layer deadline/cancel, content update acceptance, and query budgets.
void test_group4_safety_and_budgets()
{
  const std::vector<Point2d> pts4 = {{2.0, 0.0}, {2.0, 2.0}, {0.0, 2.0}, {-2.0, 2.0}};
  const auto in4 = make_input(pts4, {0.0, 0.0}, true, 0.0);
  FullPlancostConfig cfg;
  cfg.planning_horizon = 3U;
  cfg.mode = FullPlancostMode::DISTANCE_AND_DIRECTION;

  CostMatrix depth2(4U);
  depth2(0U, 1U) = 2.0; depth2(0U, 2U) = 3.0; depth2(0U, 3U) = 4.0; depth2(0U, 4U) = 5.0;
  depth2(1U, 2U) = 1.5;

  // 1) Finite 0->i edges exist, but one inter-candidate edge is UNKNOWN (e.g. untrusted planner failure)
  //    -> PARTIAL_MATRIX_UNUSABLE, zero shortening, effective_horizon == 0, no target!
  {
    auto q = [&](std::size_t s, std::size_t t, const FullPlancostInput & cur) {
        auto r = query_from_cost_matrix(depth2)(s, t, cur);
        if (s == 3U && t == 4U) {
          r.status = FullPlancostRelationStatus::UNKNOWN;
          r.path_length_m = kInfinity;
          r.reason = "UNTRUSTED_PLANNER_TIMEOUT";
        }
        return r;
      };
    const auto res = run_full_plancost(in4, cfg, q);
    assert(res.status == FullPlancostDecisionStatus::PARTIAL_MATRIX_UNUSABLE);
    assert(res.reason == "PARTIAL_MATRIX_UNUSABLE:UNKNOWN_RELATION");
    assert(res.effective_horizon == 0U);
    assert(!res.solved_horizon.has_value());
    assert(res.horizon_attempts.empty());
    assert(res.selected_first == 0U);
    assert(res.selected_sequence.empty());
    assert(res.submitted_queries == 16U);
  }

  // 2) Inter-layer deadline/cancel triggers AFTER k=3 infeasible attempt and BEFORE k=2 attempt
  //    -> PLANNER_TEMPORARY_FAILURE (or SAFETY_BLOCKED if cleanup fails), effective_horizon == 0!
  {
    bool deadline_hit = false;
    std::size_t stop_checks = 0U;
    // Pre-loop check: 1; per-relation pre & post for 16 relations: 32 -> total 33 checks before DP.
    // Inter-layer check between k=3 and k=2 is check #34!
    auto stop_fn = [&]() {
        ++stop_checks;
        if (stop_checks == 34U) {deadline_hit = true;}
        return deadline_hit;
      };
    const auto res = run_full_plancost(
      in4, cfg, query_from_cost_matrix(depth2), {}, {}, []() {return true;}, stop_fn);
    assert(res.status == FullPlancostDecisionStatus::PLANNER_TEMPORARY_FAILURE);
    assert(res.reason == "DECISION_DEADLINE_OR_STOP_EXCEEDED");
    assert(res.horizon_attempts.size() == 1U);
    assert(res.horizon_attempts[0].horizon == 3U && !res.horizon_attempts[0].feasible);
    assert(res.effective_horizon == 0U);
    assert(!res.solved_horizon.has_value());
    assert(res.selected_first == 0U);
    assert(res.selected_sequence.empty());

    // Inter-layer deadline with unconfirmed cleanup -> SAFETY_BLOCKED
    deadline_hit = false;
    stop_checks = 0U;
    const auto res_unclean = run_full_plancost(
      in4, cfg, query_from_cost_matrix(depth2), {}, {}, []() {return false;}, stop_fn);
    assert(res_unclean.status == FullPlancostDecisionStatus::SAFETY_BLOCKED);
    assert(res_unclean.cleanup_unconfirmed);
    assert(res_unclean.effective_horizon == 0U);
    assert(res_unclean.selected_sequence.empty());
  }

  // 3) Query cleanup unconfirmed, identity mismatch, geometry resize without refresh
  {
    auto q_unclean = [&](std::size_t s, std::size_t t, const FullPlancostInput & cur) {
        auto r = query_from_cost_matrix(depth2)(s, t, cur);
        if (s == 1U && t == 2U) {r.cleanup_confirmed = false;}
        return r;
      };
    const auto r1 = run_full_plancost(in4, cfg, q_unclean);
    assert(r1.status == FullPlancostDecisionStatus::SAFETY_BLOCKED);
    assert(r1.cleanup_unconfirmed);
    assert(r1.effective_horizon == 0U);
    assert(r1.selected_sequence.empty());

    auto q_bad_id = [&](std::size_t s, std::size_t t, const FullPlancostInput & cur) {
        auto r = query_from_cost_matrix(depth2)(s, t, cur);
        if (s == 1U && t == 2U) {r.batch_id = cur.batch_id + 99U;}
        return r;
      };
    const auto r2 = run_full_plancost(in4, cfg, q_bad_id);
    assert(r2.status == FullPlancostDecisionStatus::SAFETY_BLOCKED);
    assert(r2.reason == "SAFETY_BLOCKED:PLANNER_RESULT_IDENTITY_MISMATCH");
    assert(r2.effective_horizon == 0U);
    assert(r2.selected_sequence.empty());

    std::size_t q_cnt = 0U;
    auto q_count = [&](std::size_t s, std::size_t t, const FullPlancostInput & cur) {
        ++q_cnt;
        return query_from_cost_matrix(depth2)(s, t, cur);
      };
    auto probe_resize_post_dp = [&]() {
        RollingDecisionValidity v;
        v.frozen_geometry = {200U, 200U, 0.05, -5.0, -5.0, 0.0, "map"};
        v.current_geometry = (q_cnt == 16U) ?
          RollingGeometry{220U, 200U, 0.05, -5.0, -5.0, 0.0, "map"} : v.frozen_geometry;
        return v;
      };
    const auto r3 = run_full_plancost(
      in4, cfg, q_count, probe_resize_post_dp, {}, []() {return true;});
    assert(r3.status == FullPlancostDecisionStatus::MAP_REBUILD_REQUIRED);
    assert(r3.discarded_query_count == 16U);
    assert(r3.effective_horizon == 0U);
    assert(!r3.solved_horizon.has_value());
    assert(r3.selected_sequence.empty());
  }

  // 4) Qualified content-only update during M=4 shortened k*=2 matrix:
  //    still accepted as ROLLING_PLANNER_MATRIX, submits EXACTLY 16 queries (shortening adds 0 queries),
  //    and episode_cumulative_query_count is exact.
  {
    FullPlancostConfig budget_cfg = cfg;
    budget_cfg.episode_query_limit = 100U;
    budget_cfg.episode_queries_used_before = 32U;

    std::size_t q_calls = 0U;
    auto q_fn = [&](std::size_t s, std::size_t t, const FullPlancostInput & cur) {
        ++q_calls;
        return query_from_cost_matrix(depth2)(s, t, cur);
      };
    auto probe_content = [&]() {
        RollingDecisionValidity v;
        v.frozen_geometry = {200U, 200U, 0.05, -5.0, -5.0, 0.0, "map"};
        v.current_geometry = v.frozen_geometry;
        v.frozen_content_version = 10U;
        v.current_content_version = q_calls >= 4U ? 11U : 10U;
        return v;
      };
    const auto res = run_full_plancost(in4, budget_cfg, q_fn, probe_content);
    assert(res.status == FullPlancostDecisionStatus::DECISION_SELECTED);
    assert(res.matrix_status == "ROLLING_PLANNER_MATRIX");
    assert(res.content_update_count > 0U);
    assert(q_calls == 16U);
    assert(res.submitted_queries == 16U);
    assert(res.actually_submitted_query_count == 16U);
    assert(res.discarded_query_count == 0U);
    assert(res.episode_cumulative_query_count == 48U);
    assert(res.effective_horizon == 2U);
    assert((res.selected_sequence == std::vector<std::size_t>{1U, 2U}));
  }

  // 5) Episode query budget exhaustion before matrix -> RESOURCE_EXHAUSTED, 0 queries, effective_horizon == 0
  {
    FullPlancostConfig exhausted_cfg = cfg;
    exhausted_cfg.episode_query_limit = 40U;
    exhausted_cfg.episode_queries_used_before = 32U;  // remaining 8 < 16 required
    std::size_t q_calls = 0U;
    auto q_fn = [&](std::size_t s, std::size_t t, const FullPlancostInput & cur) {
        ++q_calls;
        return query_from_cost_matrix(depth2)(s, t, cur);
      };
    const auto res = run_full_plancost(in4, exhausted_cfg, q_fn);
    assert(res.status == FullPlancostDecisionStatus::RESOURCE_EXHAUSTED);
    assert(res.reason == "EPISODE_QUERY_BUDGET_EXHAUSTED_BEFORE_MATRIX");
    assert(q_calls == 0U);
    assert(res.effective_horizon == 0U);
    assert(!res.solved_horizon.has_value());
    assert(res.selected_sequence.empty());
  }
}

void maybe_export_timing_artifact(const TimingComparisonStats & timing)
{
  const char * export_dir = std::getenv("TAG_CH2_V6_4_EXPORT_DIR");
  if (export_dir == nullptr || std::string(export_dir).empty()) {return;}
  const std::filesystem::path dir(export_dir);
  std::filesystem::create_directories(dir);
  const auto path = dir / "TAG_CH2_V6_4_CORE_DP_TIMING_BENCHMARK.json";
  std::ofstream out(path, std::ios::out | std::ios::trunc);
  out << std::fixed << std::setprecision(4)
      << "{\n"
      << "  \"schema\": \"tag_ch2_v6_4_core_dp_timing_benchmark_v2\",\n"
      << "  \"random_seed\": 20261216,\n"
      << "  \"float_tolerance\": 1.0e-9,\n"
      << "  \"sample_count_at_kmax_3\": " << timing.sample_count << ",\n"
      << "  \"timing_scope_note\": \"legacy_fixed_exact_h.dp_only and v64_max_feasible_exact_k.dp_only both bracket pure DP + fixed-first sequence reconstruction on the exact same k_max=3 matrices; v64_full_plancost_simulated_wall_us is reported separately and includes simulated query callbacks, validation, matrix assembly, DP, and DA+Direction evaluation.\",\n"
      << "  \"legacy_fixed_exact_h\": {\n"
      << "    \"total_dp_calls\": " << timing.legacy_fixed_total_dp_calls << ",\n"
      << "    \"mean_dp_calls_per_decision\": "
      << (static_cast<double>(timing.legacy_fixed_total_dp_calls) /
          static_cast<double>(timing.sample_count)) << ",\n"
      << "    \"total_dp_only_wall_time_us\": " << timing.legacy_fixed_total_dp_only_us << ",\n"
      << "    \"mean_dp_only_wall_time_us\": "
      << (timing.legacy_fixed_total_dp_only_us / static_cast<double>(timing.sample_count)) << ",\n"
      << "    \"feasible_decisions\": " << timing.legacy_fixed_feasible_count << "\n"
      << "  },\n"
      << "  \"v64_max_feasible_exact_k\": {\n"
      << "    \"total_dp_calls\": " << timing.v64_total_dp_calls << ",\n"
      << "    \"mean_dp_calls_per_decision\": "
      << (static_cast<double>(timing.v64_total_dp_calls) /
          static_cast<double>(timing.sample_count)) << ",\n"
      << "    \"total_dp_only_wall_time_us\": " << timing.v64_total_dp_only_us << ",\n"
      << "    \"mean_dp_only_wall_time_us\": "
      << (timing.v64_total_dp_only_us / static_cast<double>(timing.sample_count)) << ",\n"
      << "    \"total_full_plancost_simulated_wall_time_us\": " << timing.v64_total_full_plancost_simulated_wall_us << ",\n"
      << "    \"mean_full_plancost_simulated_wall_time_us\": "
      << (timing.v64_total_full_plancost_simulated_wall_us / static_cast<double>(timing.sample_count)) << ",\n"
      << "    \"feasible_decisions\": " << timing.v64_feasible_count << "\n"
      << "  }\n"
      << "}\n";
}

}  // namespace

int main()
{
  const auto timing = test_group1_independent_exhaustive_oracle();
  test_group2_horizon_boundaries();
  test_group3_da_and_direction_on_shortened_horizon();
  test_group4_safety_and_budgets();
  maybe_export_timing_artifact(timing);
  std::cout << "test_tag_ch2_v6_4_max_feasible_dp: PASS (samples=" << timing.sample_count
            << ", fixed_feasible=" << timing.legacy_fixed_feasible_count
            << ", v64_feasible=" << timing.v64_feasible_count << ")\n";
  return 0;
}
