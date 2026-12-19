#include <nlohmann/json.hpp>
#include "tag_ch2_ros_adapter/tag_ch2_online_admission.hpp"

#include <algorithm>
#include <cmath>
#include <cassert>
#include <chrono>
#include <iostream>

using namespace tag_ch2::ros_adapter;
using namespace tag_ch2;

namespace
{
using Message = frontier_exploration_ros2::msg::TagCh2FrontierBatch;
constexpr std::int64_t kSecond = 1000000000LL;
constexpr char kRevision[] = "43c2d60b926190d615670d38f7d765124f42b037";

nav_msgs::msg::OccupancyGrid occupancy(std::int8_t changed = 0)
{
  nav_msgs::msg::OccupancyGrid value;
  value.header.frame_id = "map"; value.header.stamp.sec = 10;
  value.info.width = 30; value.info.height = 30; value.info.resolution = 1.0;
  value.info.origin.orientation.w = 1.0; value.data.assign(900U, 0);
  value.data[0] = changed;
  return value;
}

nav2_msgs::msg::Costmap cost(std::uint8_t changed = 0)
{
  nav2_msgs::msg::Costmap value;
  value.header.frame_id = "map"; value.header.stamp.sec = 10;
  value.metadata.size_x = 30; value.metadata.size_y = 30; value.metadata.resolution = 1.0;
  value.metadata.origin.orientation.w = 1.0; value.data.assign(900U, 0);
  value.data[0] = changed;
  return value;
}

Message batch(std::uint64_t id, bool fallback = false)
{
  Message value;
  value.header.frame_id = "map"; value.header.stamp.sec = 10;
  value.schema_version = 2U; value.source_revision = kRevision;
  value.source_kind = "MAIN_FRONTIER_EXPLORER_POST_SUPPRESSION";
  value.session_id = "online-admission-session"; value.batch_id = id;
  value.event_type = Message::EVENT_NORMAL_SELECTION;
  value.outcome = Message::OUTCOME_CANDIDATES_AVAILABLE;
  value.suppression_filter_executed = true; value.suppression_enabled = true;
  value.suppression_runtime_active = true; value.candidates_before_suppression = 2;
  value.candidates_after_suppression = 2; value.map_generation = 1;
  value.decision_map_generation = 2; value.costmap_generation = 3; value.local_costmap_generation = 4;
  value.robot_pose.position.x = 2.5; value.robot_pose.position.y = 2.5;
  value.robot_pose.orientation.w = 1.0; value.robot_pose_stamp.sec = 10;
  value.robot_pose_source = "test";
  value.parameters.schema_version = 1; value.parameters.global_frame = "map";
  value.parameters.robot_base_frame = "base_footprint";
  value.parameters.fingerprint_fnv1a64 = formal_candidate_parameter_fingerprint(value.parameters);
  for (std::size_t index = 0; index < 2; ++index) {
    frontier_exploration_ros2::msg::TagCh2FrontierCandidate candidate;
    candidate.source_index = index; candidate.pre_suppression_source_index = index;
    candidate.centroid.x = 5.5 + static_cast<double>(index) * 2.0;
    candidate.centroid.y = 5.5;
    candidate.center_point = candidate.centroid;
    candidate.has_goal_point = !fallback;
    candidate.goal_point = candidate.centroid;
    candidate.size = static_cast<std::int32_t>(4U + index);
    value.candidates.push_back(candidate);
  }
  return value;
}

struct Fixture
{
  std::shared_ptr<MapSnapshotStore> maps;
  std::shared_ptr<FrontierBatchStore> candidates;
  std::shared_ptr<const JointDecisionSnapshot> snapshot;
  PlannerQueryRequest request;
  FrozenDecisionIdentity identity;
  PlannerConfigurationIdentity planner;
  Fixture()
  : maps(std::make_shared<MapSnapshotStore>()), candidates(std::make_shared<FrontierBatchStore>([] {
      FrontierBatchAdapterConfig config;
      config.accepted_source_revisions = {kRevision};
      return config;
    }())) {}
};

Fixture fixture(bool fallback = false)
{
  Fixture fixture;
  fixture.maps->receive_occupancy(occupancy(), 10 * kSecond);
  fixture.maps->receive_cost(cost(), 10 * kSecond);
  const auto captured = fixture.maps->capture(10 * kSecond);
  assert(captured.status == SnapshotStatus::VALID);
  FrontierBatchAdapterConfig adapter_config;
  adapter_config.accepted_source_revisions = {kRevision};
  const auto adapted = adapt_frontier_batch(batch(1U, fallback), adapter_config);
  assert(adapted.status == FrontierBatchAdaptStatus::VALID);
  assert(fixture.candidates->receive(*adapted.batch->source_message).status == FrontierBatchAdaptStatus::VALID);
  JointSnapshotBuildRequest build;
  build.joint_snapshot_id = 101U; build.candidate_pool_snapshot_id = 201U;
  build.maps = captured.snapshot; build.batch = adapted.batch;
  build.required_source_revision = kRevision; build.max_candidates = 2U;
  build.unified_cost = {2.0, 1.0, 1.0, EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED,
    0.0, 0.0, 1e-9};
  build.local_parameter_version = 9U;
  build.risk_configuration = {0.0, 65, {0.4, 0.2, 0.4}};
  FastCorridorWorkspace workspace;
  const auto built = build_joint_decision_snapshot(build, workspace);
  assert(built.snapshot);
  fixture.snapshot = built.snapshot;
  const auto query = build_planner_query_request(fixture.snapshot, 0U, 1U);
  assert(query.request);
  fixture.request = *query.request;
  fixture.planner = {fixture.request.action_name, fixture.request.planner_id,
    fixture.request.use_start, "cfg-hash", "test", 1U};
  fixture.identity.run_id = 11U; fixture.identity.decision_id = 12U; fixture.identity.freeze_id = 13U;
  fixture.identity.joint_snapshot_id = fixture.request.identity.joint_snapshot_id;
  fixture.identity.candidate_pool_snapshot_id = fixture.request.identity.candidate_pool_snapshot_id;
  fixture.identity.map_snapshot_id = fixture.request.identity.map_snapshot_id;
  fixture.identity.map_epoch = fixture.request.identity.map_epoch;
  fixture.identity.occupancy_content_version = fixture.request.identity.occupancy_content_version;
  fixture.identity.cost_content_version = fixture.request.identity.cost_content_version;
  fixture.identity.candidate_session_id = fixture.request.identity.candidate_session_id;
  fixture.identity.candidate_batch_id = fixture.request.identity.candidate_batch_id;
  fixture.identity.source_revision = fixture.request.identity.source_revision;
  fixture.identity.explorer_parameter_fingerprint = fixture.request.identity.parameter_fingerprint;
  fixture.identity.local_parameter_version = fixture.request.identity.local_parameter_version;
  fixture.identity.source_node_id = fixture.request.identity.source_node_id;
  fixture.identity.target_node_id = fixture.request.identity.target_node_id;
  fixture.identity.start = fixture.request.start.position;
  fixture.identity.goal = fixture.request.goal.position;
  fixture.identity.frame_id = fixture.request.start.frame_id;
  fixture.identity.planner = fixture.planner;
  return fixture;
}

FullCurrencyObservation current_observation()
{
  FullCurrencyObservation observation;
  observation.status = FullCurrencyStatus::CURRENT;
  return observation;
}

void test_geometry_diagnostic_records_frozen_and_current_costmap()
{
  auto f = fixture();
  auto changed = cost();
  changed.metadata.origin.position.x = 1.25;
  changed.metadata.origin.position.y = -0.5;
  f.maps->receive_cost(changed, 11 * kSecond);
  const auto observed = observe_full_currency(*f.snapshot, *f.maps, *f.candidates, 9U,
    f.planner, f.planner);
  assert(observed.raw_cost_changed);
  assert(observed.frozen_cost_record && observed.current_cost_record);
  assert(observed.frozen_cost_record->content_version != observed.current_cost_record->content_version);
  assert(observed.current_cost_record->content_version == observed.after_cost_content);
  assert(observed.geometry_incompatible);
  assert(observed.frozen_cost_geometry.has_value());
  assert(observed.current_cost_geometry.has_value());
  assert(observed.frozen_cost_geometry->width == 30U);
  assert(observed.current_cost_geometry->origin_x == 1.25);
  assert(observed.current_cost_geometry->origin_y == -0.5);
}

PlannerObservation controlled_success(const Fixture & fixture, bool stale = false)
{
  PlannerExecutionResult execution;
  execution.status = PlannerExecutionStatus::SUCCESS;
  execution.planner_error_code = 0;
  execution.path_frame_id = fixture.request.start.frame_id;
  execution.path = {fixture.request.start.position, fixture.request.goal.position};
  const auto adapted = adapt_planner_execution_result(fixture.request, execution);
  assert(adapted.status == PlannerQueryStatus::SUCCESS && adapted.refined_cost);
  const auto gated = gate_planner_result_by_currency(adapted,
    JointSnapshotCurrencyStatus::CURRENT,
    stale ? JointSnapshotCurrencyStatus::OCCUPANCY_CONTENT_CHANGED :
    JointSnapshotCurrencyStatus::CURRENT);
  const auto now = std::chrono::steady_clock::now();
  FullCurrencyObservation use_observation = current_observation();
  if (stale) {use_observation.status = FullCurrencyStatus::STALE; use_observation.occupancy_changed = true;}
  return build_planner_observation(fixture.request, execution, gated, now,
    now + std::chrono::milliseconds(10), now + std::chrono::milliseconds(20),
    fixture.identity, fixture.planner, current_observation(), current_observation(),
    use_observation,
    CleanupStatus::CONFIRMED, true);
}

PlannerObservation valid_observation()
{
  PlannerObservation p;
  const auto t = std::chrono::steady_clock::now();
  p.original_status = PlannerQueryStatus::STALE;
  p.action_status = PlannerExecutionStatus::SUCCESS;
  p.nav2_error_code = 0;
  p.diagnostic_refined_cost = 4.5;
  p.submitted_at = t;
  p.completed_at = t + std::chrono::milliseconds(10);
  p.used_at = t + std::chrono::milliseconds(20);
  p.valid_path = true;
  p.identity_compatible = true;
  p.evidence_bound = true;
  p.query_identity_complete = true;
  p.action_cleanup_confirmed = true;
  p.cleanup = CleanupStatus::CONFIRMED;
  p.planner = {"/compute_path_to_pose", "GridBased", true, "cfg-hash", "test", 1};
  p.at_submit.status = FullCurrencyStatus::CURRENT;
  p.at_complete.status = FullCurrencyStatus::CURRENT;
  p.at_use.status = FullCurrencyStatus::STALE;
  p.at_use.occupancy_changed = true;
  p.source_identity.joint_snapshot_id = 1;
  p.source_identity.candidate_pool_snapshot_id = 2;
  p.source_identity.map_snapshot_id = 3;
  p.source_identity.map_epoch = 0;
  p.source_identity.occupancy_content_version = 5;
  p.source_identity.cost_content_version = 6;
  p.source_identity.candidate_session_id = "session";
  p.source_identity.candidate_batch_id = 7;
  p.source_identity.source_revision = "revision";
  p.source_identity.explorer_parameter_fingerprint = 8;
  p.source_identity.local_parameter_version = 9;
  p.source_identity.source_node_id = 0;
  p.source_identity.target_node_id = 1;
  p.query_identity.joint_snapshot_id = 1;
  p.query_identity.candidate_pool_snapshot_id = 2;
  p.query_identity.map_snapshot_id = 3;
  p.query_identity.map_epoch = 0;
  p.query_identity.occupancy_content_version = 5;
  p.query_identity.cost_content_version = 6;
  p.query_identity.candidate_session_id = "session";
  p.query_identity.candidate_batch_id = 7;
  p.query_identity.source_revision = "revision";
  p.query_identity.parameter_fingerprint = 8;
  p.query_identity.local_parameter_version = 9;
  p.query_identity.source_node_id = 0;
  p.query_identity.target_node_id = 1;
  return p;
}

struct LightweightEstimateResult
{
  bool accepted{};
  bool certified{};
  std::string reason;
};

// Independent test-only policy.  This is intentionally not connected to the
// production admission function.  Raw-only staleness may produce a bounded,
// non-certified estimate, but identity, execution, path, cleanup, and every
// non-Raw currency condition remain hard requirements.
LightweightEstimateResult lightweight_estimate(const PlannerObservation & p)
{
  if (!p.evidence_bound || !p.query_identity_complete || !p.diagnostic_refined_cost ||
    !std::isfinite(*p.diagnostic_refined_cost) || *p.diagnostic_refined_cost < 0.0 ||
    p.action_status != PlannerExecutionStatus::SUCCESS || p.nav2_error_code != 0 ||
    !p.valid_path || !p.identity_compatible || !p.action_cleanup_confirmed ||
    p.cleanup == CleanupStatus::UNCONFIRMED) {
    return {false, false, "invalid_action_identity_path_or_cleanup"};
  }
  const FullCurrencyObservation * observations[] = {&p.at_submit, &p.at_complete, &p.at_use};
  for (const auto * value : observations) {
    const bool raw_only_fence = value->raw_cost_changed && value->fence_changed &&
      !value->occupancy_changed && !value->epoch_changed && !value->geometry_incompatible &&
      !value->candidate_changed && !value->endpoints_changed &&
      !value->explorer_params_changed && !value->local_params_changed &&
      !value->planner_config_changed && !value->source_missing && !value->result_invalid;
    if ((value->status == FullCurrencyStatus::INDETERMINATE && !raw_only_fence) || value->epoch_changed ||
      value->geometry_incompatible || value->candidate_changed || value->endpoints_changed ||
      value->explorer_params_changed || value->local_params_changed ||
      value->planner_config_changed || value->source_missing || value->result_invalid ||
      (value->fence_changed && !raw_only_fence)) {
      return {false, false, "non_raw_currency_invalidated"};
    }
  }
  return {true, false, "raw_only_non_certified_estimate"};
}

PlannerObservation same_input_raw_only_observation(const Fixture & f, bool stable = false)
{
  const auto before_maps = f.maps->observe();
  const auto before_candidates = f.candidates->observe();
  auto changed = cost();
  changed.data[0] = 1U;
  f.maps->receive_cost(changed, 11 * kSecond);
  const auto after_maps = f.maps->observe();
  const auto after_candidates = f.candidates->observe();
  const auto observed = observe_full_currency(*f.snapshot, stable ? after_maps : before_maps, after_maps,
    stable ? after_candidates : before_candidates, after_candidates, f.snapshot->local_parameter_version(),
    f.planner, f.planner);
  assert(observed.raw_cost_changed);
  assert(!observed.occupancy_changed && !observed.epoch_changed &&
    !observed.geometry_incompatible && !observed.candidate_changed &&
    !observed.endpoints_changed && !observed.explorer_params_changed &&
    !observed.local_params_changed && !observed.planner_config_changed);

  PlannerExecutionResult execution;
  execution.status = PlannerExecutionStatus::SUCCESS;
  execution.planner_error_code = 0;
  execution.path_frame_id = f.request.start.frame_id;
  execution.path = {f.request.start.position, f.request.goal.position};
  const auto adapted = adapt_planner_execution_result(f.request, execution);
  assert(adapted.status == PlannerQueryStatus::SUCCESS && adapted.refined_cost);
  const auto gated = gate_planner_result_by_currency(adapted,
    JointSnapshotCurrencyStatus::CURRENT, JointSnapshotCurrencyStatus::CURRENT);
  const auto now = std::chrono::steady_clock::now();
  return build_planner_observation(f.request, execution, gated, now,
    now + std::chrono::milliseconds(10), now + std::chrono::milliseconds(20),
    f.identity, f.planner, observed, observed, observed,
    CleanupStatus::CONFIRMED, true);
}

void test_fair_raw_only_controlled_comparison()
{
  const auto observation = same_input_raw_only_observation(fixture());
  const auto strict = admit_cost(observation);
  const auto lightweight = lightweight_estimate(observation);
  if (!lightweight.accepted) {
    std::cerr << "LIGHTWEIGHT_REJECT reason=" << lightweight.reason
      << " evidence_bound=" << observation.evidence_bound
      << " query_identity_complete=" << observation.query_identity_complete
      << " valid_path=" << observation.valid_path
      << " identity_compatible=" << observation.identity_compatible
      << " cleanup=" << observation.action_cleanup_confirmed << "\n";
    const FullCurrencyObservation * values[] = {
      &observation.at_submit, &observation.at_complete, &observation.at_use};
    for (std::size_t i = 0; i < 3; ++i) {
      std::cerr << "OBS" << i << " status=" << full_currency_status_string(values[i]->status)
        << " raw=" << values[i]->raw_cost_changed << " epoch=" << values[i]->epoch_changed
        << " geom=" << values[i]->geometry_incompatible << " cand=" << values[i]->candidate_changed
        << " end=" << values[i]->endpoints_changed << " explorer=" << values[i]->explorer_params_changed
        << " local=" << values[i]->local_params_changed << " planner=" << values[i]->planner_config_changed
        << " source=" << values[i]->source_missing << " invalid=" << values[i]->result_invalid
        << " fence=" << values[i]->fence_changed << "\n";
    }
  }
  assert(strict.admission == CostAdmission::DIAGNOSTIC_ONLY);
  assert(lightweight.accepted && !lightweight.certified);

  auto candidate_identity = observation;
  candidate_identity.at_use.candidate_changed = true;
  assert(admit_cost(candidate_identity).admission == CostAdmission::DIAGNOSTIC_ONLY);
  assert(!lightweight_estimate(candidate_identity).accepted);

  auto planner_identity = observation;
  planner_identity.at_use.planner_config_changed = true;
  assert(admit_cost(planner_identity).admission == CostAdmission::DIAGNOSTIC_ONLY);
  assert(!lightweight_estimate(planner_identity).accepted);

  auto invalid_action = observation;
  invalid_action.action_status = PlannerExecutionStatus::TIMEOUT;
  assert(admit_cost(invalid_action).admission == CostAdmission::NO_RESULT);
  assert(!lightweight_estimate(invalid_action).accepted);

  auto invalid_path = observation;
  invalid_path.valid_path = false;
  assert(admit_cost(invalid_path).admission == CostAdmission::NO_RESULT);
  assert(!lightweight_estimate(invalid_path).accepted);

  auto unconfirmed_cleanup = observation;
  unconfirmed_cleanup.action_cleanup_confirmed = false;
  unconfirmed_cleanup.cleanup = CleanupStatus::UNCONFIRMED;
  assert(admit_cost(unconfirmed_cleanup).admission == CostAdmission::DIAGNOSTIC_ONLY);
  assert(!lightweight_estimate(unconfirmed_cleanup).accepted);

  std::cout << "PASS T5_CANDIDATE_IDENTITY_REJECTED\n";
  std::cout << "PASS T6_SAME_INPUT_PRODUCTION_ADMISSION strict=DIAGNOSTIC_ONLY\n";
  std::cout << "PASS T6_LIGHTWEIGHT_BOUNDARY non_certified_estimate=true\n";
  std::cout << "PASS T7_INVALID_RESULT_AND_CLEANUP_REJECTED\n";
  std::cout << "DECISION_OUTPUT_AVAILABLE strict=false lightweight=true\n";
  std::cout << "DECISION_QUALITY_VERIFIED strict=false lightweight=false\n";
  std::cout << "REFERENCE_NOT_AVAILABLE\n";
}

void test_production_lightweight_admission()
{
  auto p = same_input_raw_only_observation(fixture(), true);
  CostAdmissionConfig config;
  config.lightweight_raw_cost_currency_enabled = true;
  assert(admit_cost(p).admission == CostAdmission::DIAGNOSTIC_ONLY);
  const auto accepted = admit_cost(p, config);
  assert(accepted.admission == CostAdmission::LIGHTWEIGHT_NONCERTIFIED_ESTIMATE && accepted.online_usable_cost);
  assert(p.at_use.raw_cost_changed && p.at_use.status == FullCurrencyStatus::STALE);
  const auto reject = [&](PlannerObservation invalid) {
    const auto result = admit_cost(invalid, config);
    assert(!result.online_usable_cost && result.admission != CostAdmission::LIGHTWEIGHT_NONCERTIFIED_ESTIMATE);
  };
  auto invalid = p; ++invalid.query_identity.candidate_batch_id; reject(invalid);
  invalid = p; invalid.at_use.occupancy_changed = true; reject(invalid);
  invalid = p; invalid.at_use.epoch_changed = true; reject(invalid);
  invalid = p; invalid.at_use.geometry_incompatible = true; reject(invalid);
  invalid = p; invalid.action_status = PlannerExecutionStatus::PLANNER_FAILURE; reject(invalid);
  invalid = p; invalid.cleanup = CleanupStatus::UNCONFIRMED; invalid.action_cleanup_confirmed = false; reject(invalid);
  invalid = p; invalid.at_use.fence_changed = true; reject(invalid);
  invalid = p; invalid.used_at += std::chrono::seconds(2); reject(invalid);
  invalid = p; invalid.diagnostic_refined_cost = std::nan(""); reject(invalid);
  std::cout << "PASS LW_T1_STRICT LW_T2_ADMISSION LW_T3_HARD_COUNTEREXAMPLES\n";
}

void test_rolling_planner_matrix_admission()
{
  auto observation = valid_observation();
  observation.original_status = PlannerQueryStatus::SUCCESS;
  observation.at_submit.status = FullCurrencyStatus::CURRENT;
  observation.at_complete.status = FullCurrencyStatus::STALE;
  observation.at_complete.raw_cost_changed = true;
  observation.at_use.status = FullCurrencyStatus::STALE;
  observation.at_use.occupancy_changed = false;
  observation.at_use.raw_cost_changed = true;
  assert(rolling_planner_matrix_eligible(observation.at_complete));
  assert(rolling_planner_matrix_eligible(observation.at_use));
  CostAdmissionConfig config;
  config.rolling_planner_matrix_enabled = true;
  const auto rolling = admit_cost(observation, config);
  assert(rolling.admission == CostAdmission::ONLINE_ESTIMATE && rolling.online_usable_cost);

  auto occupancy = observation;
  occupancy.at_use.occupancy_changed = true;
  assert(admit_cost(occupancy, config).admission == CostAdmission::DIAGNOSTIC_ONLY);
  auto identity = observation;
  identity.at_use.candidate_changed = true;
  assert(admit_cost(identity, config).admission == CostAdmission::DIAGNOSTIC_ONLY);
  auto no_raw_change = observation;
  no_raw_change.at_complete.raw_cost_changed = false;
  no_raw_change.at_use.raw_cost_changed = false;
  no_raw_change.at_complete.status = FullCurrencyStatus::CURRENT;
  no_raw_change.at_use.status = FullCurrencyStatus::CURRENT;
  assert(admit_cost(no_raw_change, config).admission == CostAdmission::B3_CURRENT);
  std::cout << "PASS ROLLING_MATRIX_RAW_ONLY_ONLINE_ESTIMATE\n";
  std::cout << "PASS ROLLING_MATRIX_OCCUPANCY_AND_IDENTITY_REJECTED\n";
}

void test_full_plancost_rolling_content_admission()
{
  auto observation = valid_observation();
  observation.original_status = PlannerQueryStatus::SUCCESS;
  observation.at_complete.status = FullCurrencyStatus::STALE;
  observation.at_complete.occupancy_changed = true;
  observation.at_use.status = FullCurrencyStatus::STALE;
  observation.at_use.occupancy_changed = true;
  assert(full_plancost_rolling_content_eligible(observation.at_complete));
  assert(full_plancost_rolling_content_eligible(observation.at_use));
  CostAdmissionConfig config;
  config.full_plancost_rolling_decision_enabled = true;
  const auto accepted = admit_cost(observation, config);
  assert(accepted.admission == CostAdmission::ONLINE_ESTIMATE && accepted.online_usable_cost);

  auto identity = observation;
  identity.at_use.candidate_changed = true;
  assert(!full_plancost_rolling_content_eligible(identity.at_use));
  assert(admit_cost(identity, config).admission == CostAdmission::DIAGNOSTIC_ONLY);
  auto geometry = observation;
  geometry.at_use.geometry_incompatible = true;
  assert(admit_cost(geometry, config).admission == CostAdmission::DIAGNOSTIC_ONLY);
  std::cout << "PASS FULL_PLANCOST_ROLLING_CONTENT_ONLINE_ESTIMATE_AND_SAFETY_BOUNDARIES\n";
}
}

int main()
{
  test_production_lightweight_admission();
  test_rolling_planner_matrix_admission();
  test_full_plancost_rolling_content_admission();
  test_fair_raw_only_controlled_comparison();
  test_geometry_diagnostic_records_frozen_and_current_costmap();
  const auto bound_fixture = fixture();
  const auto fallback_fixture = fixture(true);
  const auto fallback_before_maps = fallback_fixture.maps->observe();
  const auto fallback_before_candidates = fallback_fixture.candidates->observe();
  const auto fallback_same = observe_full_currency(*fallback_fixture.snapshot,
    fallback_before_maps, fallback_before_maps, fallback_before_candidates,
    fallback_before_candidates, fallback_fixture.snapshot->local_parameter_version(),
    fallback_fixture.planner, fallback_fixture.planner);
  assert(!fallback_same.endpoints_changed && fallback_same.status == FullCurrencyStatus::CURRENT);
  const auto b3_current = controlled_success(bound_fixture);
  assert(admit_cost(b3_current).admission == CostAdmission::B3_CURRENT);
  const auto online_estimate = controlled_success(bound_fixture, true);
  assert(admit_cost(online_estimate).admission == CostAdmission::ONLINE_ESTIMATE);

  auto wrong_start = bound_fixture.request;
  wrong_start.start.position.x += 1.0;
  PlannerExecutionResult nominal;
  nominal.status = PlannerExecutionStatus::SUCCESS;
  nominal.planner_error_code = 0;
  nominal.path_frame_id = bound_fixture.request.start.frame_id;
  nominal.path = {bound_fixture.request.start.position, bound_fixture.request.goal.position};
  auto wrong_start_result = adapt_planner_execution_result(wrong_start, nominal);
  auto wrong_start_gated = gate_planner_result_by_currency(wrong_start_result,
    JointSnapshotCurrencyStatus::CURRENT, JointSnapshotCurrencyStatus::CURRENT);
  auto wrong_start_observation = build_planner_observation(wrong_start, nominal,
    wrong_start_gated, std::chrono::steady_clock::now(), std::chrono::steady_clock::now(),
    std::chrono::steady_clock::now(), bound_fixture.identity, bound_fixture.planner,
    current_observation(), current_observation(), current_observation(), CleanupStatus::CONFIRMED, true);
  assert(admit_cost(wrong_start_observation).admission == CostAdmission::NO_RESULT);
  assert(!wrong_start_observation.evidence_reasons.empty());

  auto wrong_planner = bound_fixture.request;
  wrong_planner.planner_id = "OtherPlanner";
  auto wrong_planner_result = adapt_planner_execution_result(wrong_planner, nominal);
  auto wrong_planner_gated = gate_planner_result_by_currency(wrong_planner_result,
    JointSnapshotCurrencyStatus::CURRENT, JointSnapshotCurrencyStatus::CURRENT);
  auto wrong_planner_observation = build_planner_observation(wrong_planner, nominal,
    wrong_planner_gated, std::chrono::steady_clock::now(), std::chrono::steady_clock::now(),
    std::chrono::steady_clock::now(), bound_fixture.identity, bound_fixture.planner,
    current_observation(), current_observation(), current_observation(), CleanupStatus::CONFIRMED, true);
  assert(admit_cost(wrong_planner_observation).admission == CostAdmission::NO_RESULT);

  const auto before_maps = bound_fixture.maps->observe();
  const auto before_candidates = bound_fixture.candidates->observe();
  bound_fixture.maps->receive_occupancy(occupancy(1), 11 * kSecond);
  bound_fixture.maps->receive_cost(cost(1), 11 * kSecond);
  FrontierBatchAdapterConfig next_config;
  next_config.accepted_source_revisions = {kRevision};
  const auto adapted_next = adapt_frontier_batch(batch(2U), next_config);
  assert(adapted_next.status == FrontierBatchAdaptStatus::VALID);
  assert(bound_fixture.candidates->receive(*adapted_next.batch->source_message).status == FrontierBatchAdaptStatus::VALID);
  const auto after_maps = bound_fixture.maps->observe();
  const auto after_candidates = bound_fixture.candidates->observe();
  const auto frozen_planner = bound_fixture.planner;
  const auto multi = observe_full_currency(*bound_fixture.snapshot, before_maps, after_maps,
    before_candidates, after_candidates, bound_fixture.snapshot->local_parameter_version(),
    frozen_planner, frozen_planner);
  assert(multi.occupancy_changed && multi.raw_cost_changed && multi.candidate_changed);
  assert(multi.status == FullCurrencyStatus::INDETERMINATE);

  const auto relation_it = std::find_if(bound_fixture.snapshot->relation_risks().begin(),
    bound_fixture.snapshot->relation_risks().end(), [](const JointRelationRisk & value) {
      return value.relation.source_node_id == 0U && value.relation.target_node_id == 1U;
    });
  assert(relation_it != bound_fixture.snapshot->relation_risks().end());
  RiskFeatureResult valid_features;
  valid_features.status = RiskFeatureStatus::VALID;
  valid_features.risk_score = 0.4;
  const JointRelationRisk synthetic_risk{relation_it->relation, valid_features,
    JointRelationRiskStatus::MAP_ASSOCIATION_NOT_VERIFIED, std::nullopt};
  const auto risk_now = std::chrono::steady_clock::now();
  const auto admitted_risk = admit_risk(*bound_fixture.snapshot, synthetic_risk,
    bound_fixture.identity, current_observation(), risk_now);
  assert(admitted_risk.admission == RiskAdmission::ONLINE_ADMISSIBLE);
  assert(admitted_risk.online_risk_score && *admitted_risk.online_risk_score == 0.4);
  const auto missing_risk = JointRelationRisk{relation_it->relation, RiskFeatureResult{},
    JointRelationRiskStatus::MAP_ASSOCIATION_NOT_VERIFIED, std::nullopt};
  const auto unavailable_risk = admit_risk(*bound_fixture.snapshot, missing_risk,
    bound_fixture.identity, current_observation(), risk_now);
  assert(unavailable_risk.admission == RiskAdmission::UNAVAILABLE);
  assert(!unavailable_risk.online_risk_score);
  auto occupancy_only = current_observation();
  occupancy_only.occupancy_changed = true;
  assert(admit_risk(*bound_fixture.snapshot, synthetic_risk, bound_fixture.identity,
    occupancy_only, risk_now).admission == RiskAdmission::ONLINE_ADMISSIBLE);
  assert(admit_risk(*bound_fixture.snapshot, synthetic_risk, bound_fixture.identity,
    current_observation(), risk_now + std::chrono::seconds(1)).admission == RiskAdmission::UNAVAILABLE);

  auto online = admit_cost(valid_observation());
  assert(online.admission == CostAdmission::ONLINE_ESTIMATE);
  assert(online.online_usable_cost && *online.online_usable_cost == 4.5);

  auto hard = valid_observation();
  hard.at_use.raw_cost_changed = true;
  assert(admit_cost(hard).admission == CostAdmission::DIAGNOSTIC_ONLY);

  auto identity = valid_observation();
  identity.identity_compatible = false;
  assert(admit_cost(identity).admission == CostAdmission::NO_RESULT);

  auto missing_query_identity = valid_observation();
  missing_query_identity.query_identity.joint_snapshot_id = 0;
  assert(admit_cost(missing_query_identity).admission == CostAdmission::NO_RESULT);

  auto complete_hard_failure = valid_observation();
  complete_hard_failure.at_complete.raw_cost_changed = true;
  assert(admit_cost(complete_hard_failure).admission == CostAdmission::DIAGNOSTIC_ONLY);

  auto expired = valid_observation();
  expired.used_at = expired.completed_at + std::chrono::seconds(6);
  assert(admit_cost(expired).admission == CostAdmission::DIAGNOSTIC_ONLY);

  auto failed = valid_observation();
  failed.action_status = PlannerExecutionStatus::TIMEOUT;
  assert(admit_cost(failed).admission == CostAdmission::NO_RESULT);

  FrozenDecisionIdentity a;
  a.run_id = 9007199254740993ULL; a.decision_id = 2; a.freeze_id = 3;
  a.candidate_session_id = "quote\\slash";
  const auto json = frozen_identity_json(a);
  assert(json.find("\"run_id\":\"9007199254740993\"") != std::string::npos);
  assert(json.find("\"freeze_id\":\"3\"") != std::string::npos);
  assert(json.find("quote\\\\slash") != std::string::npos);
  a.candidate_session_id = std::string("a\0b", 3) + "\"\\\n\r\t";
  a.planner.planner_id = "planner\n\t\"";
  a.planner.use_start = true;
  const auto parsed = nlohmann::json::parse(frozen_identity_json(a));
  assert(parsed.size() == 18 && parsed.at("planner").size() == 6);
  assert(parsed.at("candidate_session_id") == a.candidate_session_id);
  assert(parsed.at("run_id") == "9007199254740993");
  assert(parsed.at("planner").at("planner_id") == a.planner.planner_id);
  assert(parsed.at("planner").at("use_start") == true);
  assert(parsed.at("planner").at("configuration_version").is_string());
  std::cout << "D-Fix-1 online admission synthetic tests passed\n";
}
