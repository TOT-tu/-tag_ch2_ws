#pragma once

#include "tag_ch2_path_refinement/tag_ch2_cost_features.hpp"
#include "tag_ch2_path_refinement/tag_ch2_occupancy_features.hpp"

#include <cstddef>
#include <optional>
#include <string>

namespace tag_ch2
{

struct RiskWeights
{
  double occupied{};
  double unknown{};
  double navigation_cost{};
};

enum class RiskFeatureStatus
{
  VALID,
  TRUNCATED,
  EMPTY_CORRIDOR,
  NO_VALID_COST
};

struct RiskFeatureResult
{
  RiskFeatureStatus status{RiskFeatureStatus::TRUNCATED};
  RiskWeights weights;
  FastCorridorResult corridor;
  OccupancyFeatureResult occupancy_features;
  CostFeatureResult cost_features;
  std::optional<double> occupied_ratio;
  std::optional<double> unknown_ratio;
  std::optional<double> cost_exposure;
  std::optional<double> risk_score;
  std::size_t corridor_cell_count{};
  std::size_t valid_cost_sample_count{};
  std::optional<double> cost_sample_coverage;
  std::string diagnostic;
};

// Weight components must be finite, non-negative, and sum to one within 1e-12.
// The input is validated but never normalized.
void validate_risk_weights(const RiskWeights & weights);

RiskFeatureResult compute_corridor_risk(
  const ValidatedOccupancyGrid & occupancy_grid,
  const ValidatedCostGrid & cost_grid,
  const Point2d & world_start,
  const Point2d & world_end,
  double half_width,
  int occupied_threshold,
  const RiskWeights & weights,
  FastCorridorWorkspace & workspace);

}  // namespace tag_ch2
