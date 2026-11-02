#include "tag_ch2_path_refinement/tag_ch2_grid_geometry.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>

namespace tag_ch2
{

namespace
{
void validate_point(const Point2d & point, const char * name)
{
  if (!std::isfinite(point.x) || !std::isfinite(point.y)) {
    throw std::invalid_argument(std::string(name) + " must have finite coordinates");
  }
}

double finite_double(long double value, const char * message)
{
  const long double maximum = std::numeric_limits<double>::max();
  if (!std::isfinite(value) || value > maximum || value < -maximum) {
    throw std::overflow_error(message);
  }
  return static_cast<double>(value);
}

double map_extent(std::size_t cells, double resolution)
{
  return finite_double(
    static_cast<long double>(cells) * resolution,
    "grid physical extent is outside the finite double range");
}

void validate_cell(const GridGeometry & geometry, const GridCell & cell)
{
  if (cell.col >= geometry.width || cell.row >= geometry.height) {
    throw std::out_of_range("grid cell index is outside the map");
  }
}

Point2d transform_local_to_world_validated(
  const GridGeometry & geometry, const Point2d & local_point)
{
  validate_point(local_point, "map-local point");
  const long double angle = geometry.yaw;
  const long double cosine = std::cos(angle);
  const long double sine = std::sin(angle);
  const long double world_x = static_cast<long double>(geometry.origin.x) +
    cosine * local_point.x - sine * local_point.y;
  const long double world_y = static_cast<long double>(geometry.origin.y) +
    sine * local_point.x + cosine * local_point.y;
  return {
    finite_double(world_x, "local-to-world x coordinate is outside the finite double range"),
    finite_double(world_y, "local-to-world y coordinate is outside the finite double range")};
}

Point2d transform_world_to_local_validated(
  const GridGeometry & geometry, const Point2d & world_point)
{
  validate_point(world_point, "world point");
  const long double translated_x =
    static_cast<long double>(world_point.x) - geometry.origin.x;
  const long double translated_y =
    static_cast<long double>(world_point.y) - geometry.origin.y;
  const long double angle = geometry.yaw;
  const long double cosine = std::cos(angle);
  const long double sine = std::sin(angle);
  const long double local_x = cosine * translated_x + sine * translated_y;
  const long double local_y = -sine * translated_x + cosine * translated_y;
  return {
    finite_double(local_x, "world-to-local x coordinate is outside the finite double range"),
    finite_double(local_y, "world-to-local y coordinate is outside the finite double range")};
}

AxisAlignedRectangle local_map_rectangle(const GridGeometry & geometry)
{
  return {0.0, map_extent(geometry.width, geometry.resolution),
    0.0, map_extent(geometry.height, geometry.resolution)};
}

void validate_half_width(double half_width)
{
  if (!std::isfinite(half_width) || half_width < 0.0) {
    throw std::invalid_argument("corridor half-width must be finite and non-negative");
  }
}

double geometric_tolerance(
  const GridGeometry & geometry, const Point2d & world_start,
  const Point2d & world_end, const Point2d & local_start,
  const Point2d & local_end, double half_width,
  const AxisAlignedRectangle & rectangle)
{
  long double scale = 0.0L;
  const double values[]{
    geometry.resolution,
    geometry.origin.x, geometry.origin.y,
    world_start.x, world_start.y, world_end.x, world_end.y,
    local_start.x, local_start.y, local_end.x, local_end.y,
    rectangle.x_max, rectangle.y_max, half_width};
  for (const double value : values) {
    scale = std::max(scale, std::abs(static_cast<long double>(value)));
  }

  constexpr long double kRoundoffSafetyFactor = 64.0L;
  constexpr long double kMaximumResolutionFraction = 1.0e-4L;
  const long double tolerance = kRoundoffSafetyFactor *
    std::numeric_limits<double>::epsilon() * scale;
  const long double maximum_tolerance =
    kMaximumResolutionFraction * geometry.resolution;
  if (!std::isfinite(tolerance) || tolerance > maximum_tolerance) {
    throw std::domain_error(
            "map/world coordinate scale is too large for reliable cell classification");
  }
  const double result = finite_double(
    tolerance, "geometric tolerance is outside the finite double range");
  if (result == 0.0 && tolerance > 0.0L) {
    throw std::domain_error("geometric tolerance is below the representable double range");
  }
  return result;
}

bool lower_bound_satisfied(double value, double lower_bound, double tolerance)
{
  return value >= lower_bound || lower_bound - value <= tolerance;
}

bool upper_bound_satisfied(double value, double upper_bound, double tolerance)
{
  return value <= upper_bound || value - upper_bound <= tolerance;
}

bool capsule_inside_rectangle_with_tolerance(
  const Point2d & local_start, const Point2d & local_end, double half_width,
  const AxisAlignedRectangle & rectangle, double tolerance)
{
  const AxisAlignedRectangle capsule =
    capsule_bounding_box(local_start, local_end, half_width);
  return lower_bound_satisfied(capsule.x_min, rectangle.x_min, tolerance) &&
         upper_bound_satisfied(capsule.x_max, rectangle.x_max, tolerance) &&
         lower_bound_satisfied(capsule.y_min, rectangle.y_min, tolerance) &&
         upper_bound_satisfied(capsule.y_max, rectangle.y_max, tolerance);
}

}  // namespace

void validate_grid_geometry(const GridGeometry & geometry)
{
  if (geometry.width == 0U || geometry.height == 0U) {
    throw std::invalid_argument("grid width and height must be positive");
  }
  if (!std::isfinite(geometry.resolution) || geometry.resolution <= 0.0) {
    throw std::invalid_argument("grid resolution must be finite and positive");
  }
  validate_point(geometry.origin, "grid origin");
  if (!std::isfinite(geometry.yaw)) {
    throw std::invalid_argument("grid yaw must be finite");
  }
  if (geometry.width > std::numeric_limits<std::size_t>::max() / geometry.height) {
    throw std::overflow_error("grid width times height overflows size_t");
  }
  (void)map_extent(geometry.width, geometry.resolution);
  (void)map_extent(geometry.height, geometry.resolution);
}

std::size_t grid_cell_count(const GridGeometry & geometry)
{
  validate_grid_geometry(geometry);
  return geometry.width * geometry.height;
}

bool grid_geometry_exactly_equal(
  const GridGeometry & lhs, const GridGeometry & rhs)
{
  return lhs.width == rhs.width && lhs.height == rhs.height &&
         lhs.resolution == rhs.resolution &&
         lhs.origin.x == rhs.origin.x && lhs.origin.y == rhs.origin.y &&
         lhs.yaw == rhs.yaw;
}

Point2d map_local_to_world(const GridGeometry & geometry, const Point2d & local_point)
{
  validate_grid_geometry(geometry);
  return transform_local_to_world_validated(geometry, local_point);
}

Point2d world_to_map_local(const GridGeometry & geometry, const Point2d & world_point)
{
  validate_grid_geometry(geometry);
  return transform_world_to_local_validated(geometry, world_point);
}

Point2d cell_center_local(const GridGeometry & geometry, const GridCell & cell)
{
  validate_grid_geometry(geometry);
  validate_cell(geometry, cell);
  const long double resolution = geometry.resolution;
  return {
    finite_double(
      (static_cast<long double>(cell.col) + 0.5L) * resolution,
      "cell-center x coordinate is outside the finite double range"),
    finite_double(
      (static_cast<long double>(cell.row) + 0.5L) * resolution,
      "cell-center y coordinate is outside the finite double range")};
}

Point2d cell_center_world(const GridGeometry & geometry, const GridCell & cell)
{
  const Point2d local_center = cell_center_local(geometry, cell);
  return transform_local_to_world_validated(geometry, local_center);
}

std::size_t cell_linear_index(const GridGeometry & geometry, const GridCell & cell)
{
  validate_grid_geometry(geometry);
  validate_cell(geometry, cell);
  return cell.row * geometry.width + cell.col;
}

GridCell cell_from_linear_index(const GridGeometry & geometry, std::size_t index)
{
  const std::size_t count = grid_cell_count(geometry);
  if (index >= count) {
    throw std::out_of_range("linear grid index is outside the map");
  }
  return {index % geometry.width, index / geometry.width};
}

CorridorLocalGeometry evaluate_corridor_local_geometry(
  const GridGeometry & geometry, const Point2d & world_start,
  const Point2d & world_end, double half_width)
{
  validate_grid_geometry(geometry);
  validate_half_width(half_width);
  const Point2d local_start = transform_world_to_local_validated(geometry, world_start);
  const Point2d local_end = transform_world_to_local_validated(geometry, world_end);
  const AxisAlignedRectangle rectangle = local_map_rectangle(geometry);
  const double tolerance = geometric_tolerance(
    geometry, world_start, world_end, local_start, local_end, half_width, rectangle);
  const double effective_half_width = finite_double(
    static_cast<long double>(half_width) + tolerance,
    "half-width plus geometric tolerance is outside the finite double range");
  const bool fully_inside = capsule_inside_rectangle_with_tolerance(
    local_start, local_end, half_width, rectangle, tolerance);
  return {
    local_start,
    local_end,
    tolerance,
    effective_half_width,
    fully_inside ? CorridorStatus::VALID : CorridorStatus::TRUNCATED};
}

CorridorStatus continuous_corridor_status(
  const GridGeometry & geometry, const Point2d & world_start,
  const Point2d & world_end, double half_width)
{
  const CorridorLocalGeometry evaluation = evaluate_corridor_local_geometry(
    geometry, world_start, world_end, half_width);
  return evaluation.status;
}

CorridorReferenceResult generate_corridor_bruteforce(
  const GridGeometry & geometry, const Point2d & world_start,
  const Point2d & world_end, double half_width)
{
  const CorridorLocalGeometry evaluation = evaluate_corridor_local_geometry(
    geometry, world_start, world_end, half_width);
  const std::size_t count = geometry.width * geometry.height;

  CorridorReferenceResult result;
  result.status = evaluation.status;
  result.grid_cell_count = count;
  result.geometry = geometry;
  if (evaluation.status == CorridorStatus::TRUNCATED) {
    return result;
  }

  for (std::size_t row = 0U; row < geometry.height; ++row) {
    for (std::size_t col = 0U; col < geometry.width; ++col) {
      const Point2d center{
        finite_double(
          (static_cast<long double>(col) + 0.5L) * geometry.resolution,
          "cell-center x coordinate is outside the finite double range"),
        finite_double(
          (static_cast<long double>(row) + 0.5L) * geometry.resolution,
          "cell-center y coordinate is outside the finite double range")};
      if (point_in_capsule(
          center, evaluation.local_start, evaluation.local_end,
          evaluation.effective_half_width))
      {
        result.cell_indices.push_back(row * geometry.width + col);
      }
    }
  }
  return result;
}

}  // namespace tag_ch2
