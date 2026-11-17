#include "tag_ch2_path_refinement/tag_ch2_cost_model.hpp"

#include <iomanip>
#include <iostream>
#include <vector>

namespace
{
using tag_ch2::Point2d;
using tag_ch2::UnifiedCostConfig;

void print_point(const Point2d & point)
{
  std::cout << "{\"x\":" << point.x << ",\"y\":" << point.y << "}";
}

void print_case(
  const char * name, const Point2d & start, const Point2d & goal,
  const std::vector<Point2d> & path, double gain, const UnifiedCostConfig & config)
{
  const auto result = tag_ch2::compute_unified_edge_cost(start, goal, path, gain, config);
  std::cout << "{\"name\":\"" << name << "\",\"start\":";
  print_point(start); std::cout << ",\"goal\":"; print_point(goal);
  std::cout << ",\"path\":[";
  for (std::size_t index = 0; index < path.size(); ++index) {
    if (index != 0U) {std::cout << ',';} print_point(path[index]);
  }
  std::cout << "],\"gain\":" << gain
            << ",\"distance_weight\":" << config.distance_weight
            << ",\"sensor_range\":" << config.sensor_range
            << ",\"gain_exponent\":" << config.gain_exponent
            << ",\"epsilon\":" << config.epsilon
            << ",\"lower_length\":" << result.lower_length
            << ",\"refined_length\":" << result.refined_length
            << ",\"lower_cost\":" << result.lower_cost
            << ",\"refined_cost\":" << result.refined_cost
            << ",\"start_deviation\":" << result.start_deviation
            << ",\"goal_deviation\":" << result.goal_deviation
            << ",\"valid_path\":" << (result.valid_path ? "true" : "false")
            << ",\"lower_bound_verified\":" <<
    (result.lower_bound_verified ? "true" : "false") << '}';
}
}  // namespace

int main()
{
  std::cout << std::setprecision(17) << '[';
  UnifiedCostConfig adjusted;
  adjusted.distance_weight = 2.0;
  adjusted.sensor_range = 0.4;
  adjusted.gain_exponent = 0.5;
  adjusted.endpoint_policy = tag_ch2::EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED;
  print_case("ordinary", {0.0, 0.0}, {3.0, 4.0}, {{0.1, 0.0}, {1.5, 2.0}, {3.1, 4.1}}, 7.0, adjusted);
  std::cout << ',';
  print_case("endpoint_adjusted", {0.0, 0.0}, {3.0, 0.0}, {{0.2, 0.0}, {2.8, 0.0}}, 3.0, adjusted);
  std::cout << ',';
  print_case("coincident_single_point", {2.0, 2.0}, {2.0, 2.0}, {{2.0, 2.0}}, 1.0, adjusted);
  std::cout << ',';
  print_case("sensor_clamp", {0.0, 0.0}, {0.1, 0.0}, {{0.0, 0.0}, {0.1, 0.0}}, 10.0, adjusted);
  std::cout << ',';
  print_case("fractional_gain", {0.0, 0.0}, {5.0, 0.0}, {{0.0, 0.0}, {2.0, 1.0}, {5.0, 0.0}}, 2.5, adjusted);
  std::cout << "\n]\n";
  return 0;
}
