#pragma once

#include "tag_ch2_path_refinement/tag_ch2_geometry.hpp"

#include <cstddef>
#include <vector>

namespace tag_ch2
{

struct GridGeometry
{
  std::size_t width{};
  std::size_t height{};
  double resolution{};
  Point2d origin{};
  double yaw{};
};

struct GridCell
{
  std::size_t col{};
  std::size_t row{};

  bool operator==(const GridCell & other) const
  {
    return col == other.col && row == other.row;
  }
};

enum class CorridorStatus
{
  VALID,
  TRUNCATED
};

struct CorridorLocalGeometry
{
  Point2d local_start;
  Point2d local_end;
  double geometric_tolerance{};
  double effective_half_width{};
  CorridorStatus status{CorridorStatus::TRUNCATED};
};

struct CorridorReferenceResult
{
  CorridorStatus status{CorridorStatus::TRUNCATED};
  std::vector<std::size_t> cell_indices;
  std::size_t grid_cell_count{};
  GridGeometry geometry;
};

void validate_grid_geometry(const GridGeometry & geometry);
std::size_t grid_cell_count(const GridGeometry & geometry);
bool grid_geometry_exactly_equal(
  const GridGeometry & lhs, const GridGeometry & rhs);

Point2d map_local_to_world(const GridGeometry & geometry, const Point2d & local_point);
Point2d world_to_map_local(const GridGeometry & geometry, const Point2d & world_point);

Point2d cell_center_local(const GridGeometry & geometry, const GridCell & cell);
Point2d cell_center_world(const GridGeometry & geometry, const GridCell & cell);
std::size_t cell_linear_index(const GridGeometry & geometry, const GridCell & cell);
GridCell cell_from_linear_index(const GridGeometry & geometry, std::size_t index);

// Shared A2.1 numeric adaptation used by reference and accelerated enumeration.
CorridorLocalGeometry evaluate_corridor_local_geometry(
  const GridGeometry & geometry, const Point2d & world_start,
  const Point2d & world_end, double half_width);

CorridorStatus continuous_corridor_status(
  const GridGeometry & geometry, const Point2d & world_start,
  const Point2d & world_end, double half_width);

CorridorReferenceResult generate_corridor_bruteforce(
  const GridGeometry & geometry, const Point2d & world_start,
  const Point2d & world_end, double half_width);

}  // namespace tag_ch2
