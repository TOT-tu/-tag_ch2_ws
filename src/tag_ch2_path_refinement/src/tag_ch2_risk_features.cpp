#include "tag_ch2_path_refinement/tag_ch2_risk_features.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace tag_ch2
{

namespace
{
constexpr long double kWeightSumTolerance = 1.0e-12L;

double bounded_risk_score(double score)
{
  if (!std::isfinite(score)) {
    throw std::domain_error("risk score is not finite");
  }
  if (score < -static_cast<double>(kWeightSumTolerance) ||
    score > 1.0 + static_cast<double>(kWeightSumTolerance))
  {
    throw std::domain_error("risk score is outside its numerical range");
  }
  // Saturation only removes roundoff admitted by the weight-sum tolerance; it
  // does not normalize the weights or alter an interior weighted sum.
  return std::clamp(score, 0.0, 1.0);
}
}  // namespace

void validate_risk_weights(const RiskWeights & weights)
{
  const double components[]{weights.occupied, weights.unknown, weights.navigation_cost};
  long double sum = 0.0L;
  for (const double component : components) {
    if (!std::isfinite(component) || component < 0.0) {
      throw std::invalid_argument("risk weights must be finite and non-negative");
    }
    sum += static_cast<long double>(component);
  }
  if (std::abs(sum - 1.0L) > kWeightSumTolerance) {
    throw std::invalid_argument("risk weights must sum to one within 1e-12");
  }
}

RiskFeatureResult compute_corridor_risk(
  const ValidatedOccupancyGrid & occupancy_grid,
  const ValidatedCostGrid & cost_grid,
  const Point2d & world_start,
  const Point2d & world_end,
  double half_width,
  int occupied_threshold,
  const RiskWeights & weights,
  FastCorridorWorkspace & workspace)
{
  validate_risk_weights(weights);
  if (occupied_threshold < 0 || occupied_threshold > 100) {
    throw std::invalid_argument("occupied threshold must be in [0, 100]");
  }

  RiskFeatureResult result;
  result.weights = weights;
  result.corridor = generate_corridor_fast(
    occupancy_grid.geometry(), world_start, world_end, half_width, workspace);
  if (result.corridor.status == CorridorStatus::TRUNCATED) {
    result.status = RiskFeatureStatus::TRUNCATED;
    result.occupancy_features.status = OccupancyFeatureStatus::TRUNCATED;
    result.cost_features.status = CostFeatureStatus::TRUNCATED;
    result.diagnostic = "continuous corridor exceeds the occupancy-map coverage";
    return result;
  }

  result.occupancy_features = compute_occupancy_features(
    occupancy_grid, result.corridor, occupied_threshold);
  result.cost_features = compute_navigation_cost_exposure(
    occupancy_grid.geometry(), result.corridor, cost_grid);
  result.corridor_cell_count = result.corridor.cell_indices.size();

  if (result.corridor.cell_indices.empty()) {
    result.status = RiskFeatureStatus::EMPTY_CORRIDOR;
    result.diagnostic = "complete corridor contains no grid-cell center";
    return result;
  }

  result.occupied_ratio = result.occupancy_features.occupied_ratio;
  result.unknown_ratio = result.occupancy_features.unknown_ratio;
  result.cost_exposure = result.cost_features.cost_exposure;
  result.valid_cost_sample_count = result.cost_features.valid_cost_sample_count;
  result.cost_sample_coverage = static_cast<double>(result.valid_cost_sample_count) /
    static_cast<double>(result.corridor_cell_count);

  if (result.cost_features.status == CostFeatureStatus::NO_VALID_COST) {
    result.status = RiskFeatureStatus::NO_VALID_COST;
    result.diagnostic = "corridor has no valid navigation-cost sample";
    return result;
  }
  if (result.occupancy_features.status != OccupancyFeatureStatus::VALID ||
    result.cost_features.status != CostFeatureStatus::VALID ||
    !result.occupied_ratio || !result.unknown_ratio || !result.cost_exposure)
  {
    throw std::logic_error("feature modules returned inconsistent valid states");
  }

  const double score = weights.occupied * *result.occupied_ratio +
    weights.unknown * *result.unknown_ratio +
    weights.navigation_cost * *result.cost_exposure;
  result.risk_score = bounded_risk_score(score);
  result.status = RiskFeatureStatus::VALID;
  result.diagnostic = "all three corridor features are valid";
  return result;
}

}  // namespace tag_ch2
