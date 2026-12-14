#pragma once

#include "tag_ch2_path_refinement/tag_ch2_types.hpp"

#include <string>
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

// A profile identity is part of the reproducibility contract.  The numerical
// fields remain the source of truth for the formula; this identity prevents a
// historical offline configuration from being silently presented as the
// paper-aligned online configuration.
enum class UnifiedCostProfile
{
  UNDECLARED,
  LEGACY_HISTORICAL_V1,
  PAPER_ALIGNED_PROFILE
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
  UnifiedCostProfile profile{UnifiedCostProfile::UNDECLARED};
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
bool validate_unified_cost_config(
  const UnifiedCostConfig & config, bool require_declared_profile = false,
  std::string * reason = nullptr) noexcept;
const char * to_string(UnifiedCostProfile profile) noexcept;
double transform_path_length(double length, double information_gain, const UnifiedCostConfig & config);

UnifiedEdgeCost compute_unified_edge_cost(
  const Point2d & requested_start,
  const Point2d & requested_goal,
  const std::vector<Point2d> & planner_path,
  double information_gain,
  const UnifiedCostConfig & config);

}  // namespace tag_ch2
