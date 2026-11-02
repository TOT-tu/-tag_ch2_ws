#include "tag_ch2_path_refinement/tag_ch2_occupancy_features.hpp"

#include <stdexcept>
#include <utility>

namespace tag_ch2
{

ValidatedOccupancyGrid::ValidatedOccupancyGrid(
  GridGeometry geometry, std::vector<std::int8_t> occupancy)
: geometry_(geometry), occupancy_(std::move(occupancy))
{
  const std::size_t expected_count = grid_cell_count(geometry_);
  if (occupancy_.size() != expected_count) {
    throw std::invalid_argument("occupancy array size must equal grid width times height");
  }
  for (const std::int8_t value : occupancy_) {
    if (value < -1 || value > 100) {
      throw std::invalid_argument("occupancy encoding must be -1 or in [0, 100]");
    }
  }
}

std::int8_t ValidatedOccupancyGrid::value(std::size_t index) const
{
  if (index >= occupancy_.size()) {
    throw std::out_of_range("occupancy index is outside the grid");
  }
  return occupancy_[index];
}

OccupancyFeatureResult compute_occupancy_features(
  const ValidatedOccupancyGrid & occupancy_grid,
  const FastCorridorResult & corridor,
  int occupied_threshold)
{
  if (occupied_threshold < 0 || occupied_threshold > 100) {
    throw std::invalid_argument("occupied threshold must be in [0, 100]");
  }
  if (corridor.grid_cell_count != occupancy_grid.cell_count()) {
    throw std::invalid_argument("corridor grid size does not match occupancy grid size");
  }
  if (!grid_geometry_exactly_equal(corridor.geometry, occupancy_grid.geometry())) {
    throw std::invalid_argument("corridor geometry does not match occupancy grid geometry");
  }

  OccupancyFeatureResult result;
  if (corridor.status == CorridorStatus::TRUNCATED) {
    result.status = OccupancyFeatureStatus::TRUNCATED;
    return result;
  }
  if (corridor.cell_indices.empty()) {
    result.status = OccupancyFeatureStatus::EMPTY_CORRIDOR;
    return result;
  }

  result.status = OccupancyFeatureStatus::VALID;
  result.corridor_cell_count = corridor.cell_indices.size();
  std::size_t previous = 0U;
  bool have_previous = false;
  for (const std::size_t index : corridor.cell_indices) {
    if (index >= occupancy_grid.cell_count()) {
      throw std::out_of_range("corridor cell index is outside the occupancy grid");
    }
    if (have_previous && index <= previous) {
      throw std::invalid_argument(
              "corridor cell indices must be strictly increasing and unique");
    }
    previous = index;
    have_previous = true;

    const std::int8_t occupancy = occupancy_grid.value(index);
    if (occupancy == -1) {
      ++result.unknown_cell_count;
    } else if (occupancy >= occupied_threshold) {
      ++result.occupied_cell_count;
    }
  }

  const double denominator = static_cast<double>(result.corridor_cell_count);
  result.occupied_ratio = static_cast<double>(result.occupied_cell_count) / denominator;
  result.unknown_ratio = static_cast<double>(result.unknown_cell_count) / denominator;
  return result;
}

}  // namespace tag_ch2
