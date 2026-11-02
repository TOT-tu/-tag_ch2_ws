#include "tag_ch2_path_refinement/tag_ch2_occupancy_features.hpp"

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <random>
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

void require_near(double actual, double expected, const std::string & message)
{
  if (!std::isfinite(actual) || std::abs(actual - expected) > 1.0e-12) {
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

struct ReferenceCounts
{
  std::size_t occupied{};
  std::size_t unknown{};
};

ReferenceCounts reference_counts(
  const std::vector<std::int8_t> & occupancy,
  const std::vector<std::size_t> & indices, int threshold)
{
  ReferenceCounts result;
  for (const std::size_t index : indices) {
    const std::int8_t value = occupancy.at(index);
    if (value == -1) {
      ++result.unknown;
    } else if (value >= threshold) {
      ++result.occupied;
    }
  }
  return result;
}

FastCorridorResult corridor_for_local_segment(
  const GridGeometry & geometry, const Point2d & start,
  const Point2d & end, double half_width, FastCorridorWorkspace & workspace)
{
  return generate_corridor_fast(
    geometry, map_local_to_world(geometry, start), map_local_to_world(geometry, end),
    half_width, workspace);
}
}  // namespace

int main()
{
  using namespace tag_ch2;
  long long performance_us = 0;
  std::size_t performance_cells = 0U;
  try {
    constexpr double kPi = 3.141592653589793238462643383279502884;
    const GridGeometry geometry{5U, 5U, 1.0, {0.0, 0.0}, 0.0};
    FastCorridorWorkspace workspace;
    const FastCorridorResult corridor = corridor_for_local_segment(
      geometry, {1.5, 2.5}, {3.5, 2.5}, 0.0, workspace);
    require(corridor.status == CorridorStatus::VALID &&
      corridor.cell_indices == std::vector<std::size_t>({11U, 12U, 13U}),
      "simple corridor indices are wrong");

    std::vector<std::int8_t> simple_data(25U, 0);
    simple_data[11] = 80;
    simple_data[12] = -1;
    simple_data[13] = 20;
    const ValidatedOccupancyGrid simple_grid(geometry, simple_data);
    const OccupancyFeatureResult simple = compute_occupancy_features(
      simple_grid, corridor, 65);
    require(simple.status == OccupancyFeatureStatus::VALID,
      "simple feature status is not VALID");
    require(simple.corridor_cell_count == 3U && simple.occupied_cell_count == 1U &&
      simple.unknown_cell_count == 1U, "simple feature counts are wrong");
    require(simple.occupied_ratio.has_value() && simple.unknown_ratio.has_value(),
      "valid ratios are missing");
    require_near(*simple.occupied_ratio, 1.0 / 3.0, "simple occupied ratio is wrong");
    require_near(*simple.unknown_ratio, 1.0 / 3.0, "simple unknown ratio is wrong");
    require(*simple.occupied_ratio >= 0.0 && *simple.occupied_ratio <= 1.0 &&
      *simple.unknown_ratio >= 0.0 && *simple.unknown_ratio <= 1.0,
      "valid ratios are outside [0, 1]");

    std::vector<std::int8_t> threshold_data(25U, 0);
    threshold_data[11] = 64;
    threshold_data[12] = 65;
    threshold_data[13] = 66;
    const OccupancyFeatureResult threshold = compute_occupancy_features(
      ValidatedOccupancyGrid(geometry, threshold_data), corridor, 65);
    require(threshold.occupied_cell_count == 2U && threshold.unknown_cell_count == 0U,
      "occupied threshold boundary failed");

    for (const std::int8_t fill : {std::int8_t{-1}, std::int8_t{0}, std::int8_t{100}}) {
      const OccupancyFeatureResult result = compute_occupancy_features(
        ValidatedOccupancyGrid(geometry, std::vector<std::int8_t>(25U, fill)), corridor, 65);
      const double expected_occupied = fill == 100 ? 1.0 : 0.0;
      const double expected_unknown = fill == -1 ? 1.0 : 0.0;
      require_near(*result.occupied_ratio, expected_occupied, "uniform occupied ratio failed");
      require_near(*result.unknown_ratio, expected_unknown, "uniform unknown ratio failed");
    }

    const FastCorridorResult truncated_corridor = corridor_for_local_segment(
      geometry, {0.5, 2.5}, {3.5, 2.5}, 1.0, workspace);
    require(truncated_corridor.status == CorridorStatus::TRUNCATED,
      "test corridor was not truncated");
    const OccupancyFeatureResult truncated = compute_occupancy_features(
      simple_grid, truncated_corridor, 65);
    require(truncated.status == OccupancyFeatureStatus::TRUNCATED &&
      !truncated.occupied_ratio.has_value() && !truncated.unknown_ratio.has_value(),
      "truncated feature result exposed ratios");

    const GridGeometry empty_geometry{3U, 3U, 1.0, {0.0, 0.0}, 0.0};
    const FastCorridorResult empty_corridor = corridor_for_local_segment(
      empty_geometry, {0.1, 0.1}, {0.1, 0.1}, 0.0, workspace);
    const OccupancyFeatureResult empty = compute_occupancy_features(
      ValidatedOccupancyGrid(empty_geometry, std::vector<std::int8_t>(9U, 0)),
      empty_corridor, 65);
    require(empty.status == OccupancyFeatureStatus::EMPTY_CORRIDOR &&
      empty.corridor_cell_count == 0U && !empty.occupied_ratio.has_value() &&
      !empty.unknown_ratio.has_value(), "empty corridor state failed");

    const std::vector<double> angles{0.0, kPi / 4.0, kPi / 2.0};
    OccupancyFeatureResult rotation_baseline;
    std::vector<std::size_t> rotation_indices;
    for (std::size_t angle_index = 0U; angle_index < angles.size(); ++angle_index) {
      const GridGeometry rotated{5U, 5U, 1.0, {10.0, -20.0}, angles[angle_index]};
      const FastCorridorResult rotated_corridor = corridor_for_local_segment(
        rotated, {1.5, 2.5}, {3.5, 2.5}, 0.0, workspace);
      const OccupancyFeatureResult rotated_result = compute_occupancy_features(
        ValidatedOccupancyGrid(rotated, simple_data), rotated_corridor, 65);
      if (angle_index == 0U) {
        rotation_baseline = rotated_result;
        rotation_indices = rotated_corridor.cell_indices;
      } else {
        require(rotated_corridor.cell_indices == rotation_indices,
          "rotation changed corridor indices");
        require(rotated_result.occupied_cell_count == rotation_baseline.occupied_cell_count &&
          rotated_result.unknown_cell_count == rotation_baseline.unknown_cell_count,
          "rotation changed feature counts");
        require_near(*rotated_result.occupied_ratio, *rotation_baseline.occupied_ratio,
          "rotation changed occupied ratio");
        require_near(*rotated_result.unknown_ratio, *rotation_baseline.unknown_ratio,
          "rotation changed unknown ratio");
      }
    }

    const FastCorridorResult reverse_corridor = corridor_for_local_segment(
      geometry, {3.5, 2.5}, {1.5, 2.5}, 0.0, workspace);
    const OccupancyFeatureResult reverse = compute_occupancy_features(
      simple_grid, reverse_corridor, 65);
    require(reverse_corridor.cell_indices == corridor.cell_indices &&
      reverse.occupied_cell_count == simple.occupied_cell_count &&
      reverse.unknown_cell_count == simple.unknown_cell_count &&
      reverse.occupied_ratio == simple.occupied_ratio &&
      reverse.unknown_ratio == simple.unknown_ratio,
      "endpoint swap changed occupancy features");

    require_throws<std::invalid_argument>(
      [&]() {ValidatedOccupancyGrid invalid(geometry, std::vector<std::int8_t>(24U, 0));},
      "short occupancy array was not rejected");
    require_throws<std::invalid_argument>(
      [&]() {ValidatedOccupancyGrid invalid(geometry, std::vector<std::int8_t>(26U, 0));},
      "long occupancy array was not rejected");
    require_throws<std::invalid_argument>(
      [&]() {compute_occupancy_features(simple_grid, corridor, -1);},
      "negative threshold was not rejected");
    require_throws<std::invalid_argument>(
      [&]() {compute_occupancy_features(simple_grid, corridor, 101);},
      "threshold above 100 was not rejected");
    for (const std::int8_t illegal : {std::int8_t{-2}, std::int8_t{101}}) {
      require_throws<std::invalid_argument>(
        [&]() {
          std::vector<std::int8_t> data(25U, 0);
          data[7] = illegal;
          ValidatedOccupancyGrid invalid(geometry, std::move(data));
        }, "illegal occupancy encoding was not rejected");
    }
    FastCorridorResult out_of_range = corridor;
    out_of_range.cell_indices = {11U, 12U, 25U};
    require_throws<std::out_of_range>(
      [&]() {compute_occupancy_features(simple_grid, out_of_range, 65);},
      "out-of-range corridor index was not rejected");
    FastCorridorResult duplicate = corridor;
    duplicate.cell_indices = {11U, 12U, 12U, 13U};
    require_throws<std::invalid_argument>(
      [&]() {compute_occupancy_features(simple_grid, duplicate, 65);},
      "duplicate corridor index was not rejected");
    FastCorridorResult unsorted = corridor;
    unsorted.cell_indices = {12U, 11U, 13U};
    require_throws<std::invalid_argument>(
      [&]() {compute_occupancy_features(simple_grid, unsorted, 65);},
      "unsorted corridor indices were not rejected");
    FastCorridorResult wrong_grid = corridor;
    wrong_grid.grid_cell_count = 24U;
    require_throws<std::invalid_argument>(
      [&]() {compute_occupancy_features(simple_grid, wrong_grid, 65);},
      "corridor/grid size mismatch was not rejected");
    const std::vector<GridGeometry> mismatched_geometries{
      {1U, 25U, 1.0, {0.0, 0.0}, 0.0},
      {5U, 5U, 1.0, {10.0, 0.0}, 0.0},
      {5U, 5U, 0.5, {0.0, 0.0}, 0.0},
      {5U, 5U, 1.0, {0.0, 0.0}, 0.3}};
    for (const GridGeometry & mismatch : mismatched_geometries) {
      require_throws<std::invalid_argument>(
        [&]() {
          compute_occupancy_features(
            ValidatedOccupancyGrid(
              mismatch, std::vector<std::int8_t>(grid_cell_count(mismatch), 0)),
            corridor, 65);
        }, "full geometry mismatch was not rejected");
    }

    std::mt19937 generator(20261030U);
    std::uniform_int_distribution<int> state_distribution(-1, 100);
    std::uniform_int_distribution<int> threshold_distribution(0, 100);
    std::uniform_real_distribution<double> coordinate(2.0, 10.0);
    const GridGeometry random_geometry{12U, 12U, 1.0, {7.0, -9.0}, 0.3};
    for (int trial = 0; trial < 1000; ++trial) {
      std::vector<std::int8_t> data(144U);
      for (std::int8_t & value : data) {
        value = static_cast<std::int8_t>(state_distribution(generator));
      }
      const int threshold_value = threshold_distribution(generator);
      Point2d start{coordinate(generator), coordinate(generator)};
      Point2d end{coordinate(generator), coordinate(generator)};
      double half_width = 0.75;
      if (trial % 31 == 0) {
        end = start;
      }
      if (trial % 37 == 0) {
        half_width = 0.0;
      }
      const FastCorridorResult random_corridor = corridor_for_local_segment(
        random_geometry, start, end, half_width, workspace);
      require(random_corridor.status == CorridorStatus::VALID,
        "random corridor unexpectedly truncated");
      const ReferenceCounts expected = reference_counts(
        data, random_corridor.cell_indices, threshold_value);
      const OccupancyFeatureResult actual = compute_occupancy_features(
        ValidatedOccupancyGrid(random_geometry, data), random_corridor, threshold_value);
      if (random_corridor.cell_indices.empty()) {
        require(actual.status == OccupancyFeatureStatus::EMPTY_CORRIDOR,
          "random empty status mismatch");
      } else {
        require(actual.status == OccupancyFeatureStatus::VALID &&
          actual.occupied_cell_count == expected.occupied &&
          actual.unknown_cell_count == expected.unknown,
          "random reference counts mismatch");
        const double count = static_cast<double>(random_corridor.cell_indices.size());
        require_near(*actual.occupied_ratio, static_cast<double>(expected.occupied) / count,
          "random occupied ratio mismatch");
        require_near(*actual.unknown_ratio, static_cast<double>(expected.unknown) / count,
          "random unknown ratio mismatch");
      }
    }

    const GridGeometry large_geometry{1000U, 1000U, 1.0, {0.0, 0.0}, 0.0};
    const FastCorridorResult large_corridor = corridor_for_local_segment(
      large_geometry, {10.5, 500.5}, {989.5, 500.5}, 3.0, workspace);
    const ValidatedOccupancyGrid large_grid(
      large_geometry, std::vector<std::int8_t>(1000000U, 0));
    volatile std::size_t count_sink = 0U;
    const auto begin = std::chrono::steady_clock::now();
    for (int iteration = 0; iteration < 1000; ++iteration) {
      const OccupancyFeatureResult result = compute_occupancy_features(
        large_grid, large_corridor, 65);
      count_sink += result.corridor_cell_count;
    }
    const auto end = std::chrono::steady_clock::now();
    require(count_sink > 0U, "performance result was optimized away");
    performance_cells = large_corridor.cell_indices.size();
    performance_us = std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
  } catch (const std::exception & error) {
    std::cerr << "test_tag_ch2_occupancy_features: " << error.what() << '\n';
    return 1;
  }

  std::cout << "random_reference_cases=1000\n"
            << "performance iterations=1000 corridor_cells=" << performance_cells
            << " total_us=" << performance_us << '\n'
            << "test_tag_ch2_occupancy_features: PASS\n";
  return 0;
}
