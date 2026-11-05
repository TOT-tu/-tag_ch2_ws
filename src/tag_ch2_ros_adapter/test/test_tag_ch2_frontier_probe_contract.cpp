#include "tag_ch2_ros_adapter/tag_ch2_frontier_probe_contract.hpp"

#include <cmath>
#include <iostream>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
using namespace tag_ch2;
using namespace tag_ch2::ros_adapter;
using frontier_exploration_ros2::FrontierCandidate;

void require(bool condition, const std::string & message)
{
  if (!condition) {
    throw std::runtime_error(message);
  }
}

FrontierCandidate candidate(
  std::pair<double, double> centroid,
  std::pair<double, double> center,
  std::optional<std::pair<double, double>> goal,
  int size)
{
  return FrontierCandidate{
    centroid, center, {1, 2}, {3, 4}, {5.0, 6.0}, goal, size,
    std::nullopt, std::nullopt};
}

FrozenRobotPoseInput robot(Point2d position)
{
  return {position, 0.3, "map", 1000, "synthetic TF", std::nullopt};
}

UnifiedCostConfig cost_config()
{
  UnifiedCostConfig result;
  result.distance_weight = 1.5;
  result.sensor_range = 0.5;
  result.gain_exponent = 1.0;
  result.endpoint_policy = EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED;
  result.epsilon = 1.0e-9;
  return result;
}

}  // namespace

int main()
{
  try {
    const GridGeometry geometry{10U, 10U, 1.0, {0.0, 0.0}, 0.0};
    std::vector<FrontierCandidate> source{
      candidate({2.0, 2.0}, {2.5, 2.5}, std::pair<double, double>{3.0, 3.0}, 8),
      candidate({4.0, 4.0}, {4.5, 4.5}, std::nullopt, 6),
      candidate(
        {6.0, 6.0}, {6.5, 6.5},
        std::pair<double, double>{std::numeric_limits<double>::quiet_NaN(), 6.0}, 4),
      candidate({7.0, 7.0}, {20.0, 20.0}, std::pair<double, double>{21.0, 21.0}, 3)};

    const ObserverBatchDiagnostic result = diagnose_observer_candidates(
      source, geometry, "map", robot({1.0, 1.0}), cost_config(), 12U, 10U, 2U, 1000);
    require(result.formal_pool_status == CandidatePoolBuildStatus::SUPPRESSION_NOT_VERIFIED,
      "observer candidate batch entered the formal pool");
    require(result.candidates.size() == source.size(), "adapter candidate count differs");
    require(!result.candidates[0].contract_input.source_id,
      "adapter fabricated a source ID");
    require(result.candidates[0].source_index == 0U &&
      result.candidates[0].position_source == RepresentativePositionSource::GOAL_POINT &&
      result.candidates[0].representative_position->x == 3.0,
      "valid goal adaptation differs");
    require(result.candidates[0].contract_input.frontier_size == 8 &&
      result.candidates[0].contract_input.centroid.x == 2.0,
      "frontier size or centroid mapping differs");
    require(result.candidates[1].goal_validation == PositionValidationStatus::MISSING &&
      result.candidates[1].position_source == RepresentativePositionSource::CENTER_FALLBACK,
      "missing goal did not produce observer-only center fallback");
    require(result.candidates[2].goal_validation == PositionValidationStatus::NON_FINITE &&
      result.candidates[2].position_source == RepresentativePositionSource::CENTER_FALLBACK,
      "invalid goal did not preserve its reason and fall back");
    require(result.candidates[3].goal_validation == PositionValidationStatus::OUTSIDE_MAP &&
      result.candidates[3].center_validation == PositionValidationStatus::OUTSIDE_MAP &&
      result.candidates[3].position_source == RepresentativePositionSource::INVALID_POSITION &&
      !result.candidates[3].representative_position,
      "invalid observer endpoint entered diagnostics as valid");
    require(result.candidates[0].navigation_status ==
      NavigationFeasibilityStatus::POSITION_VALID_PATH_NOT_VERIFIED,
      "coordinate validity was incorrectly promoted to path reachability");
    require(result.candidates[0].observer_only_unified_cost.has_value(),
      "observer-only unified score was not produced");

    const ObserverBatchDiagnostic repeat = diagnose_observer_candidates(
      source, geometry, "map", robot({1.0, 1.0}), cost_config(), 12U, 10U, 2U, 1000);
    require(repeat.formal_pool_status == result.formal_pool_status &&
      repeat.candidates[0].observer_only_unified_cost ==
      result.candidates[0].observer_only_unified_cost &&
      repeat.candidates[1].representative_position->x ==
      result.candidates[1].representative_position->x,
      "same frozen adapter input is not repeatable");

    const GridGeometry rotated{10U, 10U, 0.5, {7.0, -3.0}, 0.7};
    const Point2d inside = map_local_to_world(rotated, {2.0, 2.0});
    source = {candidate(
        {inside.x, inside.y}, {inside.x, inside.y},
        std::pair<double, double>{inside.x, inside.y}, 5)};
    const Point2d robot_inside = map_local_to_world(rotated, {1.0, 1.0});
    const ObserverBatchDiagnostic rotated_result = diagnose_observer_candidates(
      source, rotated, "map", robot(robot_inside), cost_config(), 12U, 11U, 2U, 1001);
    require(rotated_result.candidates[0].goal_validation == PositionValidationStatus::VALID,
      "rotated map validation did not use the full grid transform");

    bool negative_timestamp_rejected = false;
    try {
      (void)diagnose_observer_candidates(
        source, rotated, "map", robot(robot_inside), cost_config(), 12U, 11U, 2U, -1);
    } catch (const std::invalid_argument &) {
      negative_timestamp_rejected = true;
    }
    require(negative_timestamp_rejected, "negative observation timestamp was accepted");
  } catch (const std::exception & error) {
    std::cerr << "test_tag_ch2_frontier_probe_contract: " << error.what() << '\n';
    return 1;
  }
  std::cout << "test_tag_ch2_frontier_probe_contract: PASS\n";
  return 0;
}
