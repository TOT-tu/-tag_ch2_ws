#pragma once

#include "tag_ch2_path_refinement/tag_ch2_fast_corridor.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace tag_ch2
{

class ValidatedOccupancyGrid
{
public:
  ValidatedOccupancyGrid(GridGeometry geometry, std::vector<std::int8_t> occupancy);

  const GridGeometry & geometry() const {return geometry_;}
  std::size_t cell_count() const {return occupancy_.size();}
  std::int8_t value(std::size_t index) const;

private:
  GridGeometry geometry_;
  std::vector<std::int8_t> occupancy_;
};

enum class OccupancyFeatureStatus
{
  VALID,
  TRUNCATED,
  EMPTY_CORRIDOR
};

struct OccupancyFeatureResult
{
  OccupancyFeatureStatus status{OccupancyFeatureStatus::TRUNCATED};
  std::size_t corridor_cell_count{};
  std::size_t occupied_cell_count{};
  std::size_t unknown_cell_count{};
  std::optional<double> occupied_ratio;
  std::optional<double> unknown_ratio;
};

OccupancyFeatureResult compute_occupancy_features(
  const ValidatedOccupancyGrid & occupancy_grid,
  const FastCorridorResult & corridor,
  int occupied_threshold);

}  // namespace tag_ch2
