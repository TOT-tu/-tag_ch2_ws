#include "tag_ch2_path_refinement/tag_ch2_decision_cycle.hpp"

#include <cassert>
#include <chrono>
#include <iostream>
#include <string>

using namespace tag_ch2;

namespace
{
CandidatePoolSnapshot pool()
{
  CandidatePoolBuildRequest request;
  request.candidate_pool_snapshot_id = 71U;
  request.map_geometry = {30U, 30U, 1.0, {0.0, 0.0}, 0.0};
  request.map_frame_id = "map";
  request.robot_pose = {{2.0, 2.0}, 0.0, "map", 10, "test", 1U};
  request.batch_metadata.source_kind = CandidateSourceKind::SYNTHETIC;
  request.batch_metadata.source_label = "controlled-lightweight-test";
  request.batch_metadata.schema_version = 1U;
  request.batch_metadata.source_revision = "rev";
  request.batch_metadata.session_id = "controlled";
  request.batch_metadata.batch_id = 1U;
  request.batch_metadata.parameter_fingerprint = 7U;
  request.batch_metadata.processing_mode = CandidateProcessingMode::NORMAL;
  request.batch_metadata.suppression_status = SuppressionFilterStatus::CONFIRMED_FILTERED;
  request.max_candidates = 2U;
  request.parameter_version = 9U;
  request.unified_cost = {2.0, 0.0, 1.0, EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED,
    0.0, 0.0, 1.0e-9};
  request.map_association.status = SourceAssociationStatus::NOT_VERIFIED;
  for (std::size_t index = 0U; index < 2U; ++index) {
    CandidateInput candidate;
    candidate.source_index = index;
    candidate.source_id = "candidate" + std::to_string(index);
    candidate.centroid = {5.0 + static_cast<double>(index) * 2.0, 5.0};
    candidate.center_point = candidate.centroid;
    candidate.goal_point = candidate.centroid;
    candidate.frontier_size = 4;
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

FrozenSourceIdentity source()
{
  FrozenSourceIdentity value;
  value.run_id = 1U; value.decision_id = 1U; value.freeze_id = 1U;
  value.joint_snapshot_id = 2U; value.candidate_pool_snapshot_id = 71U;
  value.map_snapshot_id = 3U; value.occupancy_content_version = 4U;
  value.cost_content_version = 5U; value.candidate_session_id = "controlled";
  value.candidate_batch_id = 1U; value.source_revision = "rev";
  value.explorer_parameter_fingerprint = 7U; value.local_parameter_version = 9U;
  value.planner = {"/compute_path_to_pose", "GridBased", true, "cfg", "test", 1U};
  return value;
}

OracleQueryResponse response(
  const FrozenSourceIdentity & identity, SteadyTimePoint t, bool raw_changed,
  bool cleanup_confirmed = true)
{
  OracleQueryResponse value;
  value.state = OracleQueryState::COMPLETED;
  value.query_submitted = true; value.query_finished = true;
  value.original_b3_status = OracleB3Status::STALE;
  value.admission_kind = AdmissionKind::ONLINE_ESTIMATE;
  value.admitted_cost = 1.0;
  value.source_identity = identity;
  value.submitted_at = t; value.completed_at = t + std::chrono::milliseconds(10);
  value.cleanup = cleanup_confirmed ? OracleCleanupStatus::CONFIRMED : OracleCleanupStatus::UNCONFIRMED;
  value.currency.raw_cost_changed = raw_changed;
  return value;
}

DecisionResult run_case(bool lightweight)
{
  const auto t0 = std::chrono::steady_clock::now();
  const auto identity_value = source();
  SyntheticDecisionOracle oracle(t0);
  oracle.set_initial_freeze({identity_value, pool()});
  // The same planner response and budget are used in both cases.  The
  // lightweight branch is a test-only strategy input; it does not alter the
  // production Currency predicate or online path.
  oracle.enqueue_query(response(identity_value, t0 + std::chrono::milliseconds(10), !lightweight));
  DecisionCycleConfig config;
  config.query_budget = 1U; config.dp_budget = 32U; config.phase1_alpha = 1.0;
  config.horizon = 1U; config.max_refreezes = 0U;
  config.cycle_duration = std::chrono::seconds(2); config.cost_max_age = std::chrono::seconds(1);
  return run_decision_cycle(oracle, config, 1U);
}
}  // namespace

int main()
{
  const auto strict = run_case(false);
  const auto lightweight = run_case(true);

  auto wrong_candidate_identity = source();
  ++wrong_candidate_identity.candidate_batch_id;
  assert(!same_frozen_source_identity(source(), wrong_candidate_identity));

  // T5/T7: source identity and final matrix provenance remain explicit; a
  // stale Raw result cannot be converted into a CURRENT decision.
  assert(strict.selected_first == std::nullopt);
  assert(strict.selection_status == DecisionSelectionStatus::NO_VALID_DECISION);
  assert(lightweight.selected_first.has_value());
  assert(lightweight.selection_status == DecisionSelectionStatus::ONLINE_SELECTED);
  assert(lightweight.final_adopted_dp_matrix_kind == "WORKING");
  assert(lightweight.final_adopted_dp_source == "FINAL_DP_RESULT");
  assert(lightweight.final_adopted_dp_matrix_revision &&
    *lightweight.final_adopted_dp_matrix_revision == 1U);

  std::cout << "STRICT decision_output_available=false decision_quality_verified=false\n";
  std::cout << "LIGHTWEIGHT decision_output_available=true decision_quality_verified=false\n";
  std::cout << "NO_RAW_GATE decision_quality_verified=false REFERENCE_NOT_AVAILABLE\n";
  std::cout << "PASS T5_IDENTITY_AND_T7_MATRIX_PROVENANCE\n";
  std::cout << "PASS CONTROLLED_OUTPUT_RATE_CONTRAST_WITHOUT_PRODUCTION_CHANGE\n";
  return 0;
}
