#include "tag_ch2_path_refinement/tag_ch2_da_etpp.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <iostream>

using namespace tag_ch2;

namespace
{
CostMatrix matrix(std::size_t m)
{
  CostMatrix result(m);
  for (std::size_t source = 0U; source <= m; ++source) {
    for (std::size_t target = 1U; target <= m; ++target) {
      if (source != target) {result(source, target) = 1.0 + source + target;}
    }
  }
  return result;
}
}

int main()
{
  const auto unified = matrix(3U);
  auto paths = matrix(3U);
  paths(0, 1) = 2.0; paths(0, 2) = 4.0; paths(0, 3) = 6.0;
  paths(1, 2) = 5.0; paths(1, 3) = 7.0;
  paths(2, 1) = 3.0; paths(2, 3) = 8.0;
  paths(3, 1) = 4.0; paths(3, 2) = 6.0;
  const std::vector<Point2d> points{{0.0, 0.0}, {1.0, 0.0}, {0.0, 1.0}, {-1.0, 0.0}};
  const std::vector<double> fixed{kInfinity, 10.0, 10.5, 10.4};

  // DA uses only the fixed-first exact-K band and physical metres.  The
  // supplied free-space reference is deliberately different from the proxy.
  const auto da = evaluate_distance_orientation(
    unified, paths, points, fixed, 0.0, true, {0.10, 0.20},
    DistanceReferenceMode::FREE_SPACE_MEAN, FirstGoalFusionMode::DISTANCE_ADVANTAGE,
    {kInfinity, 9.0, 20.0, 15.0}, "TEST_FREE_SPACE_METRES");
  assert(da.feasible);
  assert(da.selected_first == 2U);
  assert(da.reference_mode == DistanceReferenceMode::FREE_SPACE_MEAN);
  assert(da.physical_distance_source == "TEST_FREE_SPACE_METRES");
  assert(std::abs(da.candidates[0].distance_advantage_m - 7.0) < 1.0e-9);
  assert(std::abs(da.candidates[0].direction_cos - 1.0) < 1.0e-9);

  // Direction handles equal, perpendicular and opposite headings, and the
  // cost band excludes a candidate outside the configured 10 percent slack.
  const std::vector<double> directional_fixed{kInfinity, 10.0, 10.5, 10.8};
  const auto direction = evaluate_distance_orientation(
    unified, paths, points, directional_fixed, 0.0, true, {0.10, 0.20},
    DistanceReferenceMode::FRONTIER_PROXY, FirstGoalFusionMode::DIRECTION_ONLY);
  assert(direction.feasible && direction.selected_first == 1U);
  assert(direction.candidates.size() == 3U);
  assert(std::abs(direction.candidates[0].direction_cos - 1.0) < 1.0e-9);
  assert(std::abs(direction.candidates[1].direction_cos) < 1.0e-9);
  assert(std::abs(direction.candidates[2].direction_cos + 1.0) < 1.0e-9);
  const auto excluded = evaluate_distance_orientation(
    unified, paths, points, {kInfinity, 10.0, 10.5, 11.2}, 0.0, true, {0.10, 0.20},
    DistanceReferenceMode::FRONTIER_PROXY, FirstGoalFusionMode::DIRECTION_ONLY);
  assert(!excluded.candidates[2].in_cost_band);

  const auto neutral = evaluate_distance_orientation(
    unified, paths, points, fixed, 0.0, false, {},
    DistanceReferenceMode::FRONTIER_PROXY, FirstGoalFusionMode::DIRECTION_ONLY);
  assert(neutral.feasible);
  for (const auto & candidate : neutral.candidates) {
    assert(candidate.direction_cos == 0.0);
    assert(candidate.direction_status == DirectionEvaluationStatus::NEUTRAL_NO_MOTION_HISTORY);
  }

  auto zero_points = points;
  zero_points[1] = zero_points[0];
  const auto zero = evaluate_distance_orientation(
    unified, paths, zero_points, fixed, 0.0, true, {},
    DistanceReferenceMode::FRONTIER_PROXY, FirstGoalFusionMode::DIRECTION_ONLY);
  const auto zero_candidate = std::find_if(zero.candidates.begin(), zero.candidates.end(),
    [](const FirstGoalScore & score) {return score.first == 1U;});
  assert(zero_candidate != zero.candidates.end());
  assert(zero_candidate->direction_status == DirectionEvaluationStatus::NEUTRAL_ZERO_DISPLACEMENT);
  assert(zero_candidate->direction_cos == 0.0);

  const std::vector<double> impossible{kInfinity, kInfinity, kInfinity, kInfinity};
  const auto empty = evaluate_distance_orientation(
    unified, paths, points, impossible, 0.0, true);
  assert(!empty.feasible && empty.candidates.empty());
  std::cout << "DA_ETPP_SELECTOR PASS\n";
  return 0;
}
