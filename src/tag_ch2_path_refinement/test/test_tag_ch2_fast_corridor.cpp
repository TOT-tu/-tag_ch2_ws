#include "tag_ch2_path_refinement/tag_ch2_fast_corridor.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <limits>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace
{
using namespace tag_ch2;

void require(bool condition, const std::string & message)
{
  if (!condition) {
    throw std::runtime_error(message);
  }
}

template<typename Exception, typename Function>
void require_throws(Function function, const std::string & message)
{
  try {
    function();
  } catch (const Exception &) {
    return;
  }
  throw std::runtime_error(message);
}

std::string format_indices(const std::vector<std::size_t> & indices)
{
  std::ostringstream stream;
  stream << '[';
  for (std::size_t index = 0U; index < indices.size(); ++index) {
    if (index > 0U) {
      stream << ',';
    }
    stream << indices[index];
  }
  stream << ']';
  return stream.str();
}

std::vector<std::size_t> difference(
  const std::vector<std::size_t> & lhs, const std::vector<std::size_t> & rhs)
{
  std::vector<std::size_t> result;
  std::set_difference(
    lhs.begin(), lhs.end(), rhs.begin(), rhs.end(), std::back_inserter(result));
  return result;
}

FastCorridorResult compare_with_reference(
  const GridGeometry & geometry, const Point2d & local_start,
  const Point2d & local_end, double half_width,
  FastCorridorWorkspace & workspace, const std::string & label)
{
  const Point2d world_start = map_local_to_world(geometry, local_start);
  const Point2d world_end = map_local_to_world(geometry, local_end);
  const CorridorReferenceResult reference = generate_corridor_bruteforce(
    geometry, world_start, world_end, half_width);
  const FastCorridorResult fast = generate_corridor_fast(
    geometry, world_start, world_end, half_width, workspace);
  if (fast.status != reference.status || fast.cell_indices != reference.cell_indices) {
    const CorridorLocalGeometry evaluation = evaluate_corridor_local_geometry(
      geometry, world_start, world_end, half_width);
    const std::vector<std::size_t> missing = difference(reference.cell_indices, fast.cell_indices);
    const std::vector<std::size_t> extra = difference(fast.cell_indices, reference.cell_indices);
    std::ostringstream message;
    message << std::setprecision(17)
            << label << " mismatch"
            << " map={W=" << geometry.width << ",H=" << geometry.height
            << ",h=" << geometry.resolution << ",origin=(" << geometry.origin.x
            << ',' << geometry.origin.y << "),yaw=" << geometry.yaw << '}'
            << " local_start=(" << local_start.x << ',' << local_start.y << ')'
            << " local_end=(" << local_end.x << ',' << local_end.y << ')'
            << " world_start=(" << world_start.x << ',' << world_start.y << ')'
            << " world_end=(" << world_end.x << ',' << world_end.y << ')'
            << " half_width=" << half_width
            << " tolerance=" << evaluation.geometric_tolerance
            << " reference=" << format_indices(reference.cell_indices)
            << " fast=" << format_indices(fast.cell_indices)
            << " missing=" << format_indices(missing)
            << " extra=" << format_indices(extra);
    throw std::runtime_error(message.str());
  }
  require(std::is_sorted(fast.cell_indices.begin(), fast.cell_indices.end()),
    label + ": fast result is not sorted");
  require(std::adjacent_find(fast.cell_indices.begin(), fast.cell_indices.end()) ==
    fast.cell_indices.end(), label + ": fast result contains duplicates");
  require(fast.statistics.final_cell_count == fast.cell_indices.size(),
    label + ": final-cell statistic is inconsistent");
  return fast;
}

struct PerformanceRecord
{
  std::size_t side{};
  long long reference_us{};
  long long fast_us{};
  FastCorridorStatistics statistics;
};
}  // namespace

int main()
{
  using namespace tag_ch2;
  std::vector<PerformanceRecord> performance;
  try {
    constexpr double kPi = 3.141592653589793238462643383279502884;
    const std::vector<std::size_t> expected_radius_one{
      29U, 30U, 31U, 32U, 33U,
      37U, 38U, 39U, 40U, 41U, 42U, 43U,
      47U, 48U, 49U, 50U, 51U};
    const std::vector<std::size_t> expected_zero{38U, 39U, 40U, 41U, 42U};

    const GridGeometry supercover_map{10U, 10U, 1.0, {0.0, 0.0}, 0.0};
    auto supercover = [&](const Point2d & start, const Point2d & end) {
        const CorridorLocalGeometry evaluation = evaluate_corridor_local_geometry(
          supercover_map, start, end, 0.0);
        return generate_supercover_cells(supercover_map, evaluation);
      };
    require(supercover({2.2, 4.2}, {6.8, 4.2}) ==
      std::vector<std::size_t>({42U, 43U, 44U, 45U, 46U}),
      "horizontal supercover failed");
    require(supercover({4.2, 2.2}, {4.2, 6.8}) ==
      std::vector<std::size_t>({24U, 34U, 44U, 54U, 64U}),
      "vertical supercover failed");
    const std::vector<std::size_t> vertex_expected{
      11U, 12U, 21U, 22U, 23U, 32U, 33U, 34U, 43U, 44U, 45U, 54U, 55U};
    require(supercover({2.0, 2.0}, {5.0, 5.0}) == vertex_expected,
      "vertex-touching supercover failed");
    require(supercover({5.0, 5.0}, {2.0, 2.0}) == vertex_expected,
      "reverse vertex-touching supercover failed");
    require(supercover({2.2, 4.0}, {5.8, 4.0}) ==
      std::vector<std::size_t>({32U, 33U, 34U, 35U, 42U, 43U, 44U, 45U}),
      "grid-boundary supercover failed");
    require(supercover({4.2, 4.2}, {4.2, 4.2}) == std::vector<std::size_t>({44U}),
      "zero-length supercover failed");
    const std::vector<std::pair<Point2d, Point2d>> supercover_symmetry_cases{
      {{2.2, 4.2}, {6.8, 4.2}},
      {{4.2, 2.2}, {4.2, 6.8}},
      {{2.2, 4.0}, {5.8, 4.0}},
      {{1.2, 2.3}, {8.4, 6.7}}};
    for (const auto & segment : supercover_symmetry_cases) {
      require(supercover(segment.first, segment.second) ==
        supercover(segment.second, segment.first),
        "supercover endpoint-swap invariance failed");
    }

    FastCorridorWorkspace workspace;
    const GridGeometry base{20U, 20U, 1.0, {0.0, 0.0}, 0.0};
    const std::vector<std::tuple<Point2d, Point2d, double, std::string>> deterministic{
      {{3.5, 10.5}, {16.5, 10.5}, 0.0, "horizontal-zero"},
      {{3.5, 10.5}, {16.5, 10.5}, 1.0, "horizontal-one"},
      {{10.5, 3.5}, {10.5, 16.5}, 2.0, "vertical-two"},
      {{3.5, 3.5}, {16.5, 16.5}, 0.2, "diagonal-small"},
      {{3.2, 5.2}, {16.8, 5.20000001}, 0.3, "near-horizontal"},
      {{5.2, 3.2}, {5.20000001, 16.8}, 0.3, "near-vertical"},
      {{10.5, 10.5}, {10.5, 10.5}, 1.0, "zero-length"},
      {{2.0, 2.0}, {17.0, 17.0}, 0.25, "through-vertices"},
      {{2.2, 8.0}, {17.8, 8.0}, 0.25, "along-grid-boundary"},
      {{3.5, 10.5}, {16.5, 10.5}, 0.05, "sub-resolution-width"}};
    for (const auto & test : deterministic) {
      const Point2d start = std::get<0>(test);
      const Point2d end = std::get<1>(test);
      const double width = std::get<2>(test);
      const std::string & label = std::get<3>(test);
      const FastCorridorResult forward = compare_with_reference(
        base, start, end, width, workspace, label);
      const FastCorridorResult reverse = compare_with_reference(
        base, end, start, width, workspace, label + "-reverse");
      require(forward.cell_indices == reverse.cell_indices,
        label + ": endpoint-swap result differs");
    }

    const std::vector<double> angles{
      0.0, 0.07, 0.3, kPi / 4.0, kPi / 2.0, -1.2, 2.8};
    for (const double angle : angles) {
      const GridGeometry geometry{9U, 9U, 1.0, {5.0, -17.0}, angle};
      const FastCorridorResult radius_one = compare_with_reference(
        geometry, {2.5, 4.5}, {6.5, 4.5}, 1.0, workspace, "rotation-radius-one");
      const FastCorridorResult zero = compare_with_reference(
        geometry, {2.5, 4.5}, {6.5, 4.5}, 0.0, workspace, "rotation-zero-width");
      require(radius_one.cell_indices == expected_radius_one,
        "rotated radius-one exact set failed");
      require(zero.cell_indices == expected_zero,
        "rotated zero-width exact set failed");

      const GridGeometry boundary{32U, 32U, 0.7, {5.0, -17.0}, angle};
      const FastCorridorResult touching = compare_with_reference(
        boundary, {1.4, 5.6}, {21.0, 5.6}, 1.4, workspace, "boundary-touching");
      require(touching.status == CorridorStatus::VALID, "boundary contact was not VALID");
      const FastCorridorResult truncated = compare_with_reference(
        boundary, {1.3, 5.6}, {21.0, 5.6}, 1.4, workspace, "boundary-truncated");
      require(truncated.status == CorridorStatus::TRUNCATED && truncated.cell_indices.empty(),
        "truncated corridor was not preserved");
    }

    const std::vector<GridGeometry> resolution_maps{
      {30U, 24U, 0.2, {12.0, -3.0}, 0.3},
      {30U, 24U, 0.5, {-20.0, 40.0}, -1.2},
      {30U, 24U, 1.7, {100.0, -80.0}, 2.8}};
    for (const GridGeometry & geometry : resolution_maps) {
      const double h = geometry.resolution;
      compare_with_reference(
        geometry, {5.5 * h, 5.5 * h}, {24.5 * h, 18.5 * h},
        1.3 * h, workspace, "resolution-translation");
    }

    const GridGeometry empty_map{3U, 3U, 1.0, {2.0, -4.0}, 0.3};
    const FastCorridorResult empty = compare_with_reference(
      empty_map, {0.1, 0.1}, {0.1, 0.1}, 0.0, workspace, "valid-empty");
    require(empty.status == CorridorStatus::VALID && empty.cell_indices.empty(),
      "valid empty corridor failed");

    std::mt19937_64 generator(20261030U);
    std::uniform_int_distribution<int> dimension_distribution(8, 28);
    std::uniform_real_distribution<double> unit(0.0, 1.0);
    std::uniform_real_distribution<double> angle_distribution(-kPi, kPi);
    std::uniform_real_distribution<double> origin_distribution(-100.0, 100.0);
    const double resolutions[]{0.2, 0.5, 1.0, 1.7};
    for (int trial = 0; trial < 5000; ++trial) {
      const std::size_t width = static_cast<std::size_t>(dimension_distribution(generator));
      const std::size_t height = static_cast<std::size_t>(dimension_distribution(generator));
      const double h = resolutions[trial % 4];
      const GridGeometry geometry{
        width, height, h,
        {origin_distribution(generator), origin_distribution(generator)},
        angle_distribution(generator)};
      double half_width = 1.5 * h * unit(generator);
      if (trial % 89 == 0) {
        half_width = 0.0;
      }
      const double margin = half_width + 0.25 * h;
      auto coordinate = [&](std::size_t cells) {
          const double upper = static_cast<double>(cells) * h - margin;
          return margin + (upper - margin) * unit(generator);
        };
      Point2d start{coordinate(width), coordinate(height)};
      Point2d end{coordinate(width), coordinate(height)};
      if (trial % 97 == 0) {
        end = start;
      } else if (trial % 53 == 0) {
        end.y = start.y + 1.0e-10 * h;
      } else if (trial % 59 == 0) {
        end.x = start.x + 1.0e-10 * h;
      }
      const FastCorridorResult random_result = compare_with_reference(
        geometry, start, end, half_width, workspace,
        "random-trial-" + std::to_string(trial));
      require(random_result.status == CorridorStatus::VALID,
        "generated random case was not VALID");
    }

    const GridGeometry generation_map{10U, 10U, 1.0, {0.0, 0.0}, 0.0};
    FastCorridorWorkspace overflow_workspace(
      generation_map, std::numeric_limits<std::uint32_t>::max());
    compare_with_reference(
      generation_map, {2.5, 5.5}, {7.5, 5.5}, 1.0,
      overflow_workspace, "generation-overflow");
    require(overflow_workspace.generation() == 1U,
      "generation overflow did not reset to one");

    FastCorridorWorkspace resize_workspace(generation_map);
    compare_with_reference(
      generation_map, {2.5, 5.5}, {7.5, 5.5}, 1.0,
      resize_workspace, "workspace-before-resize");
    const std::size_t cached_bytes = resize_workspace.offset_cache_payload_bytes();
    compare_with_reference(
      generation_map, {2.5, 4.5}, {7.5, 4.5}, 1.0,
      resize_workspace, "offset-cache-reuse");
    require(resize_workspace.offset_cache_payload_bytes() == cached_bytes,
      "same-radius offset table was not reused");
    const GridGeometry resized_map{12U, 8U, 1.0, {0.0, 0.0}, 0.0};
    compare_with_reference(
      resized_map, {2.5, 4.5}, {9.5, 4.5}, 1.0,
      resize_workspace, "workspace-after-resize");
    require(resize_workspace.stamp_memory_bytes() >= 12U * 8U * sizeof(std::uint32_t),
      "stamp workspace was not resized");

    require_throws<std::invalid_argument>(
      [&]() {
        generate_corridor_fast(base, {2.0, 2.0}, {4.0, 4.0}, -1.0, workspace);
      }, "negative half-width was not rejected");
    require_throws<std::invalid_argument>(
      [&]() {
        generate_corridor_fast(
          base, {std::numeric_limits<double>::quiet_NaN(), 2.0},
          {4.0, 4.0}, 1.0, workspace);
      }, "non-finite endpoint was not rejected");
    require_throws<std::invalid_argument>(
      [&]() {
        generate_corridor_fast(
          base, {2.0, 2.0}, {4.0, 4.0},
          std::numeric_limits<double>::infinity(), workspace);
      }, "non-finite half-width was not rejected");
    require_throws<std::invalid_argument>(
      [&]() {
        generate_corridor_fast(
          {0U, 10U, 1.0, {0.0, 0.0}, 0.0},
          {2.0, 2.0}, {4.0, 4.0}, 1.0, workspace);
      }, "invalid map was not rejected");
    require_throws<std::length_error>(
      [&]() {
        FastCorridorWorkspace excessive(
          {50000001U, 1U, 1.0, {0.0, 0.0}, 0.0});
      }, "excessive stamp workspace was not rejected");
    require_throws<std::length_error>(
      [&]() {
        const GridGeometry large_disk{2300U, 2300U, 1.0, {0.0, 0.0}, 0.0};
        FastCorridorWorkspace disk_workspace;
        generate_corridor_fast(
          large_disk, {1150.0, 1150.0}, {1150.0, 1150.0}, 1149.0, disk_workspace);
      }, "excessive disk offset table was not rejected");

    for (const std::size_t side : {100U, 500U, 1000U}) {
      const GridGeometry geometry{side, side, 1.0, {5.0, -17.0}, 0.3};
      const Point2d local_start{10.5, static_cast<double>(side) / 2.0 + 0.5};
      const Point2d local_end{
        static_cast<double>(side) - 10.5, static_cast<double>(side) / 2.0 + 0.5};
      const Point2d world_start = map_local_to_world(geometry, local_start);
      const Point2d world_end = map_local_to_world(geometry, local_end);

      const auto reference_begin = std::chrono::steady_clock::now();
      const CorridorReferenceResult reference = generate_corridor_bruteforce(
        geometry, world_start, world_end, 3.0);
      const auto reference_end = std::chrono::steady_clock::now();
      const auto fast_begin = std::chrono::steady_clock::now();
      FastCorridorWorkspace timed_workspace;
      const FastCorridorResult fast = generate_corridor_fast(
        geometry, world_start, world_end, 3.0, timed_workspace);
      const auto fast_end = std::chrono::steady_clock::now();
      require(fast.status == reference.status && fast.cell_indices == reference.cell_indices,
        "performance scenario set mismatch");
      performance.push_back({
        side,
        std::chrono::duration_cast<std::chrono::microseconds>(
          reference_end - reference_begin).count(),
        std::chrono::duration_cast<std::chrono::microseconds>(
          fast_end - fast_begin).count(),
        fast.statistics});
    }
  } catch (const std::exception & error) {
    std::cerr << "test_tag_ch2_fast_corridor: " << error.what() << '\n';
    return 1;
  }

  std::cout << "random_consistency_cases=5000\n";
  for (const PerformanceRecord & record : performance) {
    const FastCorridorStatistics & stats = record.statistics;
    std::cout << "performance side=" << record.side
              << " reference_us=" << record.reference_us
              << " fast_us=" << record.fast_us
              << " supercover=" << stats.supercover_cell_count
              << " radius=" << stats.expansion_radius_cells
              << " disk_offsets=" << stats.disk_offset_count
              << " expansion_attempts=" << stats.expansion_attempt_count
              << " in_bounds_visits=" << stats.in_bounds_candidate_visits
              << " unique_candidates=" << stats.unique_candidate_count
              << " final_cells=" << stats.final_cell_count
              << " stamp_bytes=" << stats.stamp_memory_bytes
              << " offset_bytes=" << stats.offset_cache_payload_bytes << '\n';
  }
  std::cout << "test_tag_ch2_fast_corridor: PASS\n";
  return 0;
}
