#pragma once

#include "tag_ch2_path_refinement/tag_ch2_cost_model.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace tag_ch2
{

std::vector<Point2d> path_prefix(const std::vector<Point2d> & path, double length);
std::optional<double> initial_bearing(const std::vector<Point2d> & path);

enum class DistanceReferenceMode
{
  FRONTIER_PROXY,
  FREE_SPACE_MEAN
};

enum class DirectionEvaluationStatus
{
  VALID,
  NEUTRAL_NO_MOTION_HISTORY,
  NEUTRAL_ZERO_DISPLACEMENT
};

enum class FirstGoalFusionMode
{
  DP_ONLY,
  DISTANCE_ADVANTAGE,
  DIRECTION_ONLY,
  DISTANCE_AND_DIRECTION
};

struct DistanceOrientationConfig
{
  double relative_cost_slack{0.10};
  double orientation_weight{0.20};
  bool path_tangent{false};
  bool reverse_guard{false};
  bool da_direction_gate{false};
  std::vector<std::optional<double>> bearings{};
};

struct FirstGoalScore
{
  std::size_t first{};
  double fixed_first_cost{kInfinity};
  double direct_distance_m{kInfinity};
  double mean_reference_distance_m{kInfinity};
  double distance_advantage_m{kInfinity};
  double direction_cos{};
  double combined_score{-kInfinity};
  bool in_cost_band{};
  bool tangent_used{};
  bool reverse_excluded{};
  DirectionEvaluationStatus direction_status{
    DirectionEvaluationStatus::NEUTRAL_NO_MOTION_HISTORY};
};

struct DistanceOrientationEvaluation
{
  bool feasible{};
  std::size_t selected_first{};
  double minimum_fixed_first_cost{kInfinity};
  double distance_normalizer_m{1.0};
  DistanceReferenceMode reference_mode{DistanceReferenceMode::FRONTIER_PROXY};
  FirstGoalFusionMode fusion_mode{FirstGoalFusionMode::DISTANCE_AND_DIRECTION};
  std::string physical_distance_source;
  std::vector<FirstGoalScore> candidates;
};

// Select a first target only from the exact-K cost band.  path_m is a physical
// distance matrix in metres and is deliberately separate from unified costs.
// If reference_distances_m is empty, the frontier-to-frontier proxy is used;
// this is not the original author's free-space sampling method.
DistanceOrientationEvaluation evaluate_distance_orientation(
  const CostMatrix & unified_costs,
  const CostMatrix & path_m,
  const std::vector<Point2d> & points,
  const std::vector<double> & fixed_first_dp_cost,
  double motion_heading_rad,
  bool motion_heading_valid,
  const DistanceOrientationConfig & config = {},
  DistanceReferenceMode reference_mode = DistanceReferenceMode::FRONTIER_PROXY,
  FirstGoalFusionMode fusion_mode = FirstGoalFusionMode::DISTANCE_AND_DIRECTION,
  const std::vector<double> & reference_distances_m = {},
  std::string physical_distance_source = "PLANNER_PATH_LENGTH_METRES");

const char * to_string(DistanceReferenceMode value) noexcept;
const char * to_string(DirectionEvaluationStatus value) noexcept;
const char * to_string(FirstGoalFusionMode value) noexcept;

}  // namespace tag_ch2
