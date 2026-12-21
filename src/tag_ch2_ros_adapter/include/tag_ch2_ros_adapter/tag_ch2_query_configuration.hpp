#pragma once

#include "tag_ch2_ros_adapter/tag_ch2_joint_snapshot.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace tag_ch2::ros_adapter
{

struct QueryConfigurationValues
{
  double distance_weight{1.0};
  double sensor_range_m{0.0};
  double gain_exponent{0.0};
  double candidate_gain_exponent{0.0};
  std::string endpoint_policy{"REQUEST_ENDPOINT_ADJUSTED"};
  double start_tolerance_m{0.0};
  double goal_tolerance_m{0.0};
  double cost_epsilon{1.0e-9};
  double corridor_half_width_m{0.5};
  int occupied_threshold{65};
  double risk_weight_occupied{0.4};
  double risk_weight_unknown{0.2};
  double risk_weight_navigation_cost{0.4};
  std::size_t max_candidates{12U};
  std::int64_t max_candidate_map_time_delta_ns{2000000000LL};
  bool reserve_largest_frontier{false};
  bool da_direction_gate{false};
};

struct FrozenQueryConfiguration
{
  QueryConfigurationValues values;
  UnifiedCostConfig unified_cost;
  JointRiskConfiguration risk_configuration;
  std::string canonical;
  std::uint64_t local_parameter_version{};
};

FrozenQueryConfiguration make_frozen_query_configuration(
  const QueryConfigurationValues & values);

const char * endpoint_policy_name(EndpointPolicy policy) noexcept;

}  // namespace tag_ch2::ros_adapter
