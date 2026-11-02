#pragma once

#include "tag_ch2_path_refinement/tag_ch2_types.hpp"

#include <vector>

namespace tag_ch2
{

struct Point2d
{
  double x{};
  double y{};
};

enum class EndpointPolicy
{
  REQUEST_ENDPOINT_ADJUSTED,
  PLANNER_TOLERANCE_AWARE
};

struct UnifiedCostConfig
{
  double distance_weight{1.0};
  double sensor_range{0.0};
  double gain_exponent{0.0};
  EndpointPolicy endpoint_policy{EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED};
  double start_tolerance{0.0};
  double goal_tolerance{0.0};
  double epsilon{kDefaultEpsilon};
};

struct UnifiedEdgeCost
{
  double lower_length{kInfinity};
  double refined_length{kInfinity};
  double lower_cost{kInfinity};
  double refined_cost{kInfinity};
  double start_deviation{kInfinity};
  double goal_deviation{kInfinity};
  bool valid_path{false};
  bool lower_bound_verified{false};
};

double euclidean_distance(const Point2d & lhs, const Point2d & rhs);
double path_polyline_length(const std::vector<Point2d> & path);
double transform_path_length(double length, double information_gain, const UnifiedCostConfig & config);

UnifiedEdgeCost compute_unified_edge_cost(
  const Point2d & requested_start,
  const Point2d & requested_goal,
  const std::vector<Point2d> & planner_path,
  double information_gain,
  const UnifiedCostConfig & config);

}  // namespace tag_ch2
