#include "tag_ch2_path_refinement/tag_ch2_risk_features.hpp"

#include <cmath>
#include <cstdint>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
using namespace tag_ch2;

void require(bool condition, const std::string & message)
{
  if (!condition) {throw std::runtime_error(message);}
}

void require_near(double actual, double expected, const std::string & message)
{
  require(std::isfinite(actual) && std::abs(actual - expected) <= 1.0e-12, message);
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

RiskFeatureResult evaluate(
  const ValidatedOccupancyGrid & occupancy, const ValidatedCostGrid & cost,
  FastCorridorWorkspace & workspace)
{
  const auto start = map_local_to_world(occupancy.geometry(), {1.5, 4.5});
  const auto end = map_local_to_world(occupancy.geometry(), {7.5, 4.5});
  return compute_corridor_risk(
    occupancy, cost, start, end, 0.0, 65, {0.4, 0.2, 0.4}, workspace);
}

void require_equivalent(const RiskFeatureResult & lhs, const RiskFeatureResult & rhs)
{
  require(lhs.status == rhs.status, "risk status changed");
  require(lhs.corridor.cell_indices == rhs.corridor.cell_indices, "sample set changed");
  require(lhs.valid_cost_sample_count == rhs.valid_cost_sample_count, "valid sample count changed");
  require(lhs.occupancy_features.occupied_cell_count == rhs.occupancy_features.occupied_cell_count,
    "occupied feature changed");
  require(lhs.occupancy_features.unknown_cell_count == rhs.occupancy_features.unknown_cell_count,
    "unknown feature changed");
  if (lhs.cost_exposure && rhs.cost_exposure) {
    require_near(*lhs.cost_exposure, *rhs.cost_exposure, "cost exposure differs");
  } else {
    require(!lhs.cost_exposure && !rhs.cost_exposure, "cost exposure availability differs");
  }
  if (lhs.risk_score && rhs.risk_score) {
    require_near(*lhs.risk_score, *rhs.risk_score, "risk score differs");
  } else {
    require(!lhs.risk_score && !rhs.risk_score, "risk score availability differs");
  }
}
}  // namespace

int main()
{
  try {
    const GridGeometry geometry{9U, 9U, 1.0, {0.0, 0.0}, 0.0};
    const ValidatedOccupancyGrid occupancy(geometry, std::vector<std::int8_t>(81U, 0));
    std::vector<std::uint8_t> base_costs(81U, 0U);
    FastCorridorWorkspace workspace;
    const auto base = evaluate(occupancy, ValidatedCostGrid(geometry, base_costs), workspace);
    require(base.status == RiskFeatureStatus::VALID && base.corridor.cell_indices.size() > 2U,
      "base risk fixture was not valid");
    const std::set<std::size_t> sampled(
      base.corridor.cell_indices.begin(), base.corridor.cell_indices.end());

    // T1: a real Raw-only change outside Q_ij leaves all risk features identical.
    auto outside_costs = base_costs;
    std::size_t outside_index = 0U;
    while (sampled.count(outside_index) != 0U) {++outside_index;}
    outside_costs[outside_index] = 254U;
    const auto outside = evaluate(occupancy, ValidatedCostGrid(geometry, outside_costs), workspace);
    require_equivalent(base, outside);
    std::cout << "PASS T1_RISK_FEATURE_INVARIANT_OUTSIDE_SAMPLE_SET\n";

    // T2: a change inside Q_ij is detected, and a full production recompute
    // is the reference for any future selective implementation.
    auto inside_costs = base_costs;
    inside_costs[*sampled.begin()] = 254U;
    const auto inside = evaluate(occupancy, ValidatedCostGrid(geometry, inside_costs), workspace);
    require(inside.cost_exposure && *inside.cost_exposure > 0.0 && inside.risk_score &&
      *inside.risk_score > *base.risk_score, "in-sample Raw change was not reflected in risk");
    const auto complete_reference = evaluate(
      occupancy, ValidatedCostGrid(geometry, inside_costs), workspace);
    require_equivalent(inside, complete_reference);
    std::cout << "PASS T2_RISK_RECOMPUTATION_MATCHES_COMPLETE_REFERENCE\n";

    // T3: unknown and high-cost values affect the actual sampled features;
    // all-unknown cost input is not silently treated as zero risk.
    auto unknown_costs = base_costs;
    unknown_costs[*sampled.begin()] = 255U;
    const auto unknown = evaluate(occupancy, ValidatedCostGrid(geometry, unknown_costs), workspace);
    require(unknown.cost_features.unknown_cost_sample_count == 1U &&
      unknown.valid_cost_sample_count + 1U == base.valid_cost_sample_count,
      "unknown Raw sample was not accounted for");
    std::vector<std::uint8_t> all_unknown(81U, 255U);
    const auto no_valid = evaluate(occupancy, ValidatedCostGrid(geometry, all_unknown), workspace);
    require(no_valid.status == RiskFeatureStatus::NO_VALID_COST && !no_valid.risk_score,
      "all-unknown Raw input was accepted as a valid risk score");
    std::cout << "PASS T3_UNKNOWN_AND_HIGH_COST_SEMANTICS\n";

    // T4: a corridor whose geometry no longer matches its occupancy source is
    // rejected.  Cost-map coordinate transforms themselves are supported by
    // the production sampler; Currency geometry identity remains a separate
    // online admission condition and is not relaxed by this test.
    auto mismatched_corridor = base.corridor;
    mismatched_corridor.geometry.origin.x += 0.25;
    require_throws<std::invalid_argument>([&]() {
      (void)compute_navigation_cost_exposure(
        occupancy.geometry(), mismatched_corridor,
        ValidatedCostGrid(geometry, std::vector<std::uint8_t>(81U, 0U)));
    }, "mismatched corridor geometry was accepted");
    std::cout << "PASS T4_GEOMETRY_MISMATCH_REJECTED\n";

    std::cout << "DECISION_RELEVANT_CURRENCY_RISK_TESTS_PASS\n";
    return 0;
  } catch (const std::exception & error) {
    std::cerr << "FAIL " << error.what() << '\n';
    return 1;
  }
}
