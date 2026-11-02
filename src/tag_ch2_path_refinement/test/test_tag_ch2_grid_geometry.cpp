#include "tag_ch2_path_refinement/tag_ch2_grid_geometry.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <limits>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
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

void require_near(double actual, double expected, double tolerance, const std::string & message)
{
  if (!std::isfinite(actual) || std::abs(actual - expected) > tolerance) {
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

void require_indices(
  const CorridorReferenceResult & result, const std::vector<std::size_t> & expected,
  const std::string & message)
{
  require(result.status == CorridorStatus::VALID, message + ": status is not VALID");
  require(result.cell_indices == expected, message + ": wrong cell-index set");
  require(std::is_sorted(result.cell_indices.begin(), result.cell_indices.end()),
    message + ": indices are not sorted");
  require(std::adjacent_find(result.cell_indices.begin(), result.cell_indices.end()) ==
    result.cell_indices.end(), message + ": duplicate index found");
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
}  // namespace

int main()
{
  using namespace tag_ch2;
  std::vector<std::size_t> horizontal_zero_indices;
  std::vector<std::size_t> horizontal_capsule_indices;
  std::vector<std::size_t> point_disk_indices;
  try {
    constexpr double kPi = 3.141592653589793238462643383279502884;
    const GridGeometry base{10U, 10U, 1.0, {0.0, 0.0}, 0.0};
    const Point2d center_00 = cell_center_local(base, {0U, 0U});
    const Point2d center_23 = cell_center_local(base, {2U, 3U});
    require_near(center_00.x, 0.5, 1.0e-15, "cell(0,0) local x failed");
    require_near(center_00.y, 0.5, 1.0e-15, "cell(0,0) local y failed");
    require_near(center_23.x, 2.5, 1.0e-15, "cell(2,3) local x failed");
    require_near(center_23.y, 3.5, 1.0e-15, "cell(2,3) local y failed");
    require(cell_linear_index(base, {2U, 3U}) == 32U, "linear index rule failed");
    require(cell_from_linear_index(base, 32U) == GridCell{2U, 3U},
      "inverse linear index failed");

    const GridGeometry translated{10U, 10U, 1.0, {10.0, 20.0}, 0.0};
    const Point2d translated_center = cell_center_world(translated, {0U, 0U});
    require_near(translated_center.x, 10.5, 1.0e-14, "translated center x failed");
    require_near(translated_center.y, 20.5, 1.0e-14, "translated center y failed");

    const GridGeometry rotated{10U, 10U, 1.0, {10.0, 20.0}, kPi / 2.0};
    const Point2d rotated_center = cell_center_world(rotated, {0U, 0U});
    require_near(rotated_center.x, 9.5, 1.0e-14, "rotated center x failed");
    require_near(rotated_center.y, 20.5, 1.0e-14, "rotated center y failed");
    const Point2d recovered_center = world_to_map_local(rotated, rotated_center);
    require_near(recovered_center.x, 0.5, 1.0e-14, "inverse rotation x failed");
    require_near(recovered_center.y, 0.5, 1.0e-14, "inverse rotation y failed");

    const GridGeometry grid9{9U, 9U, 1.0, {0.0, 0.0}, 0.0};
    const Point2d horizontal_start{2.5, 4.5};
    const Point2d horizontal_end{6.5, 4.5};
    const CorridorReferenceResult horizontal_zero = generate_corridor_bruteforce(
      grid9, horizontal_start, horizontal_end, 0.0);
    horizontal_zero_indices = horizontal_zero.cell_indices;
    require_indices(horizontal_zero, {38U, 39U, 40U, 41U, 42U},
      "horizontal zero-width corridor");
    require(horizontal_zero.grid_cell_count == 81U, "wrong grid cell count in result");

    const CorridorReferenceResult horizontal_capsule = generate_corridor_bruteforce(
      grid9, horizontal_start, horizontal_end, 1.0);
    horizontal_capsule_indices = horizontal_capsule.cell_indices;
    require_indices(horizontal_capsule,
      {29U, 30U, 31U, 32U, 33U,
       37U, 38U, 39U, 40U, 41U, 42U, 43U,
       47U, 48U, 49U, 50U, 51U},
      "horizontal radius-one capsule");

    const CorridorReferenceResult point_disk = generate_corridor_bruteforce(
      grid9, {4.5, 4.5}, {4.5, 4.5}, 1.0);
    point_disk_indices = point_disk.cell_indices;
    require_indices(point_disk, {31U, 39U, 40U, 41U, 49U},
      "zero-length radius-one disk");

    const CorridorReferenceResult valid_empty = generate_corridor_bruteforce(
      {3U, 3U, 1.0, {0.0, 0.0}, 0.0}, {0.1, 0.1}, {0.1, 0.1}, 0.0);
    require(valid_empty.status == CorridorStatus::VALID && valid_empty.cell_indices.empty(),
      "VALID empty corridor was not preserved");

    const std::vector<std::pair<Point2d, Point2d>> fixed_segments{
      {{2.5, 4.5}, {6.5, 4.5}},
      {{4.5, 2.5}, {4.5, 6.5}},
      {{2.5, 2.5}, {6.5, 6.5}}};
    for (const auto & segment : fixed_segments) {
      const auto forward = generate_corridor_bruteforce(
        grid9, segment.first, segment.second, 0.4);
      const auto reverse = generate_corridor_bruteforce(
        grid9, segment.second, segment.first, 0.4);
      require(forward.status == reverse.status && forward.cell_indices == reverse.cell_indices,
        "fixed endpoint-swap invariance failed");
    }

    std::mt19937 generator(20261030U);
    std::uniform_real_distribution<double> coordinate(2.0, 7.0);
    for (int trial = 0; trial < 200; ++trial) {
      const Point2d start{coordinate(generator), coordinate(generator)};
      const Point2d end{coordinate(generator), coordinate(generator)};
      const auto forward = generate_corridor_bruteforce(grid9, start, end, 0.5);
      const auto reverse = generate_corridor_bruteforce(grid9, end, start, 0.5);
      require(forward.status == CorridorStatus::VALID && reverse.status == CorridorStatus::VALID,
        "random segment unexpectedly truncated");
      require(forward.cell_indices == reverse.cell_indices,
        "random endpoint-swap index set failed");
      require(std::is_sorted(forward.cell_indices.begin(), forward.cell_indices.end()) &&
        std::adjacent_find(forward.cell_indices.begin(), forward.cell_indices.end()) ==
        forward.cell_indices.end(), "random result ordering or uniqueness failed");
    }

    const GridGeometry boundary_map{10U, 10U, 1.0, {0.0, 0.0}, 0.0};
    require(continuous_corridor_status(boundary_map, {2.0, 5.0}, {8.0, 5.0}, 1.0) ==
      CorridorStatus::VALID, "interior boundary classification failed");
    require(continuous_corridor_status(boundary_map, {0.5, 5.0}, {8.0, 5.0}, 1.0) ==
      CorridorStatus::TRUNCATED, "left truncation failed");
    require(continuous_corridor_status(boundary_map, {2.0, 5.0}, {9.5, 5.0}, 1.0) ==
      CorridorStatus::TRUNCATED, "right truncation failed");
    require(continuous_corridor_status(boundary_map, {2.0, 0.5}, {8.0, 5.0}, 1.0) ==
      CorridorStatus::TRUNCATED, "bottom truncation failed");
    require(continuous_corridor_status(boundary_map, {2.0, 5.0}, {8.0, 9.5}, 1.0) ==
      CorridorStatus::TRUNCATED, "top truncation failed");
    require(continuous_corridor_status(boundary_map, {1.0, 5.0}, {9.0, 5.0}, 1.0) ==
      CorridorStatus::VALID, "exact boundary contact failed");
    require(continuous_corridor_status(boundary_map, {-0.1, 5.0}, {8.0, 5.0}, 0.0) ==
      CorridorStatus::TRUNCATED, "outside endpoint classification failed");
    const auto truncated = generate_corridor_bruteforce(
      boundary_map, {0.5, 5.0}, {8.0, 5.0}, 1.0);
    require(truncated.status == CorridorStatus::TRUNCATED && truncated.cell_indices.empty(),
      "truncated corridor was enumerated or mislabeled");

    const std::vector<double> regression_angles{
      0.0, 0.07, 0.3, kPi / 4.0, kPi / 2.0, -1.2, 2.8};
    const Point2d relative_start{2.5, 4.5};
    const Point2d relative_end{6.5, 4.5};
    bool all_rotation_regressions_pass = true;
    for (const double angle : regression_angles) {
      const GridGeometry rotated_grid{9U, 9U, 1.0, {5.0, -17.0}, angle};
      const Point2d world_start = map_local_to_world(rotated_grid, relative_start);
      const Point2d world_end = map_local_to_world(rotated_grid, relative_end);
      const auto radius_one = generate_corridor_bruteforce(
        rotated_grid, world_start, world_end, 1.0);
      const auto zero_width = generate_corridor_bruteforce(
        rotated_grid, world_start, world_end, 0.0);

      const GridGeometry boundary_grid{32U, 32U, 0.7, {5.0, -17.0}, angle};
      const Point2d boundary_start = map_local_to_world(boundary_grid, {1.4, 5.6});
      const Point2d boundary_end = map_local_to_world(boundary_grid, {21.0, 5.6});
      const CorridorStatus touching_status = continuous_corridor_status(
        boundary_grid, boundary_start, boundary_end, 1.4);
      const auto touching_result = generate_corridor_bruteforce(
        boundary_grid, boundary_start, boundary_end, 1.4);
      const Point2d outside_start = map_local_to_world(boundary_grid, {1.3, 5.6});
      const CorridorStatus outside_status = continuous_corridor_status(
        boundary_grid, outside_start, boundary_end, 1.4);
      const auto outside_result = generate_corridor_bruteforce(
        boundary_grid, outside_start, boundary_end, 1.4);

      const bool angle_passes =
        radius_one.status == CorridorStatus::VALID &&
        radius_one.cell_indices == horizontal_capsule_indices &&
        zero_width.status == CorridorStatus::VALID &&
        zero_width.cell_indices == horizontal_zero_indices &&
        touching_status == CorridorStatus::VALID &&
        touching_result.status == touching_status &&
        outside_status == CorridorStatus::TRUNCATED &&
        outside_result.status == outside_status &&
        std::find(radius_one.cell_indices.begin(), radius_one.cell_indices.end(), 22U) ==
        radius_one.cell_indices.end();
      all_rotation_regressions_pass = all_rotation_regressions_pass && angle_passes;
      std::cout << "rotation_angle=" << angle
                << " radius_one_count=" << radius_one.cell_indices.size()
                << " zero_width_count=" << zero_width.cell_indices.size()
                << " touching="
                << (touching_status == CorridorStatus::VALID ? "VALID" : "TRUNCATED")
                << " outside="
                << (outside_status == CorridorStatus::VALID ? "VALID" : "TRUNCATED") << '\n';
    }
    require(all_rotation_regressions_pass,
      "rotated-map tolerance regression matrix failed");

    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double infinity = std::numeric_limits<double>::infinity();
    require_throws<std::invalid_argument>(
      [&]() {validate_grid_geometry({0U, 1U, 1.0, {0.0, 0.0}, 0.0});},
      "zero width was not rejected");
    require_throws<std::invalid_argument>(
      [&]() {validate_grid_geometry({1U, 0U, 1.0, {0.0, 0.0}, 0.0});},
      "zero height was not rejected");
    require_throws<std::invalid_argument>(
      [&]() {validate_grid_geometry({1U, 1U, 0.0, {0.0, 0.0}, 0.0});},
      "zero resolution was not rejected");
    require_throws<std::invalid_argument>(
      [&]() {validate_grid_geometry({1U, 1U, -1.0, {0.0, 0.0}, 0.0});},
      "negative resolution was not rejected");
    require_throws<std::invalid_argument>(
      [&]() {validate_grid_geometry({1U, 1U, nan, {0.0, 0.0}, 0.0});},
      "NaN resolution was not rejected");
    require_throws<std::invalid_argument>(
      [&]() {validate_grid_geometry({1U, 1U, infinity, {0.0, 0.0}, 0.0});},
      "infinite resolution was not rejected");
    require_throws<std::invalid_argument>(
      [&]() {validate_grid_geometry({1U, 1U, 1.0, {nan, 0.0}, 0.0});},
      "non-finite origin was not rejected");
    require_throws<std::invalid_argument>(
      [&]() {validate_grid_geometry({1U, 1U, 1.0, {0.0, 0.0}, infinity});},
      "non-finite yaw was not rejected");
    require_throws<std::invalid_argument>(
      [&]() {generate_corridor_bruteforce(base, {nan, 0.0}, {1.0, 1.0}, 0.0);},
      "non-finite endpoint was not rejected");
    require_throws<std::invalid_argument>(
      [&]() {generate_corridor_bruteforce(base, {1.0, 1.0}, {2.0, 2.0}, -0.1);},
      "negative half-width was not rejected");
    require_throws<std::invalid_argument>(
      [&]() {generate_corridor_bruteforce(base, {1.0, 1.0}, {2.0, 2.0}, nan);},
      "NaN half-width was not rejected");
    require_throws<std::invalid_argument>(
      [&]() {generate_corridor_bruteforce(base, {1.0, 1.0}, {2.0, 2.0}, infinity);},
      "infinite half-width was not rejected");
    require_throws<std::out_of_range>(
      [&]() {cell_center_local(base, {10U, 0U});},
      "out-of-range column was not rejected");
    require_throws<std::out_of_range>(
      [&]() {cell_linear_index(base, {0U, 10U});},
      "out-of-range row was not rejected");
    require_throws<std::out_of_range>(
      [&]() {cell_from_linear_index(base, 100U);},
      "out-of-range linear index was not rejected");
    require_throws<std::overflow_error>(
      [&]() {
        validate_grid_geometry({
          std::numeric_limits<std::size_t>::max(), 2U, 1.0, {0.0, 0.0}, 0.0});
      },
      "width-height multiplication overflow was not rejected");
    require_throws<std::overflow_error>(
      [&]() {
        validate_grid_geometry({
          2U, 1U, std::numeric_limits<double>::max(), {0.0, 0.0}, 0.0});
      },
      "grid physical-extent overflow was not rejected");
    require_throws<std::overflow_error>(
      [&]() {
        map_local_to_world(
          {1U, 1U, 1.0, {std::numeric_limits<double>::max(), 0.0}, 0.0},
          {std::numeric_limits<double>::max(), 0.0});
      },
      "non-finite transform result was not rejected");
    require_throws<std::domain_error>(
      [&]() {
        generate_corridor_bruteforce(
          {9U, 9U, 1.0e-6, {1.0e12, 1.0e12}, 0.3},
          {1.0e12, 1.0e12}, {1.0e12, 1.0e12}, 0.0);
      },
      "unreliable coordinate-to-resolution scale was not rejected");
  } catch (const std::exception & error) {
    std::cerr << "test_tag_ch2_grid_geometry: " << error.what() << '\n';
    return 1;
  }

  std::cout << "horizontal_zero_indices=" << format_indices(horizontal_zero_indices) << '\n'
            << "horizontal_capsule_indices=" << format_indices(horizontal_capsule_indices) << '\n'
            << "point_disk_indices=" << format_indices(point_disk_indices) << '\n'
            << "test_tag_ch2_grid_geometry: PASS\n";
  return 0;
}
