#pragma once

#include "tag_ch2_path_refinement/tag_ch2_grid_geometry.hpp"

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace tag_ch2
{

struct FastCorridorStatistics
{
  std::size_t supercover_cell_count{};
  std::size_t requested_expansion_radius_cells{};
  std::size_t expansion_radius_cells{};
  std::size_t disk_offset_count{};
  std::size_t expansion_attempt_count{};
  std::size_t in_bounds_candidate_visits{};
  std::size_t unique_candidate_count{};
  std::size_t distance_test_count{};
  std::size_t final_cell_count{};
  std::size_t stamp_memory_bytes{};
  std::size_t offset_cache_payload_bytes{};
};

struct FastCorridorResult
{
  CorridorStatus status{CorridorStatus::TRUNCATED};
  std::vector<std::size_t> cell_indices;
  std::size_t grid_cell_count{};
  GridGeometry geometry;
  FastCorridorStatistics statistics;
};

class FastCorridorWorkspace
{
public:
  FastCorridorWorkspace() = default;
  explicit FastCorridorWorkspace(
    const GridGeometry & geometry, std::uint32_t initial_generation = 0U);

  FastCorridorWorkspace(const FastCorridorWorkspace &) = delete;
  FastCorridorWorkspace & operator=(const FastCorridorWorkspace &) = delete;
  FastCorridorWorkspace(FastCorridorWorkspace &&) = default;
  FastCorridorWorkspace & operator=(FastCorridorWorkspace &&) = default;

  std::uint32_t generation() const {return generation_;}
  std::size_t stamp_memory_bytes() const;
  std::size_t offset_cache_payload_bytes() const;

private:
  struct CellOffset
  {
    std::int64_t dcol{};
    std::int64_t drow{};
  };

  void configure(const GridGeometry & geometry);
  std::uint32_t begin_generation();
  const std::vector<CellOffset> & disk_offsets(std::size_t radius);

  std::size_t width_{};
  std::size_t height_{};
  std::vector<std::uint32_t> stamps_;
  std::uint32_t generation_{};
  std::unordered_map<std::size_t, std::vector<CellOffset>> offset_cache_;

  friend FastCorridorResult generate_corridor_fast(
    const GridGeometry &, const Point2d &, const Point2d &, double,
    FastCorridorWorkspace &);
};

// Returns every in-map cell touched by the local segment, including corner and
// grid-boundary contacts. The evaluation must come from A2.1's shared helper.
std::vector<std::size_t> generate_supercover_cells(
  const GridGeometry & geometry, const CorridorLocalGeometry & evaluation);

// A workspace is mutable and intentionally not thread-safe. Use one instance
// per concurrently executing thread.
FastCorridorResult generate_corridor_fast(
  const GridGeometry & geometry, const Point2d & world_start,
  const Point2d & world_end, double half_width,
  FastCorridorWorkspace & workspace);

}  // namespace tag_ch2
