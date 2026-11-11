#include "tag_ch2_path_refinement/tag_ch2_query_selection.hpp"

#include <cassert>
#include <chrono>
#include <iostream>
#include <map>
#include <string>

using namespace tag_ch2;

namespace
{
CandidatePoolSnapshot make_pool()
{
  CandidatePoolBuildRequest request;
  request.candidate_pool_snapshot_id = 71U;
  request.map_geometry = {30U, 30U, 1.0, {0.0, 0.0}, 0.0};
  request.map_frame_id = "map";
  request.robot_pose = {{2.0, 2.0}, 0.0, "map", 10, "test", 1U};
  request.batch_metadata.source_kind = CandidateSourceKind::SYNTHETIC;
  request.batch_metadata.source_label = "synthetic";
  request.batch_metadata.schema_version = 1U;
  request.batch_metadata.source_revision = "rev";
  request.batch_metadata.session_id = "session";
  request.batch_metadata.batch_id = 1U;
  request.batch_metadata.parameter_fingerprint = 7U;
  request.batch_metadata.processing_mode = CandidateProcessingMode::NORMAL;
  request.batch_metadata.suppression_status = SuppressionFilterStatus::CONFIRMED_FILTERED;
  request.max_candidates = 3U;
  request.parameter_version = 9U;
  request.unified_cost = {2.0, 0.0, 1.0, EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED,
    0.0, 0.0, 1.0e-9};
  request.map_association.status = SourceAssociationStatus::NOT_VERIFIED;
  for (std::size_t index = 0U; index < 3U; ++index) {
    CandidateInput candidate;
    candidate.source_index = index;
    candidate.centroid = {5.0 + static_cast<double>(index) * 2.0, 5.0};
    candidate.center_point = candidate.centroid;
    candidate.goal_point = candidate.centroid;
    candidate.frontier_size = static_cast<std::int64_t>(4U + index);
    candidate.source_frame_id = "map";
    candidate.source_kind = CandidateSourceKind::SYNTHETIC;
    candidate.processing_mode = CandidateProcessingMode::NORMAL;
    candidate.suppression_status = SuppressionFilterStatus::CONFIRMED_FILTERED;
    request.candidates.push_back(candidate);
  }
  const auto result = build_candidate_pool_snapshot(request);
  assert(result.status == CandidatePoolBuildStatus::VALID && result.snapshot);
  return *result.snapshot;
}

FrozenSourceIdentity identity()
{
  FrozenSourceIdentity value;
  value.run_id = 7U; value.decision_id = 8U; value.freeze_id = 9U;
  value.joint_snapshot_id = 10U; value.candidate_pool_snapshot_id = 71U;
  value.map_snapshot_id = 11U; value.occupancy_content_version = 12U;
  value.cost_content_version = 13U; value.candidate_session_id = "session";
  value.candidate_batch_id = 1U; value.source_revision = "rev";
  value.explorer_parameter_fingerprint = 7U; value.local_parameter_version = 9U;
  value.planner = {"/compute_path_to_pose", "GridBased", true, "cfg", "test", 1U};
  return value;
}

std::map<Edge, RiskEligibility> risks_for(
  const std::vector<std::size_t> & sequence, const FrozenSourceIdentity & source,
  SteadyTimePoint now, bool omit_last = false, double score = 0.5)
{
  std::map<Edge, RiskEligibility> risks;
  std::size_t source_node = 0U;
  std::size_t index = 0U;
  for (const auto target : sequence) {
    if (!(omit_last && index + 1U == sequence.size())) {
      risks.emplace(Edge{source_node, target}, RiskEligibility{
        RiskEligibilityStatus::VALID, score, source, now, std::chrono::seconds(10)});
    }
    source_node = target;
    ++index;
  }
  return risks;
}

std::map<Edge, RiskEligibility> all_risks(
  const FrozenDecisionContext & frozen, const FrozenSourceIdentity & source,
  SteadyTimePoint now, double score)
{
  std::map<Edge, RiskEligibility> risks;
  for (const auto & item : frozen.edge_states) {
    risks.emplace(item.first, RiskEligibility{
      RiskEligibilityStatus::VALID, score, source, now, std::chrono::seconds(10)});
  }
  return risks;
}
}

int main()
{
  using Clock = std::chrono::steady_clock;
  const auto t0 = Clock::now();
  const auto pool = make_pool();
  const auto source = identity();
  auto context = make_decision_context(7U, 8U, 5U, 20U, 0.4, 2U, 0U,
    std::chrono::seconds(5), std::chrono::seconds(20), t0);
  auto frozen_result = freeze_decision(context, source, pool, 2U, t0 + std::chrono::seconds(1));
  assert(frozen_result.status == DecisionOperationStatus::ACCEPTED && frozen_result.frozen);
  auto frozen = std::move(*frozen_result.frozen);
  DpBudgetExecutor executor(context);
  QuerySelectionState state;
  std::map<Edge, RiskEligibility> no_risks;

  auto first = select_next_query(context, frozen, executor, state, no_risks,
    t0 + std::chrono::seconds(2));
  assert(first.status == QuerySelectionStatus::SELECTED &&
    first.phase == QuerySelectionPhase::PHASE1 &&
    first.basis == SelectionBasis::PHASE1_SEQUENCE_PREFIX && first.selected_edge);
  assert(context.submitted_q == 0U && context.phase1_used == 0U);
  const auto first_edge = *first.selected_edge;
  assert(record_query_submitted(context, frozen, first_edge, true,
    t0 + std::chrono::seconds(2)) == DecisionOperationStatus::ACCEPTED);

  auto second = select_next_query(context, frozen, executor, state, no_risks,
    t0 + std::chrono::seconds(3));
  assert(second.status == QuerySelectionStatus::SELECTED && second.phase == QuerySelectionPhase::PHASE1 &&
    second.selected_edge && !(*second.selected_edge == first_edge));
  assert(record_query_submitted(context, frozen, *second.selected_edge, true,
    t0 + std::chrono::seconds(3)) == DecisionOperationStatus::ACCEPTED);
  assert(context.phase1_used == context.phase1_limit && context.submitted_q == 2U);

  auto phase2 = select_next_query(context, frozen, executor, state, no_risks,
    t0 + std::chrono::seconds(4));
  assert(phase2.phase == QuerySelectionPhase::PHASE2 &&
    (phase2.mode == QuerySelectionMode::SENSITIVITY_ONLY ||
    phase2.mode == QuerySelectionMode::DETERMINISTIC_BUDGET_FALLBACK));
  assert(context.submitted_q == 2U && context.phase1_used == 2U);

  auto risk_context = make_decision_context(7U, 18U, 5U, 20U, 0.0, 2U, 0U,
    std::chrono::seconds(5), std::chrono::seconds(20), t0);
  auto risk_source = source; risk_source.decision_id = 18U;
  auto risk_freeze = freeze_decision(risk_context, risk_source, pool, 2U, t0 + std::chrono::seconds(1));
  assert(risk_freeze.status == DecisionOperationStatus::ACCEPTED && risk_freeze.frozen);
  auto risk_frozen = std::move(*risk_freeze.frozen);
  DpBudgetExecutor risk_executor(risk_context);
  QuerySelectionState risk_state;
  auto risk_first = select_next_query(risk_context, risk_frozen, risk_executor, risk_state,
    all_risks(risk_frozen, risk_source, t0 + std::chrono::seconds(2), 0.0),
    t0 + std::chrono::seconds(2));
  assert(risk_first.status == QuerySelectionStatus::SELECTED && risk_first.selected_edge);
  assert(record_query_submitted(risk_context, risk_frozen, *risk_first.selected_edge, false,
    t0 + std::chrono::seconds(2)) == DecisionOperationStatus::ACCEPTED);
  auto risk_second = select_next_query(risk_context, risk_frozen, risk_executor, risk_state,
    all_risks(risk_frozen, risk_source, t0 + std::chrono::seconds(3), 0.0),
    t0 + std::chrono::seconds(3));
  assert(risk_second.mode == QuerySelectionMode::RISK_SENSITIVITY ||
    risk_second.mode == QuerySelectionMode::DETERMINISTIC_BUDGET_FALLBACK);
  assert(risk_context.submitted_q == 1U);

  auto stale_risk = risks_for(risk_first.current_selected_sequence, risk_source,
    t0 + std::chrono::seconds(3), true);
  auto degraded = select_next_query(risk_context, risk_frozen, risk_executor, risk_state,
    stale_risk, t0 + std::chrono::seconds(4));
  assert(degraded.mode != QuerySelectionMode::RISK_SENSITIVITY);

  auto deadline_context = make_decision_context(7U, 28U, 2U, 20U, 0.0, 2U, 0U,
    std::chrono::seconds(5), std::chrono::seconds(2), t0);
  auto deadline_source = source; deadline_source.decision_id = 28U;
  auto deadline_freeze = freeze_decision(
    deadline_context, deadline_source, pool, 2U, t0 + std::chrono::seconds(1));
  assert(deadline_freeze.status == DecisionOperationStatus::ACCEPTED && deadline_freeze.frozen);
  DpBudgetExecutor deadline_executor(deadline_context);
  QuerySelectionState deadline_state;
  auto expired = select_next_query(deadline_context, *deadline_freeze.frozen,
    deadline_executor, deadline_state, {}, t0 + std::chrono::seconds(3));
  assert(expired.status == QuerySelectionStatus::DEADLINE_EXPIRED);
  assert(deadline_context.submitted_q == 0U && deadline_context.dp_solver_count == 0U);

  std::cout << "D-Fix-2.2 query selection tests passed\n";
}
