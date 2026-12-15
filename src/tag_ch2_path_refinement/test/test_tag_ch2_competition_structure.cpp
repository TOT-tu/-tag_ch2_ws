#include "tag_ch2_path_refinement/tag_ch2_competition.hpp"

#include <cmath>
#include <iostream>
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

void require_sequence(
  const std::vector<std::size_t> & actual,
  const std::vector<std::size_t> & expected,
  const std::string & message)
{
  require(actual == expected, message);
}

void require_close(double actual, double expected, const std::string & message)
{
  require((std::isinf(actual) && std::isinf(expected)) || std::abs(actual - expected) < 1.0e-9,
    message);
}

CostMatrix make_two_target_matrix()
{
  CostMatrix costs(2U);
  costs(0U, 1U) = 1.0;
  costs(0U, 2U) = 3.0;
  costs(1U, 2U) = 2.0;
  costs(2U, 1U) = 4.0;
  return costs;
}
}  // namespace

int main()
{
  try {
    // M=1,K=1: the incumbent is finite and there is explicitly no competitor.
    CostMatrix one(1U);
    one(0U, 1U) = 4.0;
    const auto one_result = compute_first_target_competition(one, 1U);
    require(one_result.has_exact_k_sequence, "M=1 exact-K result missing");
    require(one_result.selected_first == 1U, "M=1 incumbent is incorrect");
    require(!one_result.competitor_first, "M=1 produced a competitor");
    require_sequence(one_result.selected_sequence, {1U}, "M=1 sequence is incorrect");
    require_close(one_result.incumbent_cost, 4.0, "M=1 incumbent cost is incorrect");
    require(std::isinf(one_result.competition_gap), "no-competitor gap is not infinite");

    // M=2,K=2: verify the strongest competitor and both recovered sequences.
    const auto two_result = compute_first_target_competition(make_two_target_matrix(), 2U);
    require(two_result.selected_first == 1U, "incumbent first target is incorrect");
    require(two_result.competitor_first && *two_result.competitor_first == 2U,
      "strongest competitor is incorrect");
    require_sequence(two_result.selected_sequence, {1U, 2U}, "incumbent sequence is incorrect");
    require_sequence(two_result.competitor_sequence, {2U, 1U}, "competitor sequence is incorrect");
    require_close(two_result.incumbent_cost, 3.0, "incumbent cost is incorrect");
    require_close(two_result.competitor_cost, 7.0, "competitor cost is incorrect");
    require_close(two_result.competition_gap, 4.0, "competition gap is incorrect");

    const auto two_relations = classify_competition_relations(two_result);
    require(two_relations.shared.empty(), "unexpected shared relation");
    require(two_relations.incumbent_only == std::vector<Edge>{{0U, 1U}, {1U, 2U}},
      "incumbent-only directed relations are incorrect");
    require(two_relations.competitor_only == std::vector<Edge>{{0U, 2U}, {2U, 1U}},
      "competitor-only directed relations are incorrect");

    // M>K and asymmetric directed costs: reverse direction is not merged.
    CostMatrix larger(4U);
    for (std::size_t source = 0U; source <= 4U; ++source) {
      for (std::size_t target = 1U; target <= 4U; ++target) {
        if (source != target) {
          larger(source, target) = 50.0 + static_cast<double>(source * 7U + target);
        }
      }
    }
    larger(0U, 3U) = 1.0;
    larger(3U, 1U) = 1.0;
    larger(0U, 1U) = 2.0;
    larger(1U, 3U) = 20.0;
    const auto larger_result = compute_first_target_competition(larger, 2U);
    require(larger_result.selected_first == 3U, "M>K incumbent is incorrect");
    require(larger_result.selected_sequence.size() == 2U, "M>K sequence length is incorrect");
    require(larger_result.competitor_first && *larger_result.competitor_first == 1U,
      "M>K competitor is incorrect");

    // Multiple tied first targets must not be presented as a strict advantage.
    CostMatrix tied(2U);
    tied(0U, 1U) = 1.0;
    tied(0U, 2U) = 1.0;
    const auto tied_result = compute_first_target_competition(tied, 1U);
    require(tied_result.tied_first_targets == std::vector<std::size_t>{1U, 2U},
      "tied first-target set is incorrect");
    require(tied_result.competitor_first && *tied_result.competitor_first == 2U,
      "tied competitor is not retained");
    require_close(tied_result.competition_gap, 0.0, "tied competition gap is incorrect");
    const auto tied_relations = classify_competition_relations(tied_result);
    require(tied_relations.incumbent_only == std::vector<Edge>{{0U, 1U}},
      "tied incumbent relation is incorrect");
    require(tied_relations.competitor_only == std::vector<Edge>{{0U, 2U}},
      "tied competitor relation is incorrect");

    // Only one finite first target and no exact-K route are distinct states.
    CostMatrix one_finite(3U);
    one_finite(0U, 1U) = 1.0;
    one_finite(1U, 2U) = 2.0;
    const auto one_finite_result = compute_first_target_competition(one_finite, 2U);
    require(one_finite_result.has_exact_k_sequence, "single feasible first target was rejected");
    require(one_finite_result.selected_first == 1U && !one_finite_result.competitor_first,
      "single feasible first target state is incorrect");
    CostMatrix no_route(2U);
    no_route(0U, 1U) = 1.0;
    const auto no_route_result = compute_first_target_competition(no_route, 2U);
    require(!no_route_result.has_exact_k_sequence, "no exact-K route was accepted");
    require(!no_route_result.competitor_first, "no-route result has a competitor");

    // Equivalent suffixes use deterministic next-node recovery.
    CostMatrix equivalent_suffix(3U);
    equivalent_suffix(0U, 1U) = 0.0;
    equivalent_suffix(0U, 2U) = 10.0;
    equivalent_suffix(0U, 3U) = 10.0;
    equivalent_suffix(1U, 2U) = 1.0;
    equivalent_suffix(1U, 3U) = 1.0;
    equivalent_suffix(2U, 1U) = 10.0;
    equivalent_suffix(2U, 3U) = 10.0;
    equivalent_suffix(3U, 1U) = 10.0;
    equivalent_suffix(3U, 2U) = 10.0;
    const auto equivalent_result = compute_first_target_competition(equivalent_suffix, 2U);
    require_sequence(equivalent_result.selected_sequence, {1U, 2U},
      "equivalent suffix tie-breaking is not deterministic");

    // M=12,K=8 exercises the production-sized candidate domain without a
    // separate permutation enumeration.
    CostMatrix production_sized(12U);
    for (std::size_t source = 0U; source <= 12U; ++source) {
      for (std::size_t target = 1U; target <= 12U; ++target) {
        if (source != target) {
          production_sized(source, target) =
            1.0 + static_cast<double>((source * 13U + target * 5U) % 29U);
        }
      }
    }
    const auto production_result = compute_first_target_competition(production_sized, 8U);
    require(production_result.has_exact_k_sequence, "M=12,K=8 result missing");
    require(production_result.selected_sequence.size() == 8U,
      "M=12,K=8 incumbent sequence length is incorrect");
    require(production_result.competitor_first.has_value(), "M=12,K=8 competitor missing");
    require(production_result.competitor_sequence.size() == 8U,
      "M=12,K=8 competitor sequence length is incorrect");

    // Provenance is explicit and a revision change cannot silently reuse the
    // old competition identity.
    auto revision_one = compute_first_target_competition(make_two_target_matrix(), 2U);
    attach_competition_provenance(revision_one, 7U, 11U, "candidate-map-A", 2U,
      "PAPER_ALIGNED_PROFILE");
    auto revision_two = revision_one;
    revision_two.provenance.matrix_revision = 12U;
    require(revision_one.provenance.attached && revision_two.provenance.attached,
      "competition provenance was not attached");
    require(revision_one.provenance.freeze_id == 7U &&
      revision_one.provenance.matrix_revision == 11U &&
      revision_one.provenance.candidate_mapping_identity == "candidate-map-A" &&
      revision_one.provenance.unified_cost_profile == "PAPER_ALIGNED_PROFILE",
      "competition provenance fields are incomplete");
    require(revision_one.provenance.matrix_revision != revision_two.provenance.matrix_revision,
      "matrix revision identity was not distinguishable");

    // Invalid duplicate/zero relations are rejected from the classification
    // output instead of being silently treated as valid directed edges.
    FirstTargetCompetition malformed;
    malformed.selected_sequence = {1U, 1U};
    malformed.competitor_sequence = {2U, 0U};
    const auto malformed_relations = classify_competition_relations(malformed);
    require(malformed_relations.incumbent_only.empty() &&
      malformed_relations.competitor_only.empty() && malformed_relations.shared.empty(),
      "malformed relation sequence entered the classification output");
  } catch (const std::exception & error) {
    std::cerr << "test_tag_ch2_competition_structure: " << error.what() << '\n';
    return 1;
  }
  std::cout << "test_tag_ch2_competition_structure: PASS\n";
  return 0;
}
