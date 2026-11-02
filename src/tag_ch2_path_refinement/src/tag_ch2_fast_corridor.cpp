#include "tag_ch2_path_refinement/tag_ch2_fast_corridor.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

namespace tag_ch2
{

namespace
{
constexpr std::size_t kMaximumWorkspaceCells = 50000000U;
constexpr std::size_t kMaximumOffsetScanCount = 5000000U;

void checked_increment(std::size_t & value, const char * message)
{
  if (value == std::numeric_limits<std::size_t>::max()) {
    throw std::overflow_error(message);
  }
  ++value;
}

void add_touching_cells(
  const GridGeometry & geometry, long double x_cells, long double y_cells,
  long double tolerance_cells, std::vector<std::size_t> & cells)
{
  const long double low_col_value = std::floor(x_cells - tolerance_cells);
  const long double high_col_value = std::floor(x_cells + tolerance_cells);
  const long double low_row_value = std::floor(y_cells - tolerance_cells);
  const long double high_row_value = std::floor(y_cells + tolerance_cells);
  const long double integer_min = std::numeric_limits<std::int64_t>::min();
  const long double integer_max = std::numeric_limits<std::int64_t>::max();
  if (low_col_value < integer_min || high_col_value > integer_max ||
    low_row_value < integer_min || high_row_value > integer_max)
  {
    throw std::overflow_error("supercover cell coordinate is outside int64 range");
  }

  const auto low_col = static_cast<std::int64_t>(low_col_value);
  const auto high_col = static_cast<std::int64_t>(high_col_value);
  const auto low_row = static_cast<std::int64_t>(low_row_value);
  const auto high_row = static_cast<std::int64_t>(high_row_value);
  for (std::int64_t row = low_row; row <= high_row; ++row) {
    if (row < 0 || static_cast<std::size_t>(row) >= geometry.height) {
      continue;
    }
    for (std::int64_t col = low_col; col <= high_col; ++col) {
      if (col < 0 || static_cast<std::size_t>(col) >= geometry.width) {
        continue;
      }
      cells.push_back(
        static_cast<std::size_t>(row) * geometry.width + static_cast<std::size_t>(col));
    }
  }
}

long double next_grid_crossing_time(
  long double position, long double delta, long double tolerance_cells)
{
  if (delta > 0.0L) {
    const long double boundary = std::floor(position + tolerance_cells) + 1.0L;
    return (boundary - position) / delta;
  }
  if (delta < 0.0L) {
    const long double boundary = std::ceil(position - tolerance_cells) - 1.0L;
    return (boundary - position) / delta;
  }
  return std::numeric_limits<long double>::infinity();
}

std::size_t expansion_radius(
  const GridGeometry & geometry, double half_width)
{
  const long double radius = std::ceil(
    static_cast<long double>(half_width) / geometry.resolution) + 2.0L;
  if (!std::isfinite(radius) || radius < 0.0L ||
    radius > std::numeric_limits<std::size_t>::max())
  {
    throw std::overflow_error("corridor expansion radius is outside size_t range");
  }
  return static_cast<std::size_t>(radius);
}

std::size_t useful_radius_limit(const GridGeometry & geometry)
{
  const long double col_span = static_cast<long double>(geometry.width - 1U);
  const long double row_span = static_cast<long double>(geometry.height - 1U);
  const long double diagonal = std::ceil(std::hypot(col_span, row_span));
  if (diagonal > std::numeric_limits<std::size_t>::max()) {
    throw std::overflow_error("grid diagonal is outside size_t range");
  }
  return static_cast<std::size_t>(diagonal);
}
}  // namespace

FastCorridorWorkspace::FastCorridorWorkspace(
  const GridGeometry & geometry, std::uint32_t initial_generation)
{
  configure(geometry);
  generation_ = initial_generation;
}

void FastCorridorWorkspace::configure(const GridGeometry & geometry)
{
  const std::size_t count = grid_cell_count(geometry);
  if (count > kMaximumWorkspaceCells) {
    throw std::length_error("fast-corridor stamp workspace exceeds resource limit");
  }
  if (geometry.width > static_cast<std::size_t>(std::numeric_limits<std::int64_t>::max()) ||
    geometry.height > static_cast<std::size_t>(std::numeric_limits<std::int64_t>::max()))
  {
    throw std::length_error("fast-corridor grid dimension exceeds int64 range");
  }
  if (width_ != geometry.width || height_ != geometry.height || stamps_.size() != count) {
    width_ = geometry.width;
    height_ = geometry.height;
    stamps_.assign(count, 0U);
    generation_ = 0U;
    offset_cache_.clear();
  }
}

std::uint32_t FastCorridorWorkspace::begin_generation()
{
  if (generation_ == std::numeric_limits<std::uint32_t>::max()) {
    std::fill(stamps_.begin(), stamps_.end(), 0U);
    generation_ = 1U;
  } else {
    ++generation_;
  }
  return generation_;
}

const std::vector<FastCorridorWorkspace::CellOffset> &
FastCorridorWorkspace::disk_offsets(std::size_t radius)
{
  const auto existing = offset_cache_.find(radius);
  if (existing != offset_cache_.end()) {
    return existing->second;
  }

  const std::size_t col_limit = std::min(radius, width_ - 1U);
  const std::size_t row_limit = std::min(radius, height_ - 1U);
  if (col_limit > static_cast<std::size_t>(std::numeric_limits<std::int64_t>::max()) ||
    row_limit > static_cast<std::size_t>(std::numeric_limits<std::int64_t>::max()))
  {
    throw std::length_error("disk offset extent exceeds int64 range");
  }
  const std::size_t col_span = 2U * col_limit + 1U;
  const std::size_t row_span = 2U * row_limit + 1U;
  if (col_span > std::numeric_limits<std::size_t>::max() / row_span ||
    col_span * row_span > kMaximumOffsetScanCount)
  {
    throw std::length_error("disk offset table exceeds resource limit");
  }

  std::vector<CellOffset> offsets;
  const auto signed_col_limit = static_cast<std::int64_t>(col_limit);
  const auto signed_row_limit = static_cast<std::int64_t>(row_limit);
  const std::uint64_t squared_radius =
    static_cast<std::uint64_t>(radius) * static_cast<std::uint64_t>(radius);
  for (std::int64_t drow = -signed_row_limit; drow <= signed_row_limit; ++drow) {
    for (std::int64_t dcol = -signed_col_limit; dcol <= signed_col_limit; ++dcol) {
      const std::uint64_t squared_distance =
        static_cast<std::uint64_t>(drow * drow) +
        static_cast<std::uint64_t>(dcol * dcol);
      if (squared_distance <= squared_radius) {
        offsets.push_back({dcol, drow});
      }
    }
  }
  return offset_cache_.emplace(radius, std::move(offsets)).first->second;
}

std::size_t FastCorridorWorkspace::stamp_memory_bytes() const
{
  if (stamps_.capacity() >
    std::numeric_limits<std::size_t>::max() / sizeof(std::uint32_t))
  {
    throw std::overflow_error("stamp workspace byte count overflows size_t");
  }
  return stamps_.capacity() * sizeof(std::uint32_t);
}

std::size_t FastCorridorWorkspace::offset_cache_payload_bytes() const
{
  std::size_t bytes = 0U;
  for (const auto & entry : offset_cache_) {
    const std::size_t capacity = entry.second.capacity();
    if (capacity > (std::numeric_limits<std::size_t>::max() - bytes) / sizeof(CellOffset)) {
      throw std::overflow_error("offset cache byte count overflows size_t");
    }
    bytes += capacity * sizeof(CellOffset);
  }
  return bytes;
}

std::vector<std::size_t> generate_supercover_cells(
  const GridGeometry & geometry, const CorridorLocalGeometry & evaluation)
{
  validate_grid_geometry(geometry);
  if (evaluation.status == CorridorStatus::TRUNCATED) {
    return {};
  }
  if (!std::isfinite(evaluation.geometric_tolerance) ||
    evaluation.geometric_tolerance < 0.0)
  {
    throw std::invalid_argument("supercover tolerance must be finite and non-negative");
  }
  if (evaluation.geometric_tolerance > 1.0e-4 * geometry.resolution) {
    throw std::invalid_argument("supercover tolerance exceeds the A2.1 reliability bound");
  }
  if (!std::isfinite(evaluation.local_start.x) ||
    !std::isfinite(evaluation.local_start.y) ||
    !std::isfinite(evaluation.local_end.x) ||
    !std::isfinite(evaluation.local_end.y))
  {
    throw std::invalid_argument("supercover endpoints must have finite coordinates");
  }

  const long double resolution = geometry.resolution;
  const long double tolerance_cells = evaluation.geometric_tolerance / resolution;
  const long double x0 = static_cast<long double>(evaluation.local_start.x) / resolution;
  const long double y0 = static_cast<long double>(evaluation.local_start.y) / resolution;
  const long double x1 = static_cast<long double>(evaluation.local_end.x) / resolution;
  const long double y1 = static_cast<long double>(evaluation.local_end.y) / resolution;
  const long double dx = x1 - x0;
  const long double dy = y1 - y0;

  std::vector<std::size_t> cells;
  add_touching_cells(geometry, x0, y0, tolerance_cells, cells);
  if (dx == 0.0L && dy == 0.0L) {
    std::sort(cells.begin(), cells.end());
    cells.erase(std::unique(cells.begin(), cells.end()), cells.end());
    return cells;
  }

  long double next_x = next_grid_crossing_time(x0, dx, tolerance_cells);
  long double next_y = next_grid_crossing_time(y0, dy, tolerance_cells);
  const long double delta_x = dx == 0.0L ?
    std::numeric_limits<long double>::infinity() : 1.0L / std::abs(dx);
  const long double delta_y = dy == 0.0L ?
    std::numeric_limits<long double>::infinity() : 1.0L / std::abs(dy);
  const long double segment_length_cells = std::hypot(dx, dy);
  const long double parameter_tolerance = tolerance_cells /
    std::max(1.0L, segment_length_cells);
  const std::size_t maximum_size = std::numeric_limits<std::size_t>::max();
  if (geometry.height > maximum_size - 8U ||
    geometry.width > maximum_size - geometry.height - 8U)
  {
    throw std::overflow_error("supercover event bound overflows size_t");
  }
  const std::size_t maximum_events = geometry.width + geometry.height + 8U;
  long double current = 0.0L;

  for (std::size_t event = 0U; event < maximum_events && current < 1.0L; ++event) {
    const long double raw_next = std::min(next_x, next_y);
    const long double next = std::min(1.0L, std::max(current, raw_next));
    if (next > current) {
      const long double middle = (current + next) / 2.0L;
      add_touching_cells(
        geometry, x0 + middle * dx, y0 + middle * dy, tolerance_cells, cells);
    }
    add_touching_cells(
      geometry, x0 + next * dx, y0 + next * dy, tolerance_cells, cells);
    if (next >= 1.0L - parameter_tolerance) {
      current = 1.0L;
      break;
    }

    bool advanced = false;
    if (next_x <= next + parameter_tolerance) {
      next_x += delta_x;
      advanced = true;
    }
    if (next_y <= next + parameter_tolerance) {
      next_y += delta_y;
      advanced = true;
    }
    if (!advanced) {
      throw std::runtime_error("supercover traversal made no progress");
    }
    current = next;
  }
  if (current < 1.0L) {
    throw std::runtime_error("supercover traversal exceeded its event bound");
  }

  std::sort(cells.begin(), cells.end());
  cells.erase(std::unique(cells.begin(), cells.end()), cells.end());
  return cells;
}

FastCorridorResult generate_corridor_fast(
  const GridGeometry & geometry, const Point2d & world_start,
  const Point2d & world_end, double half_width,
  FastCorridorWorkspace & workspace)
{
  const CorridorLocalGeometry evaluation = evaluate_corridor_local_geometry(
    geometry, world_start, world_end, half_width);
  FastCorridorResult result;
  result.status = evaluation.status;
  result.grid_cell_count = grid_cell_count(geometry);
  result.geometry = geometry;
  if (evaluation.status == CorridorStatus::TRUNCATED) {
    return result;
  }

  workspace.configure(geometry);
  const std::uint32_t generation = workspace.begin_generation();
  const std::vector<std::size_t> centerline =
    generate_supercover_cells(geometry, evaluation);
  const std::size_t requested_radius = expansion_radius(geometry, half_width);
  const std::size_t radius = std::min(requested_radius, useful_radius_limit(geometry));
  const auto & offsets = workspace.disk_offsets(radius);

  result.statistics.supercover_cell_count = centerline.size();
  result.statistics.requested_expansion_radius_cells = requested_radius;
  result.statistics.expansion_radius_cells = radius;
  result.statistics.disk_offset_count = offsets.size();

  for (const std::size_t centerline_index : centerline) {
    const auto center_col = static_cast<std::int64_t>(centerline_index % geometry.width);
    const auto center_row = static_cast<std::int64_t>(centerline_index / geometry.width);
    for (const FastCorridorWorkspace::CellOffset & offset : offsets) {
      checked_increment(
        result.statistics.expansion_attempt_count,
        "fast-corridor expansion attempt count overflows size_t");
      const std::int64_t col = center_col + offset.dcol;
      const std::int64_t row = center_row + offset.drow;
      if (col < 0 || row < 0 ||
        static_cast<std::size_t>(col) >= geometry.width ||
        static_cast<std::size_t>(row) >= geometry.height)
      {
        continue;
      }
      checked_increment(
        result.statistics.in_bounds_candidate_visits,
        "fast-corridor candidate visit count overflows size_t");
      const std::size_t index =
        static_cast<std::size_t>(row) * geometry.width + static_cast<std::size_t>(col);
      if (workspace.stamps_[index] == generation) {
        continue;
      }
      workspace.stamps_[index] = generation;
      checked_increment(
        result.statistics.unique_candidate_count,
        "fast-corridor unique candidate count overflows size_t");
      checked_increment(
        result.statistics.distance_test_count,
        "fast-corridor distance test count overflows size_t");

      const Point2d center{
        static_cast<double>(
          (static_cast<long double>(col) + 0.5L) * geometry.resolution),
        static_cast<double>(
          (static_cast<long double>(row) + 0.5L) * geometry.resolution)};
      if (point_in_capsule(
          center, evaluation.local_start, evaluation.local_end,
          evaluation.effective_half_width))
      {
        result.cell_indices.push_back(index);
      }
    }
  }

  std::sort(result.cell_indices.begin(), result.cell_indices.end());
  result.statistics.final_cell_count = result.cell_indices.size();
  result.statistics.stamp_memory_bytes = workspace.stamp_memory_bytes();
  result.statistics.offset_cache_payload_bytes = workspace.offset_cache_payload_bytes();
  return result;
}

}  // namespace tag_ch2
