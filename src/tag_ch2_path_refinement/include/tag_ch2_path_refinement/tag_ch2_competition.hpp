#pragma once

#include "tag_ch2_path_refinement/tag_ch2_types.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <optional>
#include <vector>

namespace tag_ch2
{

struct CompetitionProvenance
{
  bool attached{};
  std::uint64_t freeze_id{};
  std::uint64_t matrix_revision{};
  std::string candidate_mapping_identity;
  std::size_t planning_horizon{};
  std::string unified_cost_profile;
};

struct FirstTargetCompetition
{
  std::vector<double> costs;
  std::size_t selected_first{0U};
  std::vector<std::size_t> tied_first_targets;
  std::vector<std::size_t> selected_sequence;
  std::optional<std::size_t> competitor_first;
  double incumbent_cost{kInfinity};
  double competitor_cost{kInfinity};
  double competition_gap{kInfinity};
  std::vector<std::size_t> competitor_sequence;
  bool has_exact_k_sequence{false};
  CompetitionProvenance provenance;
};

struct CompetitionRelationClassification
{
  std::vector<Edge> incumbent_only;
  std::vector<Edge> competitor_only;
  std::vector<Edge> shared;
};

struct EdgeCostEnvelope
{
  double avoiding_edge{kInfinity};
  double using_edge_at_zero{kInfinity};

  double value(double nonnegative_delta) const;
};

enum class SensitivityState
{
  STRICT_FLIP,
  TIED,
  TIE_ONLY,
  NO_COMPETITOR,
  NO_FINITE_CRITICAL
};

struct EdgeSensitivity
{
  Edge edge;
  SensitivityState state{SensitivityState::NO_FINITE_CRITICAL};
  std::size_t incumbent_first{0U};
  std::size_t competing_first{0U};
  double critical_delta{kInfinity};
  double score{0.0};
  std::vector<EdgeCostEnvelope> first_target_envelopes;
};

FirstTargetCompetition compute_first_target_competition(
  const CostMatrix & costs, std::size_t horizon, double epsilon = kDefaultEpsilon);

CompetitionRelationClassification classify_competition_relations(
  const FirstTargetCompetition & competition);

void attach_competition_provenance(
  FirstTargetCompetition & competition,
  std::uint64_t freeze_id,
  std::uint64_t matrix_revision,
  std::string candidate_mapping_identity,
  std::size_t planning_horizon,
  std::string unified_cost_profile);

double compute_fixed_first_cost_forward(
  const CostMatrix & costs, std::size_t horizon, std::size_t first_target);

std::vector<EdgeCostEnvelope> compute_edge_envelopes(
  const CostMatrix & costs, std::size_t horizon, const Edge & perturbed_edge);

EdgeSensitivity compute_edge_sensitivity(
  const CostMatrix & costs,
  std::size_t horizon,
  const Edge & perturbed_edge,
  double epsilon = kDefaultEpsilon);

FirstTargetCompetition evaluate_envelopes(
  const std::vector<EdgeCostEnvelope> & envelopes,
  double nonnegative_delta,
  double epsilon = kDefaultEpsilon);

const char * to_string(SensitivityState state);

}  // namespace tag_ch2
