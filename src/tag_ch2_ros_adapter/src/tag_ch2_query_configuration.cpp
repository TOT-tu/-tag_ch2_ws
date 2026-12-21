#include "tag_ch2_ros_adapter/tag_ch2_query_configuration.hpp"

#include <cmath>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <stdexcept>

namespace tag_ch2::ros_adapter
{
namespace
{
constexpr std::uint64_t kFnvOffsetBasis = 14695981039346656037ULL;
constexpr std::uint64_t kFnvPrime = 1099511628211ULL;

std::uint64_t fnv1a64(const std::string & value)
{
  std::uint64_t hash = kFnvOffsetBasis;
  for (const char character : value) {
    const auto byte = static_cast<unsigned char>(character);
    hash ^= byte;
    hash *= kFnvPrime;
  }
  return hash;
}

void require_finite_nonnegative(double value, const char * name)
{
  if (!std::isfinite(value) || value < 0.0) {
    throw std::invalid_argument(std::string(name) + " must be finite and non-negative");
  }
}
}  // namespace

const char * endpoint_policy_name(EndpointPolicy policy) noexcept
{
  switch (policy) {
    case EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED: return "REQUEST_ENDPOINT_ADJUSTED";
    case EndpointPolicy::PLANNER_TOLERANCE_AWARE: return "PLANNER_TOLERANCE_AWARE";
  }
  return "UNKNOWN";
}

FrozenQueryConfiguration make_frozen_query_configuration(
  const QueryConfigurationValues & values)
{
  for (const auto & entry : {
      std::pair<double, const char *>{values.distance_weight, "distance_weight"},
      {values.sensor_range_m, "sensor_range_m"},
      {values.gain_exponent, "gain_exponent"},
      {values.candidate_gain_exponent, "candidate_gain_exponent"},
      {values.start_tolerance_m, "start_tolerance_m"},
      {values.goal_tolerance_m, "goal_tolerance_m"},
      {values.cost_epsilon, "cost_epsilon"},
      {values.corridor_half_width_m, "corridor_half_width_m"}})
  {
    require_finite_nonnegative(entry.first, entry.second);
  }
  if (values.candidate_gain_exponent > 2.0) {
    throw std::invalid_argument(
            "candidate_gain_exponent exceeds supported range [0.0, 2.0]");
  }
  if (values.endpoint_policy != "REQUEST_ENDPOINT_ADJUSTED") {
    throw std::invalid_argument(
            "B3 query endpoint_policy must be REQUEST_ENDPOINT_ADJUSTED");
  }
  if (values.occupied_threshold < 0 || values.occupied_threshold > 100) {
    throw std::invalid_argument("occupied_threshold must be in [0, 100]");
  }
  if (values.max_candidates == 0U) {
    throw std::invalid_argument("max_candidates must be positive");
  }
  if (values.max_candidate_map_time_delta_ns < 0) {
    throw std::invalid_argument("max_candidate_map_time_delta_ns must be non-negative");
  }

  FrozenQueryConfiguration output;
  output.values = values;
  output.unified_cost = {values.distance_weight, values.sensor_range_m,
    values.gain_exponent, EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED,
    values.start_tolerance_m, values.goal_tolerance_m, values.cost_epsilon};
  output.risk_configuration = {values.corridor_half_width_m, values.occupied_threshold,
    {values.risk_weight_occupied, values.risk_weight_unknown,
      values.risk_weight_navigation_cost}};
  validate_risk_weights(output.risk_configuration.weights);

  std::ostringstream canonical;
  canonical.imbue(std::locale::classic());
  canonical << std::setprecision(std::numeric_limits<double>::max_digits10)
            << "tag_ch2_local_config_v1"
            << '|' << values.distance_weight
            << '|' << values.sensor_range_m
            << '|' << values.gain_exponent
            << '|' << endpoint_policy_name(output.unified_cost.endpoint_policy)
            << '|' << values.start_tolerance_m
            << '|' << values.goal_tolerance_m
            << '|' << values.cost_epsilon
            << '|' << values.corridor_half_width_m
            << '|' << values.occupied_threshold
            << '|' << values.risk_weight_occupied
            << '|' << values.risk_weight_unknown
            << '|' << values.risk_weight_navigation_cost
            << '|' << values.max_candidates
            << '|' << values.max_candidate_map_time_delta_ns;
  if (values.reserve_largest_frontier) {canonical << "|reserve_largest_frontier=1";}
  if (values.da_direction_gate) {canonical << "|da_direction_gate=1";}
  if (values.candidate_gain_exponent != 0.0) {
    canonical << "|candidate_gain_exponent=" << values.candidate_gain_exponent;
  }
  output.canonical = canonical.str();
  output.local_parameter_version = fnv1a64(output.canonical);
  if (output.local_parameter_version == 0U) {
    throw std::invalid_argument("local query configuration FNV-1a fingerprint is zero");
  }
  return output;
}

}  // namespace tag_ch2::ros_adapter
