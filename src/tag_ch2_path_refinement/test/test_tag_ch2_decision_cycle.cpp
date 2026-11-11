#include "tag_ch2_path_refinement/tag_ch2_decision_cycle.hpp"

#include <cassert>
#include <chrono>
#include <iostream>

using namespace tag_ch2;

namespace
{
CandidatePoolSnapshot make_pool(std::uint64_t snapshot_id = 81U, std::uint64_t batch = 1U)
{
  CandidatePoolBuildRequest request;
  request.candidate_pool_snapshot_id = snapshot_id;
  request.map_geometry = {30U, 30U, 1.0, {0.0, 0.0}, 0.0};
  request.map_frame_id = "map";
  request.robot_pose = {{2.0, 2.0}, 0.0, "map", 10, "test", 1U};
  request.batch_metadata.source_kind = CandidateSourceKind::SYNTHETIC;
  request.batch_metadata.source_label = "synthetic";
  request.batch_metadata.schema_version = 1U;
  request.batch_metadata.source_revision = "rev";
  request.batch_metadata.session_id = "session";
  request.batch_metadata.batch_id = batch;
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

FrozenSourceIdentity identity(
  std::uint64_t pool_id = 81U, std::uint64_t batch = 1U,
  std::uint64_t decision_id = 1U, std::uint64_t freeze_id = 10U)
{
  FrozenSourceIdentity value;
  value.run_id = 1U; value.decision_id = decision_id; value.freeze_id = freeze_id;
  value.joint_snapshot_id = 2U; value.candidate_pool_snapshot_id = pool_id;
  value.map_snapshot_id = 3U; value.occupancy_content_version = 4U;
  value.cost_content_version = 5U; value.candidate_session_id = "session";
  value.candidate_batch_id = batch; value.source_revision = "rev";
  value.explorer_parameter_fingerprint = 7U; value.local_parameter_version = 9U;
  value.planner = {"/compute_path_to_pose", "GridBased", true, "cfg", "test", 1U};
  return value;
}

OracleQueryResponse completed_response(
  const FrozenSourceIdentity & source, SteadyTimePoint t, AdmissionKind admission,
  std::optional<double> cost = std::nullopt)
{
  OracleQueryResponse response;
  response.state = OracleQueryState::COMPLETED;
  response.query_submitted = true;
  response.query_finished = true;
  response.original_b3_status = admission == AdmissionKind::ONLINE_ESTIMATE ?
    OracleB3Status::STALE : OracleB3Status::SUCCESS;
  response.admission_kind = admission;
  response.admitted_cost = cost;
  response.source_identity = source;
  response.submitted_at = t;
  response.completed_at = t + std::chrono::milliseconds(10);
  return response;
}
}

int main()
{
  using Clock = std::chrono::steady_clock;
  const auto t0 = Clock::now();
  const auto pool = make_pool();
  const auto source = identity();

  SyntheticDecisionOracle normal(t0);
  normal.set_initial_freeze({source, pool});
  normal.enqueue_query(completed_response(source, t0 + std::chrono::seconds(1), AdmissionKind::NO_RESULT));
  normal.enqueue_query(completed_response(source, t0 + std::chrono::seconds(2), AdmissionKind::NO_RESULT));
  normal.advance(std::chrono::seconds(1));
  DecisionCycleConfig config;
  config.horizon = 2U; config.cycle_duration = std::chrono::seconds(20);
  const auto normal_result = run_decision_cycle(normal, config, 1U);
  assert(normal_result.selection_status == DecisionSelectionStatus::FALLBACK_SELECTED);
  assert(normal_result.submitted_q == 2U && normal_result.baseline_dp_count == 1U);
  assert(normal_result.query_trace.size() == 2U);
  assert(normal_result.query_trace.front().submitted);

  SyntheticDecisionOracle stale(t0);
  stale.set_initial_freeze({source, pool});
  stale.enqueue_query(completed_response(source, t0 + std::chrono::seconds(1),
    AdmissionKind::ONLINE_ESTIMATE, 100.0));
  stale.enqueue_query(completed_response(source, t0 + std::chrono::seconds(2), AdmissionKind::NO_RESULT));
  const auto stale_result = run_decision_cycle(stale, config, 1U);
  assert(!stale_result.query_trace.empty() &&
    stale_result.query_trace.front().original_b3_status == OracleB3Status::STALE &&
    stale_result.query_trace.front().admission_kind == AdmissionKind::ONLINE_ESTIMATE);
  assert(stale_result.selection_status == DecisionSelectionStatus::ONLINE_SELECTED ||
    stale_result.selection_status == DecisionSelectionStatus::FALLBACK_SELECTED);

  SyntheticDecisionOracle failed(t0);
  failed.set_initial_freeze({source, pool});
  OracleQueryResponse not_submitted;
  not_submitted.reason = "submission rejected";
  failed.enqueue_query(not_submitted);
  const auto failed_result = run_decision_cycle(failed, config, 1U);
  assert(failed_result.stop_reason == DecisionStopReason::ACTION_FAILURE &&
    failed_result.submitted_q == 0U && failed_result.query_trace.size() == 1U);

  SyntheticDecisionOracle cleanup(t0);
  cleanup.set_initial_freeze({source, pool});
  auto cleanup_response = completed_response(source, t0 + std::chrono::seconds(1), AdmissionKind::NO_RESULT);
  cleanup_response.cleanup = OracleCleanupStatus::UNCONFIRMED;
  cleanup.enqueue_query(cleanup_response);
  const auto cleanup_result = run_decision_cycle(cleanup, config, 1U);
  assert(cleanup_result.selection_status == DecisionSelectionStatus::QUERY_CLEANUP_UNCONFIRMED &&
    cleanup_result.submitted_q == 1U);

  SyntheticDecisionOracle invalid(t0);
  invalid.set_initial_freeze({source, pool});
  OracleQueryResponse invalid_response = completed_response(
    source, t0 + std::chrono::seconds(1), AdmissionKind::NO_RESULT);
  invalid_response.currency.raw_cost_changed = true;
  invalid.enqueue_query(invalid_response);
  const auto replacement_source = identity(82U, 2U, 1U, 11U);
  invalid.enqueue_refreeze({replacement_source, make_pool(82U, 2U)});
  const auto invalid_result = run_decision_cycle(invalid, config, 1U);
  assert(invalid_result.final_freeze_id == 11U && invalid_result.refreeze_count == 1U);

  const auto flip_source = identity(81U, 1U, 1U, 10U);
  auto flip_context = make_decision_context(1U, 1U, 2U, 10U, 0.0, 1U, 0U,
    std::chrono::seconds(5), std::chrono::seconds(20), t0);
  CostMatrix flip_matrix(2U);
  flip_matrix(0U, 1U) = 1.0;
  flip_matrix(0U, 2U) = 3.0;
  flip_matrix(1U, 2U) = 1.0;
  flip_matrix(2U, 1U) = 1.0;
  FrozenDecisionContext flip_frozen(flip_source, 1U, {1.0, 0.0, 1.0,
      EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED, 0.0, 0.0, 1.0e-9},
    flip_matrix);
  flip_context.current_freeze_id = 10U;
  flip_context.last_frozen_source_identity = flip_source;
  flip_context.used_freeze_ids.insert(10U);
  DpBudgetExecutor flip_executor(flip_context);
  const auto before_flip = flip_executor.solve_first_target(flip_frozen, false, t0);
  assert(before_flip.competition && before_flip.competition->selected_first == 1U);
  flip_frozen.edge_states.at(Edge{0U, 1U}).attempted = true;
  assert(apply_admitted_cost(flip_frozen, Edge{0U, 1U}, AdmissionKind::ONLINE_ESTIMATE, 5.0,
    t0, t0 + std::chrono::milliseconds(10), flip_source, std::chrono::seconds(1)) ==
    DecisionOperationStatus::ACCEPTED);
  const auto after_flip = flip_executor.solve_first_target(flip_frozen, true, t0);
  assert(after_flip.competition && after_flip.competition->selected_first == 2U &&
    after_flip.competition->selected_sequence.size() == 1U &&
    after_flip.competition->selected_sequence.front() == 2U &&
    flip_frozen.matrix_revision == 1U);

  std::cout << "D-Fix-2.3 decision cycle tests passed\n";
}
