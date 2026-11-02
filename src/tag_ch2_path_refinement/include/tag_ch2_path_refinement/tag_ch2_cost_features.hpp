#pragma once

#include "tag_ch2_path_refinement/tag_ch2_fast_corridor.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace tag_ch2
{

class ValidatedCostGrid
{
public:
  ValidatedCostGrid(GridGeometry geometry, std::vector<std::uint8_t> costs);

  const GridGeometry & geometry() const {return geometry_;}
  std::size_t cell_count() const {return costs_.size();}
  std::uint8_t value(std::size_t index) const;

private:
  GridGeometry geometry_;
  std::vector<std::uint8_t> costs_;
};

enum class CostFeatureStatus
{
  VALID,
  TRUNCATED,
  EMPTY_CORRIDOR,
  NO_VALID_COST
};

struct CostFeatureResult
{
  CostFeatureStatus status{CostFeatureStatus::TRUNCATED};
  std::size_t corridor_cell_count{};
  std::size_t in_bounds_sample_count{};
  std::size_t valid_cost_sample_count{};
  std::size_t unknown_cost_sample_count{};
  std::size_t out_of_bounds_sample_count{};
  std::uint64_t accumulated_cost{};
  std::optional<double> cost_exposure;
  std::vector<std::optional<std::size_t>> mapped_cost_indices;
};

CostFeatureResult compute_navigation_cost_exposure(
  const GridGeometry & occupancy_geometry,
  const FastCorridorResult & corridor,
  const ValidatedCostGrid & cost_grid);

}  // namespace tag_ch2
