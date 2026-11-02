#include "tag_ch2_path_refinement/tag_ch2_cost_features.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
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

double reference_tolerance(const GridGeometry & occupancy, const GridGeometry & cost)
{
  const double ow = occupancy.width * occupancy.resolution;
  const double oh = occupancy.height * occupancy.resolution;
  const double cw = cost.width * cost.resolution;
  const double ch = cost.height * cost.resolution;
  double scale = 0.0;
  for (const double value : {
      occupancy.resolution, cost.resolution, std::abs(occupancy.origin.x),
      std::abs(occupancy.origin.y), std::abs(cost.origin.x), std::abs(cost.origin.y),
      ow, oh, cw, ch, std::abs(occupancy.origin.x) + ow,
      std::abs(occupancy.origin.y) + oh, std::abs(cost.origin.x) + cw,
      std::abs(cost.origin.y) + ch})
  {
    scale = std::max(scale, value);
  }
  return 64.0 * std::numeric_limits<double>::epsilon() * scale;
}

std::optional<std::size_t> reference_map_index(
  const GridGeometry & occupancy, std::size_t occupancy_index,
  const GridGeometry & cost, double tolerance)
{
  const std::size_t col = occupancy_index % occupancy.width;
  const std::size_t row = occupancy_index / occupancy.width;
  const long double lx = (static_cast<long double>(col) + 0.5L) * occupancy.resolution;
  const long double ly = (static_cast<long double>(row) + 0.5L) * occupancy.resolution;
  const long double occ_cos = std::cos(static_cast<long double>(occupancy.yaw));
  const long double occ_sin = std::sin(static_cast<long double>(occupancy.yaw));
  const long double wx = occupancy.origin.x + occ_cos * lx - occ_sin * ly;
  const long double wy = occupancy.origin.y + occ_sin * lx + occ_cos * ly;
  const long double dx = wx - cost.origin.x;
  const long double dy = wy - cost.origin.y;
  const long double cost_cos = std::cos(static_cast<long double>(cost.yaw));
  const long double cost_sin = std::sin(static_cast<long double>(cost.yaw));
  long double qx = (cost_cos * dx + cost_sin * dy) / cost.resolution;
  long double qy = (-cost_sin * dx + cost_cos * dy) / cost.resolution;
  const long double tolerance_cells = tolerance / cost.resolution;
  if (std::abs(qx - std::round(qx)) <= tolerance_cells) {
    qx = std::round(qx);
  }
  if (std::abs(qy - std::round(qy)) <= tolerance_cells) {
    qy = std::round(qy);
  }
  if (qx < 0.0L || qy < 0.0L || qx >= cost.width || qy >= cost.height) {
    return std::nullopt;
  }
  return static_cast<std::size_t>(std::floor(qy)) * cost.width +
         static_cast<std::size_t>(std::floor(qx));
}

CostFeatureResult reference_result(
  const GridGeometry & occupancy, const FastCorridorResult & corridor,
  const GridGeometry & cost, const std::vector<std::uint8_t> & values)
{
  CostFeatureResult result;
  if (corridor.status == CorridorStatus::TRUNCATED) {
    result.status = CostFeatureStatus::TRUNCATED;
    return result;
  }
  if (corridor.cell_indices.empty()) {
    result.status = CostFeatureStatus::EMPTY_CORRIDOR;
    return result;
  }
  result.corridor_cell_count = corridor.cell_indices.size();
  const double tolerance = reference_tolerance(occupancy, cost);
  for (const std::size_t index : corridor.cell_indices) {
    const auto mapped = reference_map_index(occupancy, index, cost, tolerance);
    result.mapped_cost_indices.push_back(mapped);
    if (!mapped) {
      ++result.out_of_bounds_sample_count;
      continue;
    }
    ++result.in_bounds_sample_count;
    const std::uint8_t value = values.at(*mapped);
    if (value == 255U) {
      ++result.unknown_cost_sample_count;
    } else {
      ++result.valid_cost_sample_count;
      result.accumulated_cost += value;
    }
  }
  if (result.valid_cost_sample_count == 0U) {
    result.status = CostFeatureStatus::NO_VALID_COST;
  } else {
    result.status = CostFeatureStatus::VALID;
    result.cost_exposure = static_cast<double>(result.accumulated_cost) /
      (254.0 * result.valid_cost_sample_count);
  }
  return result;
}

void require_equal(const CostFeatureResult & actual, const CostFeatureResult & expected)
{
  require(actual.status == expected.status &&
    actual.corridor_cell_count == expected.corridor_cell_count &&
    actual.in_bounds_sample_count == expected.in_bounds_sample_count &&
    actual.valid_cost_sample_count == expected.valid_cost_sample_count &&
    actual.unknown_cost_sample_count == expected.unknown_cost_sample_count &&
    actual.out_of_bounds_sample_count == expected.out_of_bounds_sample_count &&
    actual.accumulated_cost == expected.accumulated_cost &&
    actual.mapped_cost_indices == expected.mapped_cost_indices,
    "cost feature result differs from independent reference");
  require(actual.cost_exposure.has_value() == expected.cost_exposure.has_value(),
    "cost exposure presence differs");
  if (actual.cost_exposure) {
    require_near(*actual.cost_exposure, *expected.cost_exposure, "cost exposure differs");
  }
}

FastCorridorResult corridor_for(
  const GridGeometry & geometry, const Point2d & start, const Point2d & end,
  double width, FastCorridorWorkspace & workspace)
{
  return generate_corridor_fast(
    geometry, map_local_to_world(geometry, start), map_local_to_world(geometry, end),
    width, workspace);
}
}  // namespace

int main()
{
  using namespace tag_ch2;
  try {
    constexpr double kPi = 3.141592653589793238462643383279502884;
    FastCorridorWorkspace workspace;
    const GridGeometry occupancy_geometry{5U, 5U, 1.0, {0.0, 0.0}, 0.0};
    const FastCorridorResult corridor = corridor_for(
      occupancy_geometry, {1.5, 2.5}, {3.5, 2.5}, 0.0, workspace);
    require(corridor.cell_indices == std::vector<std::size_t>({11U, 12U, 13U}),
      "base corridor indices are wrong");

    std::vector<std::uint8_t> costs(25U, 0U);
    costs[11] = 0U; costs[12] = 127U; costs[13] = 254U;
    CostFeatureResult result = compute_navigation_cost_exposure(
      occupancy_geometry, corridor, ValidatedCostGrid(occupancy_geometry, costs));
    require(result.status == CostFeatureStatus::VALID &&
      result.valid_cost_sample_count == 3U && result.accumulated_cost == 381U,
      "same-grid counts failed");
    require_near(*result.cost_exposure, 0.5, "same-grid exposure failed");

    costs[11] = 40U; costs[12] = 255U; costs[13] = 200U;
    result = compute_navigation_cost_exposure(
      occupancy_geometry, corridor, ValidatedCostGrid(occupancy_geometry, costs));
    require(result.valid_cost_sample_count == 2U && result.unknown_cost_sample_count == 1U,
      "unknown exclusion counts failed");
    require_near(*result.cost_exposure, 240.0 / (2.0 * 254.0),
      "unknown exclusion exposure failed");

    costs.assign(25U, 255U);
    result = compute_navigation_cost_exposure(
      occupancy_geometry, corridor, ValidatedCostGrid(occupancy_geometry, costs));
    require(result.status == CostFeatureStatus::NO_VALID_COST && !result.cost_exposure,
      "all-unknown cost status failed");

    const GridGeometry fine_cost{10U, 10U, 0.5, {0.0, 0.0}, 0.0};
    std::vector<std::uint8_t> fine_values(100U, 0U);
    result = compute_navigation_cost_exposure(
      occupancy_geometry, corridor, ValidatedCostGrid(fine_cost, fine_values));
    require(result.mapped_cost_indices ==
      std::vector<std::optional<std::size_t>>({53U, 55U, 57U}),
      "different-resolution mapping failed");

    const GridGeometry shifted_cost{5U, 5U, 1.0, {1.0, 0.0}, 0.0};
    result = compute_navigation_cost_exposure(
      occupancy_geometry, corridor,
      ValidatedCostGrid(shifted_cost, std::vector<std::uint8_t>(25U, 0U)));
    require(result.mapped_cost_indices ==
      std::vector<std::optional<std::size_t>>({10U, 11U, 12U}),
      "shifted-origin mapping failed");

    const std::vector<std::pair<double, double>> rotations{
      {0.0, kPi / 4.0}, {kPi / 4.0, 0.0}, {0.3, -1.2}};
    for (const auto & angles : rotations) {
      const GridGeometry occ{8U, 8U, 1.0, {2.0, -3.0}, angles.first};
      const FastCorridorResult rotated_corridor = corridor_for(
        occ, {2.5, 4.5}, {5.5, 4.5}, 0.5, workspace);
      const GridGeometry cost{40U, 40U, 0.5, {-10.0, -15.0}, angles.second};
      std::vector<std::uint8_t> values(1600U);
      for (std::size_t index = 0U; index < values.size(); ++index) {
        values[index] = static_cast<std::uint8_t>(index % 255U);
      }
      const CostFeatureResult expected = reference_result(occ, rotated_corridor, cost, values);
      const CostFeatureResult actual = compute_navigation_cost_exposure(
        occ, rotated_corridor, ValidatedCostGrid(cost, values));
      require_equal(actual, expected);
    }

    const GridGeometry partial_cost{2U, 5U, 1.0, {1.0, 0.0}, 0.0};
    std::vector<std::uint8_t> partial_values(10U, 100U);
    result = compute_navigation_cost_exposure(
      occupancy_geometry, corridor, ValidatedCostGrid(partial_cost, partial_values));
    require(result.status == CostFeatureStatus::VALID &&
      result.in_bounds_sample_count == 2U && result.out_of_bounds_sample_count == 1U &&
      result.valid_cost_sample_count == 2U,
      "partial-coverage accounting failed");
    const GridGeometry no_overlap_cost{5U, 5U, 1.0, {100.0, 100.0}, 0.0};
    result = compute_navigation_cost_exposure(
      occupancy_geometry, corridor,
      ValidatedCostGrid(no_overlap_cost, std::vector<std::uint8_t>(25U, 0U)));
    require(result.status == CostFeatureStatus::NO_VALID_COST &&
      result.out_of_bounds_sample_count == 3U && !result.cost_exposure,
      "no-overlap cost coverage failed");

    const GridGeometry dense_occ{10U, 10U, 0.5, {0.0, 0.0}, 0.0};
    const FastCorridorResult dense_corridor = corridor_for(
      dense_occ, {1.25, 2.25}, {1.75, 2.25}, 0.0, workspace);
    const GridGeometry coarse_cost{5U, 5U, 1.0, {0.0, 0.0}, 0.0};
    result = compute_navigation_cost_exposure(
      dense_occ, dense_corridor,
      ValidatedCostGrid(coarse_cost, std::vector<std::uint8_t>(25U, 100U)));
    require(result.valid_cost_sample_count == dense_corridor.cell_indices.size() &&
      result.mapped_cost_indices.size() == 2U &&
      result.mapped_cost_indices[0] == result.mapped_cost_indices[1],
      "repeated cost-cell samples were deduplicated");

    const FastCorridorResult special_corridor = corridor_for(
      occupancy_geometry, {0.5, 2.5}, {4.5, 2.5}, 0.0, workspace);
    std::vector<std::uint8_t> special(25U, 0U);
    const std::uint8_t special_values[]{0U, 1U, 252U, 253U, 254U};
    for (std::size_t index = 0U; index < 5U; ++index) {
      special[10U + index] = special_values[index];
    }
    result = compute_navigation_cost_exposure(
      occupancy_geometry, special_corridor, ValidatedCostGrid(occupancy_geometry, special));
    require(result.valid_cost_sample_count == 5U && result.accumulated_cost == 760U,
      "special valid cost encodings failed");

    const FastCorridorResult truncated = corridor_for(
      occupancy_geometry, {0.5, 2.5}, {3.5, 2.5}, 1.0, workspace);
    result = compute_navigation_cost_exposure(
      occupancy_geometry, truncated,
      ValidatedCostGrid(occupancy_geometry, std::vector<std::uint8_t>(25U, 0U)));
    require(result.status == CostFeatureStatus::TRUNCATED && !result.cost_exposure,
      "truncated status failed");
    const GridGeometry empty_geometry{3U, 3U, 1.0, {0.0, 0.0}, 0.0};
    const FastCorridorResult empty_corridor = corridor_for(
      empty_geometry, {0.1, 0.1}, {0.1, 0.1}, 0.0, workspace);
    result = compute_navigation_cost_exposure(
      empty_geometry, empty_corridor,
      ValidatedCostGrid(empty_geometry, std::vector<std::uint8_t>(9U, 0U)));
    require(result.status == CostFeatureStatus::EMPTY_CORRIDOR,
      "empty corridor status failed");

    require_throws<std::invalid_argument>(
      [&]() {ValidatedCostGrid invalid({0U, 1U, 1.0, {}, 0.0}, {});},
      "zero-width cost grid was not rejected");
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const std::vector<GridGeometry> invalid_cost_geometries{
      {1U, 0U, 1.0, {0.0, 0.0}, 0.0},
      {1U, 1U, 0.0, {0.0, 0.0}, 0.0},
      {1U, 1U, -1.0, {0.0, 0.0}, 0.0},
      {1U, 1U, 1.0, {nan, 0.0}, 0.0},
      {1U, 1U, 1.0, {0.0, 0.0}, nan}};
    for (const GridGeometry & invalid_geometry : invalid_cost_geometries) {
      require_throws<std::invalid_argument>(
        [&]() {ValidatedCostGrid invalid(invalid_geometry, {0U});},
        "invalid cost geometry was not rejected");
    }
    require_throws<std::invalid_argument>(
      [&]() {ValidatedCostGrid invalid(occupancy_geometry, std::vector<std::uint8_t>(24U));},
      "wrong cost array length was not rejected");
    require_throws<std::domain_error>(
      [&]() {
        compute_navigation_cost_exposure(
          occupancy_geometry, corridor,
          ValidatedCostGrid(
            {5U, 5U, 1.0e-6, {1.0e12, 1.0e12}, 0.3},
            std::vector<std::uint8_t>(25U, 0U)));
      }, "unreliable mapping scale was not rejected");
    FastCorridorResult mismatched = corridor;
    mismatched.geometry.origin.x = 10.0;
    require_throws<std::invalid_argument>(
      [&]() {
        compute_navigation_cost_exposure(
          occupancy_geometry, mismatched,
          ValidatedCostGrid(occupancy_geometry, std::vector<std::uint8_t>(25U)));
      }, "corridor geometry mismatch was not rejected");
    FastCorridorResult invalid_indices = corridor;
    invalid_indices.cell_indices = {11U, 11U};
    require_throws<std::invalid_argument>(
      [&]() {
        compute_navigation_cost_exposure(
          occupancy_geometry, invalid_indices,
          ValidatedCostGrid(occupancy_geometry, std::vector<std::uint8_t>(25U)));
      }, "duplicate indices were not rejected");
    invalid_indices.cell_indices = {12U, 11U};
    require_throws<std::invalid_argument>(
      [&]() {
        compute_navigation_cost_exposure(
          occupancy_geometry, invalid_indices,
          ValidatedCostGrid(occupancy_geometry, std::vector<std::uint8_t>(25U)));
      }, "unsorted indices were not rejected");
    invalid_indices.cell_indices = {25U};
    require_throws<std::out_of_range>(
      [&]() {
        compute_navigation_cost_exposure(
          occupancy_geometry, invalid_indices,
          ValidatedCostGrid(occupancy_geometry, std::vector<std::uint8_t>(25U)));
      }, "out-of-range corridor index was not rejected");

    std::mt19937 generator(20261030U);
    std::uniform_real_distribution<double> angle(-1.5, 1.5);
    std::uniform_real_distribution<double> origin(-8.0, 8.0);
    std::uniform_real_distribution<double> coordinate(2.0, 10.0);
    std::uniform_int_distribution<int> cost_value(0, 255);
    const double resolutions[]{0.5, 1.0, 2.0};
    for (int trial = 0; trial < 1000; ++trial) {
      const GridGeometry occ{12U, 12U, 1.0, {origin(generator), origin(generator)}, angle(generator)};
      Point2d start{coordinate(generator), coordinate(generator)};
      Point2d end{coordinate(generator), coordinate(generator)};
      if (trial % 29 == 0) {
        end = start;
      }
      const double half_width = trial % 31 == 0 ? 0.0 : 0.5;
      const FastCorridorResult random_corridor = corridor_for(
        occ, start, end, half_width, workspace);
      const double resolution = resolutions[trial % 3];
      GridGeometry cost{20U, 20U, resolution,
        {origin(generator), origin(generator)}, angle(generator)};
      if (trial % 17 == 0) {
        cost.origin = {100.0, 100.0};
      }
      std::vector<std::uint8_t> values(grid_cell_count(cost));
      for (std::uint8_t & value : values) {
        value = static_cast<std::uint8_t>(cost_value(generator));
      }
      const CostFeatureResult expected = reference_result(occ, random_corridor, cost, values);
      const CostFeatureResult actual = compute_navigation_cost_exposure(
        occ, random_corridor, ValidatedCostGrid(cost, values));
      require_equal(actual, expected);
    }
  } catch (const std::exception & error) {
    std::cerr << "test_tag_ch2_cost_features: " << error.what() << '\n';
    return 1;
  }
  std::cout << "random_cost_reference_cases=1000\n"
            << "test_tag_ch2_cost_features: PASS\n";
  return 0;
}
