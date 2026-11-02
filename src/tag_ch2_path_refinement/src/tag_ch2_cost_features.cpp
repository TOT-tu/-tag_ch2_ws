#include "tag_ch2_path_refinement/tag_ch2_cost_features.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

namespace tag_ch2
{

namespace
{
double mapping_tolerance(
  const GridGeometry & occupancy_geometry, const GridGeometry & cost_geometry)
{
  const double occupancy_width =
    static_cast<double>(occupancy_geometry.width) * occupancy_geometry.resolution;
  const double occupancy_height =
    static_cast<double>(occupancy_geometry.height) * occupancy_geometry.resolution;
  const double cost_width = static_cast<double>(cost_geometry.width) * cost_geometry.resolution;
  const double cost_height = static_cast<double>(cost_geometry.height) * cost_geometry.resolution;
  long double scale = 0.0L;
  const double values[]{
    occupancy_geometry.resolution, cost_geometry.resolution,
    occupancy_geometry.origin.x, occupancy_geometry.origin.y,
    cost_geometry.origin.x, cost_geometry.origin.y,
    occupancy_width, occupancy_height, cost_width, cost_height,
    std::abs(occupancy_geometry.origin.x) + occupancy_width,
    std::abs(occupancy_geometry.origin.y) + occupancy_height,
    std::abs(cost_geometry.origin.x) + cost_width,
    std::abs(cost_geometry.origin.y) + cost_height};
  for (const double value : values) {
    scale = std::max(scale, std::abs(static_cast<long double>(value)));
  }
  const long double tolerance = 64.0L *
    std::numeric_limits<double>::epsilon() * scale;
  const long double maximum = 1.0e-4L * std::min(
    occupancy_geometry.resolution, cost_geometry.resolution);
  if (!std::isfinite(tolerance) || tolerance > maximum) {
    throw std::domain_error("map scale is too large for reliable cost-grid sampling");
  }
  const double result = static_cast<double>(tolerance);
  if (result == 0.0 && tolerance > 0.0L) {
    throw std::domain_error("cost-grid mapping tolerance is not representable");
  }
  return result;
}

std::optional<std::size_t> cost_index_for_world_point(
  const GridGeometry & geometry, const Point2d & world_point, double tolerance)
{
  const Point2d local = world_to_map_local(geometry, world_point);
  const long double tolerance_cells = tolerance / geometry.resolution;
  long double col_coordinate = static_cast<long double>(local.x) / geometry.resolution;
  long double row_coordinate = static_cast<long double>(local.y) / geometry.resolution;
  const long double nearest_col = std::round(col_coordinate);
  const long double nearest_row = std::round(row_coordinate);
  if (std::abs(col_coordinate - nearest_col) <= tolerance_cells) {
    col_coordinate = nearest_col;
  }
  if (std::abs(row_coordinate - nearest_row) <= tolerance_cells) {
    row_coordinate = nearest_row;
  }
  if (col_coordinate < 0.0L || row_coordinate < 0.0L ||
    col_coordinate >= static_cast<long double>(geometry.width) ||
    row_coordinate >= static_cast<long double>(geometry.height))
  {
    return std::nullopt;
  }
  const std::size_t col = static_cast<std::size_t>(std::floor(col_coordinate));
  const std::size_t row = static_cast<std::size_t>(std::floor(row_coordinate));
  return row * geometry.width + col;
}
}  // namespace

ValidatedCostGrid::ValidatedCostGrid(
  GridGeometry geometry, std::vector<std::uint8_t> costs)
: geometry_(geometry), costs_(std::move(costs))
{
  const std::size_t expected_count = grid_cell_count(geometry_);
  if (costs_.size() != expected_count) {
    throw std::invalid_argument("cost array size must equal grid width times height");
  }
}

std::uint8_t ValidatedCostGrid::value(std::size_t index) const
{
  if (index >= costs_.size()) {
    throw std::out_of_range("cost index is outside the grid");
  }
  return costs_[index];
}

CostFeatureResult compute_navigation_cost_exposure(
  const GridGeometry & occupancy_geometry,
  const FastCorridorResult & corridor,
  const ValidatedCostGrid & cost_grid)
{
  validate_grid_geometry(occupancy_geometry);
  if (!grid_geometry_exactly_equal(corridor.geometry, occupancy_geometry) ||
    corridor.grid_cell_count != grid_cell_count(occupancy_geometry))
  {
    throw std::invalid_argument("corridor geometry does not match occupancy geometry");
  }

  CostFeatureResult result;
  if (corridor.status == CorridorStatus::TRUNCATED) {
    result.status = CostFeatureStatus::TRUNCATED;
    return result;
  }
  if (corridor.cell_indices.empty()) {
    result.status = CostFeatureStatus::EMPTY_CORRIDOR;
    return result;
  }

  const double tolerance = mapping_tolerance(occupancy_geometry, cost_grid.geometry());
  result.corridor_cell_count = corridor.cell_indices.size();
  result.mapped_cost_indices.reserve(corridor.cell_indices.size());
  std::size_t previous = 0U;
  bool have_previous = false;
  for (const std::size_t occupancy_index : corridor.cell_indices) {
    if (occupancy_index >= corridor.grid_cell_count) {
      throw std::out_of_range("corridor index is outside occupancy geometry");
    }
    if (have_previous && occupancy_index <= previous) {
      throw std::invalid_argument("corridor indices must be strictly increasing and unique");
    }
    previous = occupancy_index;
    have_previous = true;

    const GridCell occupancy_cell = cell_from_linear_index(
      occupancy_geometry, occupancy_index);
    const Point2d world_center = cell_center_world(occupancy_geometry, occupancy_cell);
    const std::optional<std::size_t> cost_index = cost_index_for_world_point(
      cost_grid.geometry(), world_center, tolerance);
    result.mapped_cost_indices.push_back(cost_index);
    if (!cost_index.has_value()) {
      ++result.out_of_bounds_sample_count;
      continue;
    }
    ++result.in_bounds_sample_count;
    const std::uint8_t cost = cost_grid.value(*cost_index);
    if (cost == 255U) {
      ++result.unknown_cost_sample_count;
      continue;
    }
    ++result.valid_cost_sample_count;
    if (result.accumulated_cost >
      std::numeric_limits<std::uint64_t>::max() - cost)
    {
      throw std::overflow_error("accumulated navigation cost overflows uint64");
    }
    result.accumulated_cost += cost;
  }

  if (result.valid_cost_sample_count == 0U) {
    result.status = CostFeatureStatus::NO_VALID_COST;
    return result;
  }
  result.status = CostFeatureStatus::VALID;
  result.cost_exposure = static_cast<double>(result.accumulated_cost) /
    (static_cast<double>(result.valid_cost_sample_count) * 254.0);
  return result;
}

}  // namespace tag_ch2
