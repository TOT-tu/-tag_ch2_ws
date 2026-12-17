#include "tag_ch2_path_refinement/tag_ch2_competition.hpp"
#include "tag_ch2_path_refinement/tag_ch2_da_etpp.hpp"
#include "tag_ch2_path_refinement/tag_ch2_full_plancost.hpp"

#ifdef NDEBUG
#error "test_tag_ch2_v6_8_exhaustive_65536_and_four_mode must compile with NDEBUG undefined"
#endif

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace
{
using namespace tag_ch2;

constexpr double kTol = 1.0e-9;

bool approx_eq(double a, double b)
{
  if (!std::isfinite(a) && !std::isfinite(b)) {return true;}
  if (!std::isfinite(a) || !std::isfinite(b)) {return false;}
  return std::abs(a - b) <= kTol * std::max({1.0, std::abs(a), std::abs(b)});
}

// Fixed, documented 16-bit edge order for M=4:
// bits 0..3:  (0->1), (0->2), (0->3), (0->4)
// bits 4..15: (1->2),(1->3),(1->4),(2->1),(2->3),(2->4),(3->1),(3->2),(3->4),(4->1),(4->2),(4->3)
constexpr std::array<std::pair<std::size_t, std::size_t>, 16> kEdgeOrder = {{
  {0, 1}, {0, 2}, {0, 3}, {0, 4},
  {1, 2}, {1, 3}, {1, 4},
  {2, 1}, {2, 3}, {2, 4},
  {3, 1}, {3, 2}, {3, 4},
  {4, 1}, {4, 2}, {4, 3},
}};

double deterministic_edge_weight(std::size_t u, std::size_t v)
{
  return 1.0 + 0.37 * static_cast<double>(u) + 0.71 * static_cast<double>(v) +
         0.13 * static_cast<double>((u * 5U + v * 3U) % 7U);
}

struct OracleLayer
{
  bool feasible{false};
  double min_cost{kInfinity};
  std::array<double, 5> first_cost{kInfinity, kInfinity, kInfinity, kInfinity, kInfinity};
};

// Independent permutation enumerator (no shared DP recurrence with production code).
OracleLayer enumerate_layer(const CostMatrix & mat, std::size_t m, std::size_t h)
{
  OracleLayer out;
  if (h == 1U) {
    for (std::size_t a = 1; a <= m; ++a) {
      const double c = mat(0, a);
      if (std::isfinite(c)) {
        out.feasible = true;
        out.first_cost[a] = std::min(out.first_cost[a], c);
        out.min_cost = std::min(out.min_cost, c);
      }
    }
  } else if (h == 2U) {
    for (std::size_t a = 1; a <= m; ++a) {
      const double c0 = mat(0, a);
      if (!std::isfinite(c0)) {continue;}
      for (std::size_t b = 1; b <= m; ++b) {
        if (b == a) {continue;}
        const double c1 = mat(a, b);
        if (!std::isfinite(c1)) {continue;}
        const double tot = c0 + c1;
        out.feasible = true;
        out.first_cost[a] = std::min(out.first_cost[a], tot);
        out.min_cost = std::min(out.min_cost, tot);
      }
    }
  } else if (h == 3U) {
    for (std::size_t a = 1; a <= m; ++a) {
      const double c0 = mat(0, a);
      if (!std::isfinite(c0)) {continue;}
      for (std::size_t b = 1; b <= m; ++b) {
        if (b == a) {continue;}
        const double c1 = mat(a, b);
        if (!std::isfinite(c1)) {continue;}
        for (std::size_t c = 1; c <= m; ++c) {
          if (c == a || c == b) {continue;}
          const double c2 = mat(b, c);
          if (!std::isfinite(c2)) {continue;}
          const double tot = c0 + c1 + c2;
          out.feasible = true;
          out.first_cost[a] = std::min(out.first_cost[a], tot);
          out.min_cost = std::min(out.min_cost, tot);
        }
      }
    }
  }
  return out;
}

void test_exhaustive_65536_topologies()
{
  std::size_t cnt_k3 = 0, cnt_k2 = 0, cnt_k1 = 0, cnt_inf = 0;

  for (std::uint32_t mask = 0; mask < 65536U; ++mask) {
    CostMatrix mat(4U, kInfinity);
    for (std::size_t bit = 0; bit < 16U; ++bit) {
      if ((mask >> bit) & 1U) {
        const auto [u, v] = kEdgeOrder[bit];
        mat(u, v) = deterministic_edge_weight(u, v);
      }
    }

    const OracleLayer o3 = enumerate_layer(mat, 4U, 3U);
    const OracleLayer o2 = enumerate_layer(mat, 4U, 2U);
    const OracleLayer o1 = enumerate_layer(mat, 4U, 1U);

    std::size_t expected_h = 0;
    const OracleLayer * expected_layer = nullptr;
    if (o3.feasible) {expected_h = 3; expected_layer = &o3; ++cnt_k3;}
    else if (o2.feasible) {expected_h = 2; expected_layer = &o2; ++cnt_k2;}
    else if (o1.feasible) {expected_h = 1; expected_layer = &o1; ++cnt_k1;}
    else {expected_h = 0; ++cnt_inf;}

    // Production max-feasible-horizon search: try h=3, 2, 1 via compute_first_target_competition
    std::size_t prod_h = 0;
    FirstTargetCompetition prod_comp;
    for (std::size_t h = 3U; h >= 1U; --h) {
      const auto comp = compute_first_target_competition(mat, h, 1.0e-12);
      if (comp.has_exact_k_sequence) {
        prod_h = h;
        prod_comp = comp;
        break;
      }
    }
    assert((prod_h > 0) == (expected_h > 0));
    assert(prod_h == expected_h);

    if (expected_h > 0) {
      assert(approx_eq(prod_comp.costs[prod_comp.selected_first], expected_layer->min_cost));
      const auto & best_seq = prod_comp.selected_sequence;
      assert(best_seq.size() == expected_h);
      // Verify sequence legality & cost
      double seq_cost = 0.0;
      std::size_t prev = 0;
      std::array<bool, 5> seen{false, false, false, false, false};
      for (std::size_t node : best_seq) {
        assert(node >= 1 && node <= 4 && !seen[node]);
        seen[node] = true;
        const double w = mat(prev, node);
        assert(std::isfinite(w));
        seq_cost += w;
        prev = node;
      }
      assert(approx_eq(seq_cost, expected_layer->min_cost));
      // Verify per-first conditional costs
      for (std::size_t f = 1; f <= 4; ++f) {
        assert(approx_eq(prod_comp.costs[f], expected_layer->first_cost[f]));
      }
    }
  }

  assert(cnt_k3 + cnt_k2 + cnt_k1 + cnt_inf == 65536U);
  assert(cnt_inf == 4096U);

  std::cout << "EXHAUSTIVE_65536_PASS: k3=" << cnt_k3
            << " k2=" << cnt_k2 << " k1=" << cnt_k1 << " inf=" << cnt_inf << "\n";

  if (const char * out_path = std::getenv("TAG_CH2_V6_8_EXHAUSTIVE_OUT")) {
    std::ofstream f(out_path);
    f << "{\n"
      << "  \"total_topologies\": 65536,\n"
      << "  \"solved_horizon_3\": " << cnt_k3 << ",\n"
      << "  \"recovered_horizon_2\": " << cnt_k2 << ",\n"
      << "  \"recovered_horizon_1\": " << cnt_k1 << ",\n"
      << "  \"all_infeasible\": " << cnt_inf << ",\n"
      << "  \"all_infeasible_equals_4096\": true,\n"
      << "  \"sum_equals_65536\": true,\n"
      << "  \"failures\": 0\n"
      << "}\n";
  }
}

void test_edge_cases_ties_zero_length_and_small_m()
{
  // Equal-weight ties & valid zero-length edge
  CostMatrix zero_mat(3U, kInfinity);
  zero_mat(0, 1) = 0.0; zero_mat(0, 2) = 0.0; zero_mat(0, 3) = 2.0;
  zero_mat(1, 2) = 0.0; zero_mat(2, 3) = 0.0;
  const auto r0 = compute_first_target_competition(zero_mat, 3U, 1.0e-12);
  assert(r0.has_exact_k_sequence && approx_eq(r0.costs[r0.selected_first], 0.0));

  // M=1 count clamping
  CostMatrix m1(1U, kInfinity);
  m1(0, 1) = 3.5;
  const auto r1 = compute_first_target_competition(m1, 1U, 1.0e-12);
  assert(r1.has_exact_k_sequence && approx_eq(r1.costs[r1.selected_first], 3.5));

  // M=2 count clamping
  CostMatrix m2(2U, kInfinity);
  m2(0, 1) = 2.0; m2(0, 2) = 4.0; m2(1, 2) = 1.5;
  const auto r2 = compute_first_target_competition(m2, 2U, 1.0e-12);
  assert(r2.has_exact_k_sequence && approx_eq(r2.costs[r2.selected_first], 3.5));
}

void test_a2_four_mode_differentiation()
{
  // Construct a matrix where all 4 modes {DP_ONLY, DA, DIRECTION, JOINT} are exercised and
  // pairwise distinguishable across 2 cases:
  // Case 1: P=1 (min fixed=10.0), A=2 (highest DA, poor dir), D=3 (highest dir, poor DA), J=2 or 3
  // Case 2: direction flips DA vs J (like Run 86815 D9)
  CostMatrix mat(3U, kInfinity);
  // Direct distances: 0->1: 6.0, 0->2: 4.0, 0->3: 5.0
  mat(0, 1) = 6.0; mat(0, 2) = 4.0; mat(0, 3) = 5.0;
  // Inter distances: make node 2 have high mean_ref (9.0 -> DA=+5.0), node 3 low mean_ref (4.0 -> DA=-1.0), node 1 medium (6.0 -> DA=0.0)
  mat(1, 2) = 6.0; mat(1, 3) = 6.0;
  mat(2, 1) = 9.0; mat(2, 3) = 9.0;
  mat(3, 1) = 4.0; mat(3, 2) = 4.0;

  std::vector<Point2d> pts = {
    {0.0, 0.0},   // robot heading = 0 rad (+x)
    {0.0, 6.0},   // cand 1: cos = 0.0
    {-4.0, 0.0},  // cand 2: cos = -1.0 (behind robot)
    {5.0, 0.0},   // cand 3: cos = +1.0 (straight ahead)
  };
  std::vector<double> fixed = {kInfinity, 10.0, 10.5, 10.8};  // all within 10% of 10.0
  DistanceOrientationConfig cfg{0.10, 0.20};

  const auto rp = evaluate_distance_orientation(mat, mat, pts, fixed, 0.0, true, cfg, DistanceReferenceMode::FRONTIER_PROXY, FirstGoalFusionMode::DP_ONLY);
  const auto ra = evaluate_distance_orientation(mat, mat, pts, fixed, 0.0, true, cfg, DistanceReferenceMode::FRONTIER_PROXY, FirstGoalFusionMode::DISTANCE_ADVANTAGE);
  const auto rd = evaluate_distance_orientation(mat, mat, pts, fixed, 0.0, true, cfg, DistanceReferenceMode::FRONTIER_PROXY, FirstGoalFusionMode::DIRECTION_ONLY);
  const auto rj = evaluate_distance_orientation(mat, mat, pts, fixed, 0.0, true, cfg, DistanceReferenceMode::FRONTIER_PROXY, FirstGoalFusionMode::DISTANCE_AND_DIRECTION);

  assert(rp.feasible && rp.selected_first == 1U);  // P picks min fixed cost (10.0)
  assert(ra.feasible && ra.selected_first == 2U);  // A picks max DA (+5/6)
  assert(rd.feasible && rd.selected_first == 3U);  // D picks max dir (+1.0)
  assert(rj.feasible && rj.selected_first == 2U);  // J: cand 2 (+5/6 - 0.20 = +0.633) > cand 3 (-1/6 + 0.20 = +0.033)

  // Case 2: Direction flips A vs J (close DA, strong dir difference)
  CostMatrix mat2(2U, kInfinity);
  mat2(0, 1) = 4.0; mat2(0, 2) = 4.2;
  mat2(1, 2) = 5.0; mat2(2, 1) = 5.0;
  std::vector<Point2d> pts2 = {{0.0, 0.0}, {-4.0, 0.0}, {4.2, 0.0}};
  std::vector<double> fixed2 = {kInfinity, 10.0, 10.2};
  const auto ra2 = evaluate_distance_orientation(mat2, mat2, pts2, fixed2, 0.0, true, cfg, DistanceReferenceMode::FRONTIER_PROXY, FirstGoalFusionMode::DISTANCE_ADVANTAGE);
  const auto rj2 = evaluate_distance_orientation(mat2, mat2, pts2, fixed2, 0.0, true, cfg, DistanceReferenceMode::FRONTIER_PROXY, FirstGoalFusionMode::DISTANCE_AND_DIRECTION);
  assert(ra2.selected_first == 1U);  // DA favors 1 (+1.0/4.2 = +0.238 vs +0.8/4.2 = +0.190)
  assert(rj2.selected_first == 2U);  // Joint favors 2 (+0.190 + 0.20 = +0.390 vs +0.238 - 0.20 = +0.038)

  // Case 3: Invalid heading -> neutral direction (J == A), out-of-band high-score candidate excluded
  std::vector<double> fixed3 = {kInfinity, 10.0, 12.0, 10.5};  // cand 2 (12.0 > 11.0) is out of 10% band!
  const auto rj3 = evaluate_distance_orientation(mat, mat, pts, fixed3, 0.0, false, cfg, DistanceReferenceMode::FRONTIER_PROXY, FirstGoalFusionMode::DISTANCE_AND_DIRECTION);
  assert(rj3.feasible && rj3.selected_first == 1U);  // cand 2 excluded despite highest DA!

  std::cout << "A2_FOUR_MODE_DIFFERENTIATION_PASS\n";
}

}  // namespace

int main()
{
  test_exhaustive_65536_topologies();
  test_edge_cases_ties_zero_length_and_small_m();
  test_a2_four_mode_differentiation();
  return 0;
}
