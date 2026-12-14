#include "tag_ch2_path_refinement/tag_ch2_cost_model.hpp"

#include <cmath>
#include <iostream>
#include <random>
#include <stdexcept>
#include <vector>

namespace
{
void require(bool condition, const char * message)
{
  if (!condition) {
    throw std::runtime_error(message);
  }
}
}  // namespace

int main()
{
  using namespace tag_ch2;
  try {
    UnifiedCostConfig adjusted;
    adjusted.distance_weight = 2.0;
    adjusted.sensor_range = 0.4;
    adjusted.gain_exponent = 0.5;
    adjusted.endpoint_policy = EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED;
    adjusted.profile = UnifiedCostProfile::PAPER_ALIGNED_PROFILE;
    require(validate_unified_cost_config(adjusted, true), "declared paper profile rejected");
    require(std::string(to_string(adjusted.profile)) == "PAPER_ALIGNED_PROFILE",
      "paper profile identity was not serializable");

    UnifiedCostConfig undeclared;
    require(!validate_unified_cost_config(undeclared, true),
      "undeclared profile passed required identity validation");

    std::mt19937 generator(42U);
    std::uniform_real_distribution<double> coordinate(-10.0, 10.0);
    for (int trial = 0; trial < 500; ++trial) {
      const Point2d start{coordinate(generator), coordinate(generator)};
      const Point2d goal{coordinate(generator), coordinate(generator)};
      std::vector<Point2d> path;
      for (int point = 0; point < 5; ++point) {
        path.push_back({coordinate(generator), coordinate(generator)});
      }
      const UnifiedEdgeCost result = compute_unified_edge_cost(start, goal, path, 7.0, adjusted);
      require(result.valid_path, "endpoint-adjusted path should be valid");
      require(result.lower_bound_verified, "endpoint-adjusted triangle lower bound failed");
      require(result.lower_cost <= result.refined_cost + 1.0e-9, "cost lower bound failed");
    }

    UnifiedCostConfig tolerant;
    tolerant.endpoint_policy = EndpointPolicy::PLANNER_TOLERANCE_AWARE;
    tolerant.start_tolerance = 0.1;
    tolerant.goal_tolerance = 0.5;
    const Point2d start{0.0, 0.0};
    const Point2d goal{4.0, 0.0};
    const UnifiedEdgeCost accepted = compute_unified_edge_cost(
      start, goal, {{0.05, 0.0}, {3.55, 0.0}}, 1.0, tolerant);
    require(accepted.valid_path, "path within endpoint tolerance was rejected");
    require(accepted.lower_bound_verified, "tolerance-aware lower bound failed");
    require(std::abs(accepted.lower_length - 3.4) < 1.0e-9, "wrong tolerant lower length");

    const UnifiedEdgeCost rejected = compute_unified_edge_cost(
      start, goal, {{0.2, 0.0}, {3.55, 0.0}}, 1.0, tolerant);
    require(!rejected.valid_path, "excessive start deviation was accepted");
    require(!rejected.lower_bound_verified, "invalid endpoint path certified a lower bound");

    require(std::abs(transform_path_length(0.3, 100.0, adjusted)) < 1.0e-12,
      "sensor-range clamp failed");
    require(transform_path_length(5.0, 4.0, adjusted) <
      transform_path_length(5.0, 1.0, adjusted), "gain scaling is not monotone");

    UnifiedCostConfig invalid = adjusted;
    invalid.gain_exponent = -1.0;
    require(!validate_unified_cost_config(invalid), "negative gain exponent accepted");
  } catch (const std::exception & error) {
    std::cerr << "test_tag_ch2_cost_model: " << error.what() << '\n';
    return 1;
  }
  std::cout << "test_tag_ch2_cost_model: PASS\n";
  return 0;
}
