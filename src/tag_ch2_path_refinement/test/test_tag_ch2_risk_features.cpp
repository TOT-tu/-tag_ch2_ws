#include "tag_ch2_path_refinement/tag_ch2_risk_features.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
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

RiskFeatureResult compute_local(
  const ValidatedOccupancyGrid & occupancy,
  const ValidatedCostGrid & cost,
  const Point2d & local_start,
  const Point2d & local_end,
  double half_width,
  int threshold,
  const RiskWeights & weights,
  FastCorridorWorkspace & workspace)
{
  return compute_corridor_risk(
    occupancy, cost,
    map_local_to_world(occupancy.geometry(), local_start),
    map_local_to_world(occupancy.geometry(), local_end),
    half_width, threshold, weights, workspace);
}

void require_valid_score(
  const RiskFeatureResult & result, double occupied, double unknown,
  double cost, double score)
{
  require(result.status == RiskFeatureStatus::VALID, "risk result is not valid");
  require(result.occupied_ratio && result.unknown_ratio && result.cost_exposure &&
    result.risk_score && result.cost_sample_coverage,
    "valid risk result has a missing value");
  require_near(*result.occupied_ratio, occupied, "occupied ratio differs");
  require_near(*result.unknown_ratio, unknown, "unknown ratio differs");
  require_near(*result.cost_exposure, cost, "cost exposure differs");
  require_near(*result.risk_score, score, "risk score differs");
  require(*result.risk_score >= 0.0 && *result.risk_score <= 1.0,
    "valid risk score is outside [0, 1]");
}
}  // namespace

int main()
{
  using namespace tag_ch2;
  try {
    constexpr double kPi = 3.141592653589793238462643383279502884;
    const GridGeometry geometry{5U, 5U, 1.0, {0.0, 0.0}, 0.0};
    std::vector<std::int8_t> occupancy_values(25U, 0);
    occupancy_values[11] = 80;
    occupancy_values[12] = -1;
    occupancy_values[13] = 20;
    std::vector<std::uint8_t> cost_values(25U, 0U);
    cost_values[11] = 0U;
    cost_values[12] = 127U;
    cost_values[13] = 254U;
    const ValidatedOccupancyGrid occupancy(geometry, occupancy_values);
    const ValidatedCostGrid costs(geometry, cost_values);
    FastCorridorWorkspace workspace;

    const RiskWeights weights{0.4, 0.2, 0.4};
    RiskFeatureResult result = compute_local(
      occupancy, costs, {1.5, 2.5}, {3.5, 2.5}, 0.0, 65, weights, workspace);
    require(result.corridor.cell_indices == std::vector<std::size_t>({11U, 12U, 13U}),
      "base risk corridor indices differ");
    require_valid_score(result, 1.0 / 3.0, 1.0 / 3.0, 0.5, 0.4);
    require(result.corridor_cell_count == 3U && result.valid_cost_sample_count == 3U,
      "base risk sample counts differ");
    require_near(*result.cost_sample_coverage, 1.0, "base cost coverage differs");

    const ValidatedOccupancyGrid free_occupancy(geometry, std::vector<std::int8_t>(25U, 0));
    const ValidatedCostGrid zero_costs(geometry, std::vector<std::uint8_t>(25U, 0U));
    result = compute_local(
      free_occupancy, zero_costs, {1.5, 2.5}, {3.5, 2.5}, 0.0, 65,
      weights, workspace);
    require_valid_score(result, 0.0, 0.0, 0.0, 0.0);

    const ValidatedOccupancyGrid occupied_map(
      geometry, std::vector<std::int8_t>(25U, 100));
    const ValidatedCostGrid maximum_costs(
      geometry, std::vector<std::uint8_t>(25U, 254U));
    result = compute_local(
      occupied_map, maximum_costs, {1.5, 2.5}, {3.5, 2.5}, 0.0, 65,
      {0.5, 0.0, 0.5}, workspace);
    require_valid_score(result, 1.0, 0.0, 1.0, 1.0);

    for (const RiskWeights single : {
        RiskWeights{1.0, 0.0, 0.0}, RiskWeights{0.0, 1.0, 0.0},
        RiskWeights{0.0, 0.0, 1.0}})
    {
      result = compute_local(
        occupancy, costs, {1.5, 2.5}, {3.5, 2.5}, 0.0, 65, single, workspace);
      const double expected = single.occupied / 3.0 + single.unknown / 3.0 +
        single.navigation_cost * 0.5;
      require_near(*result.risk_score, expected, "single-feature weight failed");
    }

    require_throws<std::invalid_argument>([]() {
      validate_risk_weights({-0.1, 0.5, 0.6});
    }, "negative weight was accepted");
    require_throws<std::invalid_argument>([]() {
      validate_risk_weights({std::numeric_limits<double>::quiet_NaN(), 0.5, 0.5});
    }, "NaN weight was accepted");
    require_throws<std::invalid_argument>([]() {
      validate_risk_weights({std::numeric_limits<double>::infinity(), 0.0, 0.0});
    }, "infinite weight was accepted");
    require_throws<std::invalid_argument>([]() {
      validate_risk_weights({0.2, 0.2, 0.2});
    }, "small weight sum was accepted");
    require_throws<std::invalid_argument>([]() {
      validate_risk_weights({0.5, 0.5, 0.1});
    }, "large weight sum was accepted");
    validate_risk_weights({0.4, 0.2, 0.4000000000005});
    require_throws<std::invalid_argument>([&]() {
      (void)compute_local(
        occupancy, costs, {0.5, 2.5}, {3.5, 2.5}, 0.6, 101, weights, workspace);
    }, "invalid threshold was hidden by a truncated corridor");

    result = compute_local(
      occupancy, costs, {0.5, 2.5}, {3.5, 2.5}, 0.6, 65, weights, workspace);
    require(result.status == RiskFeatureStatus::TRUNCATED && !result.risk_score &&
      !result.occupied_ratio && !result.cost_exposure,
      "truncated corridor produced normal risk values");

    result = compute_local(
      occupancy, costs, {1.1, 1.1}, {1.1, 1.1}, 0.01, 65, weights, workspace);
    require(result.status == RiskFeatureStatus::EMPTY_CORRIDOR &&
      result.corridor.cell_indices.empty() && !result.risk_score,
      "empty corridor status failed");

    result = compute_local(
      occupancy, ValidatedCostGrid(geometry, std::vector<std::uint8_t>(25U, 255U)),
      {1.5, 2.5}, {3.5, 2.5}, 0.0, 65, {0.0, 0.0, 1.0}, workspace);
    require(result.status == RiskFeatureStatus::NO_VALID_COST &&
      result.occupied_ratio && result.unknown_ratio && !result.cost_exposure &&
      !result.risk_score && result.cost_sample_coverage &&
      *result.cost_sample_coverage == 0.0,
      "no-valid-cost state propagation failed");

    const GridGeometry partial_geometry{2U, 5U, 1.0, {1.0, 0.0}, 0.0};
    result = compute_local(
      occupancy, ValidatedCostGrid(partial_geometry, std::vector<std::uint8_t>(10U, 127U)),
      {1.5, 2.5}, {3.5, 2.5}, 0.0, 65, weights, workspace);
    require(result.status == RiskFeatureStatus::VALID &&
      result.valid_cost_sample_count == 2U && result.cost_features.out_of_bounds_sample_count == 1U,
      "partial cost coverage status or counts failed");
    require_near(*result.cost_exposure, 0.5, "partial cost exposure failed");
    require_near(*result.cost_sample_coverage, 2.0 / 3.0, "partial cost coverage failed");
    require_near(*result.risk_score, 0.4, "partial coverage changed risk formula");

    const RiskFeatureResult forward = compute_local(
      occupancy, costs, {1.5, 2.5}, {3.5, 2.5}, 0.0, 65, weights, workspace);
    const RiskFeatureResult reverse = compute_local(
      occupancy, costs, {3.5, 2.5}, {1.5, 2.5}, 0.0, 65, weights, workspace);
    require(forward.corridor.cell_indices == reverse.corridor.cell_indices,
      "endpoint swap changed the corridor");
    require_near(*forward.risk_score, *reverse.risk_score,
      "endpoint swap changed risk");

    for (const double yaw : {0.0, kPi / 4.0, kPi / 2.0}) {
      const GridGeometry rotated{5U, 5U, 1.0, {3.0, -7.0}, yaw};
      result = compute_local(
        ValidatedOccupancyGrid(rotated, occupancy_values),
        ValidatedCostGrid(rotated, cost_values),
        {1.5, 2.5}, {3.5, 2.5}, 0.0, 65, weights, workspace);
      require(result.corridor.cell_indices == std::vector<std::size_t>({11U, 12U, 13U}),
        "rotation changed risk corridor indices");
      require_valid_score(result, 1.0 / 3.0, 1.0 / 3.0, 0.5, 0.4);
    }

    const GridGeometry rotated_occupancy{5U, 5U, 1.0, {3.0, -7.0}, 0.3};
    const GridGeometry fine_cost{10U, 10U, 0.5, {3.0, -7.0}, 0.3};
    std::vector<std::uint8_t> fine_values(100U, 0U);
    fine_values[53] = 0U;
    fine_values[55] = 127U;
    fine_values[57] = 254U;
    result = compute_local(
      ValidatedOccupancyGrid(rotated_occupancy, occupancy_values),
      ValidatedCostGrid(fine_cost, fine_values),
      {1.5, 2.5}, {3.5, 2.5}, 0.0, 65, weights, workspace);
    require_valid_score(result, 1.0 / 3.0, 1.0 / 3.0, 0.5, 0.4);
    require(result.cost_features.mapped_cost_indices ==
      std::vector<std::optional<std::size_t>>({53U, 55U, 57U}),
      "different-resolution rotated cost mapping failed");

    FastCorridorResult mismatched = forward.corridor;
    mismatched.geometry.origin.x = 1.0;
    require_throws<std::invalid_argument>([&]() {
      (void)compute_occupancy_features(occupancy, mismatched, 65);
    }, "same-size geometry mismatch was accepted");

    std::mt19937_64 rng(0xA330C0DEULL);
    std::uniform_int_distribution<int> occupancy_distribution(-1, 100);
    std::uniform_int_distribution<int> cost_distribution(0, 255);
    std::uniform_int_distribution<int> cell_distribution(2, 9);
    std::uniform_int_distribution<int> threshold_distribution(0, 100);
    std::uniform_real_distribution<double> positive_distribution(0.001, 1.0);
    std::uniform_real_distribution<double> yaw_distribution(-kPi, kPi);
    std::uniform_real_distribution<double> origin_distribution(-20.0, 20.0);
    std::uniform_real_distribution<double> resolution_distribution(0.2, 1.5);
    std::uniform_real_distribution<double> width_factor_distribution(0.0, 0.45);
    constexpr std::size_t kRandomCases = 1000U;
    for (std::size_t iteration = 0U; iteration < kRandomCases; ++iteration) {
      const double resolution = resolution_distribution(rng);
      const GridGeometry random_geometry{
        12U, 12U, resolution,
        {origin_distribution(rng), origin_distribution(rng)}, yaw_distribution(rng)};
      std::vector<std::int8_t> random_occupancy(144U);
      std::vector<std::uint8_t> random_costs(144U);
      for (std::size_t index = 0U; index < 144U; ++index) {
        random_occupancy[index] = static_cast<std::int8_t>(occupancy_distribution(rng));
        random_costs[index] = static_cast<std::uint8_t>(cost_distribution(rng));
      }
      const int start_col = cell_distribution(rng);
      const int start_row = cell_distribution(rng);
      const int end_col = cell_distribution(rng);
      const int end_row = cell_distribution(rng);
      const Point2d local_start{
        (static_cast<double>(start_col) + 0.5) * resolution,
        (static_cast<double>(start_row) + 0.5) * resolution};
      const Point2d local_end{
        (static_cast<double>(end_col) + 0.5) * resolution,
        (static_cast<double>(end_row) + 0.5) * resolution};
      const double half_width = width_factor_distribution(rng) * resolution;
      const int threshold = threshold_distribution(rng);
      const double a = positive_distribution(rng);
      const double b = positive_distribution(rng);
      const double c = positive_distribution(rng);
      const double sum = a + b + c;
      const RiskWeights random_weights{a / sum, b / sum, c / sum};
      result = compute_local(
        ValidatedOccupancyGrid(random_geometry, random_occupancy),
        ValidatedCostGrid(random_geometry, random_costs),
        local_start, local_end, half_width, threshold, random_weights, workspace);

      require(result.status == RiskFeatureStatus::VALID,
        "valid random case did not produce valid risk");
      std::size_t occupied_count = 0U;
      std::size_t unknown_count = 0U;
      std::size_t valid_cost_count = 0U;
      std::uint64_t accumulated_cost = 0U;
      for (const std::size_t index : result.corridor.cell_indices) {
        const int occupancy_value = random_occupancy.at(index);
        if (occupancy_value == -1) {
          ++unknown_count;
        } else if (occupancy_value >= threshold) {
          ++occupied_count;
        }
        const std::uint8_t cost = random_costs.at(index);
        if (cost != 255U) {
          ++valid_cost_count;
          accumulated_cost += cost;
        }
      }
      const double count = static_cast<double>(result.corridor.cell_indices.size());
      const double reference_occupied = occupied_count / count;
      const double reference_unknown = unknown_count / count;
      const double reference_cost = static_cast<double>(accumulated_cost) /
        (254.0 * static_cast<double>(valid_cost_count));
      const double reference_risk = random_weights.occupied * reference_occupied +
        random_weights.unknown * reference_unknown +
        random_weights.navigation_cost * reference_cost;
      require_valid_score(
        result, reference_occupied, reference_unknown, reference_cost, reference_risk);
      require(result.valid_cost_sample_count == valid_cost_count,
        "random valid-cost count differs from independent reference");
    }

    for (std::size_t iteration = 0U; iteration < 50U; ++iteration) {
      const double yaw = yaw_distribution(rng);
      const GridGeometry random_geometry{8U, 8U, 1.0, {2.0, -3.0}, yaw};
      result = compute_local(
        ValidatedOccupancyGrid(random_geometry, std::vector<std::int8_t>(64U, 0)),
        ValidatedCostGrid(random_geometry, std::vector<std::uint8_t>(64U, 255U)),
        {0.2, 2.5}, {4.5, 2.5}, 0.3, 65, weights, workspace);
      require(result.status == RiskFeatureStatus::TRUNCATED && !result.risk_score,
        "random truncated case produced a score");
    }

    for (std::size_t iteration = 0U; iteration < 50U; ++iteration) {
      const GridGeometry random_geometry{
        8U, 8U, 1.0, {origin_distribution(rng), origin_distribution(rng)},
        yaw_distribution(rng)};
      result = compute_local(
        ValidatedOccupancyGrid(random_geometry, std::vector<std::int8_t>(64U, 0)),
        ValidatedCostGrid(random_geometry, std::vector<std::uint8_t>(64U, 255U)),
        {2.5, 2.5}, {5.5, 5.5}, 0.0, 65, weights, workspace);
      require(result.status == RiskFeatureStatus::NO_VALID_COST &&
        result.occupied_ratio && result.unknown_ratio && !result.cost_exposure &&
        !result.risk_score,
        "random no-valid-cost case produced a score or lost valid occupancy features");

      const double invalid_component = positive_distribution(rng);
      require_throws<std::invalid_argument>([&]() {
        (void)compute_local(
          ValidatedOccupancyGrid(random_geometry, std::vector<std::int8_t>(64U, 0)),
          ValidatedCostGrid(random_geometry, std::vector<std::uint8_t>(64U, 0U)),
          {2.5, 2.5}, {5.5, 5.5}, 0.0, 65,
          {invalid_component, invalid_component, invalid_component}, workspace);
      }, "random invalid weights were accepted");
    }

    std::cout << "A3.3 risk-feature tests passed; random independent cases: "
              << kRandomCases << "/" << kRandomCases << '\n';
    return 0;
  } catch (const std::exception & exception) {
    std::cerr << "test failure: " << exception.what() << '\n';
    return 1;
  }
}
