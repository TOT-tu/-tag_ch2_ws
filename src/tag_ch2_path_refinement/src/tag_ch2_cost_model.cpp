#include "tag_ch2_path_refinement/tag_ch2_cost_model.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace tag_ch2
{

namespace
{
bool finite_point(const Point2d & point)
{
  return std::isfinite(point.x) && std::isfinite(point.y);
}
}  // namespace

double euclidean_distance(const Point2d & lhs, const Point2d & rhs)
{
  return std::hypot(lhs.x - rhs.x, lhs.y - rhs.y);
}

double path_polyline_length(const std::vector<Point2d> & path)
{
  if (path.empty()) {
    return kInfinity;
  }
  double length = 0.0;
  for (std::size_t index = 0; index < path.size(); ++index) {
    if (!finite_point(path[index])) {
      return kInfinity;
    }
    if (index > 0U) {
      length += euclidean_distance(path[index - 1U], path[index]);
    }
  }
  return length;
}

bool validate_unified_cost_config(
  const UnifiedCostConfig & config, bool require_declared_profile, std::string * reason) noexcept
{
  const auto fail = [reason](const char * message) {
      if (reason) {*reason = message;}
      return false;
    };
  if (!std::isfinite(config.distance_weight) || config.distance_weight < 0.0) {
    return fail("distance_weight must be finite and non-negative");
  }
  if (!std::isfinite(config.sensor_range) || config.sensor_range < 0.0) {
    return fail("sensor_range must be finite and non-negative");
  }
  if (!std::isfinite(config.gain_exponent) || config.gain_exponent < 0.0) {
    return fail("gain_exponent must be finite and non-negative");
  }
  if (!std::isfinite(config.start_tolerance) || config.start_tolerance < 0.0 ||
    !std::isfinite(config.goal_tolerance) || config.goal_tolerance < 0.0) {
    return fail("endpoint tolerances must be finite and non-negative");
  }
  if (!std::isfinite(config.epsilon) || config.epsilon < 0.0) {
    return fail("epsilon must be finite and non-negative");
  }
  if (require_declared_profile && config.profile == UnifiedCostProfile::UNDECLARED) {
    return fail("cost profile identity is undeclared");
  }
  return true;
}

const char * to_string(UnifiedCostProfile profile) noexcept
{
  switch (profile) {
    case UnifiedCostProfile::UNDECLARED: return "UNDECLARED";
    case UnifiedCostProfile::LEGACY_HISTORICAL_V1: return "LEGACY_HISTORICAL_V1";
    case UnifiedCostProfile::PAPER_ALIGNED_PROFILE: return "PAPER_ALIGNED_PROFILE";
  }
  return "UNKNOWN";
}

double transform_path_length(
  double length, double information_gain, const UnifiedCostConfig & config)
{
  std::string validation_reason;
  if (!validate_unified_cost_config(config, false, &validation_reason)) {
    throw std::invalid_argument("invalid unified-cost configuration: " + validation_reason);
  }
  if (!std::isfinite(length) || length < 0.0 || !std::isfinite(information_gain)) {
    return kInfinity;
  }
  const double gain = std::max(1.0, information_gain);
  const double denominator = std::pow(gain, config.gain_exponent);
  return config.distance_weight * std::max(0.0, length - config.sensor_range) / denominator;
}

UnifiedEdgeCost compute_unified_edge_cost(
  const Point2d & requested_start,
  const Point2d & requested_goal,
  const std::vector<Point2d> & planner_path,
  double information_gain,
  const UnifiedCostConfig & config)
{
  UnifiedEdgeCost result;
  if (!finite_point(requested_start) || !finite_point(requested_goal) || planner_path.empty()) {
    return result;
  }

  const double raw_path_length = path_polyline_length(planner_path);
  if (!std::isfinite(raw_path_length)) {
    return result;
  }
  result.start_deviation = euclidean_distance(requested_start, planner_path.front());
  result.goal_deviation = euclidean_distance(planner_path.back(), requested_goal);

  const double direct_distance = euclidean_distance(requested_start, requested_goal);
  if (config.endpoint_policy == EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED) {
    result.lower_length = direct_distance;
    result.refined_length = result.start_deviation + raw_path_length + result.goal_deviation;
    result.valid_path = true;
    result.lower_bound_verified =
      result.lower_length <= result.refined_length + config.epsilon;
  } else {
    if (config.start_tolerance < 0.0 || config.goal_tolerance < 0.0) {
      throw std::invalid_argument("endpoint tolerances must be non-negative");
    }
    result.lower_length = std::max(
      0.0, direct_distance - config.start_tolerance - config.goal_tolerance);
    result.refined_length = raw_path_length;
    result.valid_path =
      result.start_deviation <= config.start_tolerance + config.epsilon &&
      result.goal_deviation <= config.goal_tolerance + config.epsilon;
    result.lower_bound_verified = result.valid_path &&
      result.lower_length <= result.refined_length + config.epsilon;
  }

  if (result.valid_path) {
    result.lower_cost = transform_path_length(result.lower_length, information_gain, config);
    result.refined_cost = transform_path_length(result.refined_length, information_gain, config);
    result.lower_bound_verified = result.lower_bound_verified &&
      result.lower_cost <= result.refined_cost + config.epsilon;
  }
  return result;
}

}  // namespace tag_ch2
