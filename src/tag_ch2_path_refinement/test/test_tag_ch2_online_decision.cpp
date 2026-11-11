#include "tag_ch2_path_refinement/tag_ch2_online_decision.hpp"

#include <cassert>
#include <chrono>
#include <cmath>
#include <iostream>

using namespace tag_ch2;

namespace
{
CandidatePoolSnapshot make_pool(
  std::uint64_t snapshot_id = 21U, const std::string & session = "session",
  std::uint64_t batch_id = 1U, std::uint64_t parameter_version = 9U)
{
  CandidatePoolBuildRequest request;
  request.candidate_pool_snapshot_id = snapshot_id;
  request.map_geometry = {30U, 30U, 1.0, {0.0, 0.0}, 0.0};
  request.map_frame_id = "map";
  request.robot_pose = {{2.0, 2.0}, 0.0, "map", 10, "test", 1U};
  request.batch_metadata.source_kind = CandidateSourceKind::SYNTHETIC;
  request.batch_metadata.source_label = "synthetic-formal";
  request.batch_metadata.schema_version = 1U;
  request.batch_metadata.source_revision = "revision";
  request.batch_metadata.session_id = session;
  request.batch_metadata.batch_id = batch_id;
  request.batch_metadata.parameter_fingerprint = 7U;
  request.batch_metadata.processing_mode = CandidateProcessingMode::NORMAL;
  request.batch_metadata.suppression_status = SuppressionFilterStatus::CONFIRMED_FILTERED;
  request.max_candidates = 3U;
  request.parameter_version = parameter_version;
  request.unified_cost = {2.0, 0.0, 1.0, EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED,
    0.0, 0.0, 1.0e-9};
  request.map_association.status = SourceAssociationStatus::NOT_VERIFIED;
  request.robot_pose.timestamp_ns = 10;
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

FrozenSourceIdentity identity(
  std::uint64_t freeze_id, std::uint64_t pool_id = 21U,
  const std::string & session = "session", std::uint64_t batch_id = 1U,
  std::uint64_t parameter_version = 9U, std::uint64_t decision_id = 2U)
{
  FrozenSourceIdentity value;
  value.run_id = 1U; value.decision_id = decision_id; value.freeze_id = freeze_id;
  value.joint_snapshot_id = 3U; value.candidate_pool_snapshot_id = pool_id;
  value.map_snapshot_id = 4U; value.occupancy_content_version = 5U;
  value.cost_content_version = 6U; value.candidate_session_id = session;
  value.candidate_batch_id = batch_id; value.source_revision = "revision";
  value.explorer_parameter_fingerprint = 7U; value.local_parameter_version = parameter_version;
  value.planner = {"/compute_path_to_pose", "GridBased", true, "cfg", "test", 1U};
  return value;
}
}

int main()
{
  using Clock = std::chrono::steady_clock;
  const auto t0 = Clock::now();
  const auto pool = make_pool();
  auto context = make_decision_context(1U, 2U, 5U, 4U, 0.4, 2U, 1U,
    std::chrono::seconds(5), std::chrono::seconds(10), t0);
  assert(context.phase1_limit == 2U && context.submitted_q == 0U);

  auto first = freeze_decision(context, identity(10U), pool, 2U, t0 + std::chrono::seconds(1));
  assert(first.status == DecisionOperationStatus::ACCEPTED && first.frozen);
  auto frozen = std::move(*first.frozen);
  assert(frozen.C_lower(0U, 1U) == frozen.C_work(0U, 1U));
  assert(frozen.edge_states.count(Edge{0U, 1U}) == 1U);

  auto deadline_context = make_decision_context(1U, 3U, 5U, 5U, 0.4, 2U, 0U,
    std::chrono::seconds(5), std::chrono::seconds(2), t0);
  auto deadline_freeze = freeze_decision(
    deadline_context, identity(30U, 21U, "session", 1U, 9U, 3U), pool, 2U,
    t0 + std::chrono::seconds(1));
  assert(deadline_freeze.status == DecisionOperationStatus::ACCEPTED && deadline_freeze.frozen);
  DpBudgetExecutor deadline_executor(deadline_context);
  assert(deadline_executor.solve_first_target(
    *deadline_freeze.frozen, true, t0 + std::chrono::seconds(3)).status ==
    DpExecutionStatus::DEADLINE_EXPIRED);
  assert(deadline_context.dp_solver_count == 0U);

  const Edge edge{0U, 1U};
  assert(record_query_submitted(context, frozen, edge, true,
    t0 + std::chrono::seconds(2)) == DecisionOperationStatus::ACCEPTED);
  assert(frozen.edge_states.at(edge).attempted && context.submitted_q == 1U);
  const double admitted = frozen.C_lower(0U, 1U) + 1.0;
  assert(apply_admitted_cost(frozen, edge, AdmissionKind::ONLINE_ESTIMATE, admitted,
    t0 + std::chrono::seconds(2), t0 + std::chrono::seconds(2) + std::chrono::milliseconds(100),
    identity(10U), std::chrono::milliseconds(500)) == DecisionOperationStatus::ACCEPTED);
  assert(frozen.edge_states.at(edge).admitted && frozen.C_work(0U, 1U) == admitted);
  assert(revoke_admitted_cost(frozen, edge, "revoked",
    t0 + std::chrono::seconds(3)) == DecisionOperationStatus::ACCEPTED);
  assert(frozen.edge_states.at(edge).attempted && !frozen.edge_states.at(edge).admitted &&
    frozen.C_work(0U, 1U) == frozen.C_lower(0U, 1U));
  assert(apply_admitted_cost(frozen, edge, AdmissionKind::ONLINE_ESTIMATE,
    frozen.C_lower(0U, 1U), t0 + std::chrono::seconds(2),
    t0 + std::chrono::seconds(2) + std::chrono::milliseconds(100),
    identity(10U), std::chrono::milliseconds(500)) == DecisionOperationStatus::ACCEPTED);
  const auto revision_before_equal_revoke = frozen.matrix_revision;
  assert(revoke_admitted_cost(frozen, edge, "equal-lower-revoked",
    t0 + std::chrono::seconds(3)) == DecisionOperationStatus::ACCEPTED);
  assert(frozen.matrix_revision == revision_before_equal_revoke);

  DpBudgetExecutor executor(context);
  auto baseline = executor.solve_first_target(frozen, false);
  assert(baseline.status == DpExecutionStatus::COMPUTED && context.baseline_dp_count == 1U &&
    context.dp_solver_count == 0U);
  auto baseline_hit = executor.solve_first_target(frozen, false);
  assert(baseline_hit.status == DpExecutionStatus::CACHE_HIT && context.baseline_dp_count == 1U);
  auto solved = executor.solve_first_target(frozen, true);
  assert(solved.status == DpExecutionStatus::COMPUTED && context.dp_solver_count == 1U);
  assert(executor.solve_first_target(frozen, true).status == DpExecutionStatus::CACHE_HIT);
  assert(executor.evaluate_edge_sensitivity(frozen, Edge{1U, 2U}).status ==
    DpExecutionStatus::COMPUTED && context.dp_solver_count == 2U);
  assert(executor.evaluate_edge_sensitivity(frozen, Edge{1U, 2U}).status ==
    DpExecutionStatus::CACHE_HIT && context.dp_solver_count == 2U);
  assert(executor.evaluate_edge_sensitivity(frozen, Edge{2U, 3U}).status ==
    DpExecutionStatus::COMPUTED && context.dp_solver_count == 3U);
  const Edge refreshed_edge{1U, 2U};
  assert(record_query_submitted(context, frozen, refreshed_edge, false,
    t0 + std::chrono::seconds(3)) == DecisionOperationStatus::ACCEPTED);
  const auto revision_before_tiny_update = frozen.matrix_revision;
  const double tiny_cost = frozen.C_lower(1U, 2U) + 5.0e-10;
  assert(apply_admitted_cost(frozen, refreshed_edge, AdmissionKind::ONLINE_ESTIMATE,
    tiny_cost, t0 + std::chrono::seconds(2),
    t0 + std::chrono::seconds(2) + std::chrono::milliseconds(100),
    identity(10U), std::chrono::milliseconds(500)) == DecisionOperationStatus::ACCEPTED);
  assert(frozen.matrix_revision == revision_before_tiny_update + 1U &&
    frozen.C_work(1U, 2U) == tiny_cost &&
    frozen.edge_states.at(refreshed_edge).online_cost.value() == tiny_cost);
  assert(apply_admitted_cost(frozen, refreshed_edge, AdmissionKind::B3_CURRENT,
    tiny_cost, t0 + std::chrono::seconds(2),
    t0 + std::chrono::seconds(2) + std::chrono::milliseconds(100),
    identity(10U), std::chrono::milliseconds(500)) == DecisionOperationStatus::ACCEPTED);
  assert(frozen.matrix_revision == revision_before_tiny_update + 1U);
  assert(apply_admitted_cost(frozen, refreshed_edge, AdmissionKind::B3_CURRENT,
    frozen.C_lower(1U, 2U) + 0.5,
    t0 + std::chrono::seconds(2), t0 + std::chrono::seconds(2) + std::chrono::milliseconds(100),
    identity(10U), std::chrono::milliseconds(500)) == DecisionOperationStatus::ACCEPTED);
  assert(executor.evaluate_edge_sensitivity(frozen, Edge{1U, 2U}).status ==
    DpExecutionStatus::COMPUTED && context.dp_solver_count == 4U);
  assert(executor.evaluate_edge_sensitivity(frozen, Edge{2U, 3U}).status ==
    DpExecutionStatus::DP_BUDGET_EXHAUSTED);

  const auto before_rejected_refreeze = context;
  auto reused_pool_identity = identity(11U);
  auto rejected_reused_pool = refreeze_decision(
    context, reused_pool_identity, pool, 2U, t0 + std::chrono::seconds(4));
  assert(rejected_reused_pool.status == DecisionOperationStatus::REJECTED);
  assert(context.refreeze_count == before_rejected_refreeze.refreeze_count &&
    context.current_freeze_id == before_rejected_refreeze.current_freeze_id);

  const auto next_pool = make_pool(22U, "session", 2U, 9U);
  auto second_identity = identity(11U, 22U, "session", 2U, 9U);
  auto refrozen = refreeze_decision(context, second_identity, next_pool, 2U,
    t0 + std::chrono::seconds(4));
  assert(refrozen.status == DecisionOperationStatus::ACCEPTED && refrozen.frozen);
  assert(context.submitted_q == 2U && context.dp_solver_count == 4U &&
    context.baseline_dp_count == 1U && context.refreeze_count == 1U);
  assert(!refrozen.frozen->edge_states.at(edge).attempted &&
    !refrozen.frozen->edge_states.at(edge).admitted);
  const auto before_repeated_freeze = context;
  const auto third_pool = make_pool(23U, "session", 3U, 9U);
  auto repeated_freeze = refreeze_decision(
    context, identity(10U, 23U, "session", 3U, 9U), third_pool, 2U,
    t0 + std::chrono::seconds(5));
  assert(repeated_freeze.status == DecisionOperationStatus::REJECTED);
  assert(context.refreeze_count == before_repeated_freeze.refreeze_count &&
    context.current_freeze_id == before_repeated_freeze.current_freeze_id);
  DpBudgetExecutor second_executor(context);
  assert(second_executor.solve_first_target(*refrozen.frozen, false).status ==
    DpExecutionStatus::DP_BUDGET_EXHAUSTED);
  assert(context.baseline_dp_count == 1U && context.dp_solver_count == 4U);
  assert(mark_hard_invalid(*refrozen.frozen, "costmap changed") == DecisionOperationStatus::ACCEPTED);
  assert(record_query_submitted(context, *refrozen.frozen, Edge{1U, 2U}, false,
    t0 + std::chrono::seconds(5)) == DecisionOperationStatus::HARD_INVALID);
  assert(second_executor.solve_first_target(*refrozen.frozen, true).status ==
    DpExecutionStatus::HARD_INVALID);

  assert(can_submit_query(context, frozen, Edge{2U, 3U}, false,
    t0 + std::chrono::seconds(5)) == DecisionOperationStatus::REJECTED);
  assert(record_query_submitted(context, frozen, Edge{2U, 3U}, false,
    t0 + std::chrono::seconds(5)) == DecisionOperationStatus::REJECTED);
  assert(executor.solve_first_target(frozen, true, t0 + std::chrono::seconds(5)).status ==
    DpExecutionStatus::INVALID_ARGUMENT);
  assert(!executor.baseline_result(frozen));

  auto parameter_context = make_decision_context(1U, 4U, 1U, 1U, 0.0, 2U, 0U,
    std::chrono::seconds(5), std::chrono::seconds(10), t0);
  auto wrong_parameter = identity(40U, 21U, "session", 1U, 8U, 4U);
  auto rejected_parameter = freeze_decision(
    parameter_context, wrong_parameter, pool, 2U, t0 + std::chrono::seconds(1));
  assert(rejected_parameter.status == DecisionOperationStatus::INVALID_ARGUMENT);
  std::cout << "D-Fix-2.1 online decision tests passed\n";
}
