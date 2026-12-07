#include "tag_ch2_ros_adapter/tag_ch2_decision_ros_bridge.hpp"

#include <chrono>
#include <cmath>
#include <functional>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

namespace
{
using namespace tag_ch2;
using namespace tag_ch2::ros_adapter;
using Batch = frontier_exploration_ros2::msg::TagCh2FrontierBatch;
using Clock = std::chrono::steady_clock;
constexpr std::int64_t kSecond = 1000000000LL;
constexpr char kRevision[] = "43c2d60b926190d615670d38f7d765124f42b037";

void require(bool condition, const std::string & reason)
{
  if (!condition) {throw std::runtime_error(reason);}
}

nav_msgs::msg::OccupancyGrid occupancy(std::int8_t first = 0)
{
  nav_msgs::msg::OccupancyGrid value;
  value.header.frame_id = "map";
  value.header.stamp.sec = 10;
  value.info.width = 30U;
  value.info.height = 30U;
  value.info.resolution = 1.0;
  value.info.origin.orientation.w = 1.0;
  value.data.assign(900U, 0);
  value.data.front() = first;
  return value;
}

nav2_msgs::msg::Costmap costmap(std::uint8_t first = 10U)
{
  nav2_msgs::msg::Costmap value;
  value.header.frame_id = "map";
  value.header.stamp.sec = 10;
  value.metadata.size_x = 30U;
  value.metadata.size_y = 30U;
  value.metadata.resolution = 1.0;
  value.metadata.origin.orientation.w = 1.0;
  value.data.assign(900U, 10U);
  value.data.front() = first;
  return value;
}

Batch batch(std::size_t count, std::uint64_t id = 1U)
{
  Batch value;
  value.header.frame_id = "map";
  value.header.stamp.sec = 10;
  value.schema_version = 2U;
  value.source_revision = kRevision;
  value.source_kind = "MAIN_FRONTIER_EXPLORER_POST_SUPPRESSION";
  value.session_id = "decision-bridge-session";
  value.batch_id = id;
  value.event_type = Batch::EVENT_NORMAL_SELECTION;
  value.outcome = count == 0U ? Batch::OUTCOME_NO_CANDIDATES :
    Batch::OUTCOME_CANDIDATES_AVAILABLE;
  value.suppression_filter_executed = true;
  value.suppression_enabled = true;
  value.suppression_runtime_active = true;
  value.candidates_before_suppression = static_cast<std::uint32_t>(count);
  value.candidates_after_suppression = static_cast<std::uint32_t>(count);
  value.map_generation = 1U;
  value.decision_map_generation = 2U;
  value.costmap_generation = 3U;
  value.local_costmap_generation = 4U;
  value.robot_pose.position.x = 2.5;
  value.robot_pose.position.y = 2.5;
  value.robot_pose.orientation.w = 1.0;
  value.robot_pose_stamp.sec = 10;
  value.robot_pose_source = "test";
  value.parameters.schema_version = 1U;
  value.parameters.global_frame = "map";
  value.parameters.robot_base_frame = "base_footprint";
  value.parameters.fingerprint_fnv1a64 = formal_candidate_parameter_fingerprint(value.parameters);
  for (std::size_t index = 0U; index < count; ++index) {
    frontier_exploration_ros2::msg::TagCh2FrontierCandidate candidate;
    candidate.source_index = static_cast<std::uint32_t>(index);
    candidate.pre_suppression_source_index = static_cast<std::uint32_t>(index);
    candidate.centroid.x = 5.5 + static_cast<double>(index) * 2.0;
    candidate.centroid.y = 5.5;
    candidate.center_point = candidate.centroid;
    candidate.has_goal_point = true;
    candidate.goal_point = candidate.centroid;
    candidate.size = static_cast<std::int32_t>(5U + index);
    value.candidates.push_back(candidate);
  }
  return value;
}

PlannerConfigurationIdentity planner()
{
  return {"/compute_path_to_pose", "GridBased", true,
    "controlled-config-identity", "test-declaration", 1U};
}

struct Fixture
{
  Clock::time_point received_at;
  std::shared_ptr<MapSnapshotStore> maps;
  std::shared_ptr<FrontierBatchStore> candidates;
  std::shared_ptr<const JointDecisionSnapshot> snapshot;
  RosFrozenDecisionBundle bundle;
};

Fixture make_fixture(std::size_t count = 3U, std::size_t horizon = 2U)
{
  Fixture result;
  result.received_at = Clock::now();
  result.maps = std::make_shared<MapSnapshotStore>();
  FrontierBatchAdapterConfig adapter;
  adapter.accepted_source_revisions = {kRevision};
  result.candidates = std::make_shared<FrontierBatchStore>(adapter);
  result.maps->receive_occupancy(occupancy(), 10 * kSecond, result.received_at);
  result.maps->receive_cost(costmap(), 10 * kSecond, result.received_at);
  const auto captured = result.maps->capture(10 * kSecond);
  require(captured.snapshot != nullptr, "map snapshot capture failed");
  const auto adapted = result.candidates->receive(batch(count));
  require(adapted.batch != nullptr, "formal candidate batch adaptation failed");
  JointSnapshotBuildRequest request;
  request.joint_snapshot_id = 101U;
  request.candidate_pool_snapshot_id = 201U;
  request.maps = captured.snapshot;
  request.batch = adapted.batch;
  request.required_source_revision = kRevision;
  request.max_candidates = count == 0U ? 1U : count;
  request.unified_cost = {1.0, 0.0, 0.0, EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED,
    0.0, 0.0, 1.0e-9};
  request.local_parameter_version = 9U;
  request.risk_configuration = {0.0, 65, {0.4, 0.2, 0.4}};
  request.map_evidence.claimed_status = SourceAssociationStatus::NOT_VERIFIED;
  FastCorridorWorkspace workspace;
  const auto built = build_joint_decision_snapshot(request, workspace);
  require(built.snapshot != nullptr, "joint decision snapshot build failed");
  result.snapshot = built.snapshot;
  const auto bundle = build_ros_frozen_decision_bundle(
    {result.snapshot, 11U, 12U, 13U, horizon, planner(), result.received_at});
  require(bundle.bundle.has_value(), "ROS frozen decision bundle build failed");
  result.bundle = *bundle.bundle;
  return result;
}

FullCurrencyObservation current()
{
  FullCurrencyObservation result;
  result.status = FullCurrencyStatus::CURRENT;
  return result;
}

BaselinePreviewConfig baseline_config()
{
  BaselinePreviewConfig value;
  value.query_budget = 2U;
  value.dp_budget = 8U;
  value.phase1_alpha = 0.5;
  value.prepare_duration = std::chrono::seconds(5);
  value.cycle_duration = std::chrono::seconds(5);
  return value;
}
}  // namespace

int main()
{
  unsigned passed = 0U;
  auto test = [&passed](const char * name, const std::function<void()> & function) {
      function();
      ++passed;
      std::cout << "PASS " << name << '\n';
    };
  try {
    test("T1_valid_joint_snapshot_identity", []() {
      const auto fixture = make_fixture();
      const auto & id = fixture.bundle.source_identity;
      const auto expected_planner = planner();
      require(id.run_id == 11U && id.decision_id == 12U && id.freeze_id == 13U &&
        id.joint_snapshot_id == fixture.snapshot->snapshot_id() &&
        id.candidate_pool_snapshot_id == fixture.snapshot->candidate_pool()->snapshot_id() &&
        id.map_snapshot_id == fixture.snapshot->maps()->snapshot_id &&
        id.map_epoch == fixture.snapshot->maps()->epoch &&
        id.occupancy_content_version == fixture.snapshot->maps()->occupancy->content_version &&
        id.cost_content_version == fixture.snapshot->maps()->cost->content_version &&
        id.candidate_session_id == fixture.snapshot->batch()->metadata.session_id &&
        id.candidate_batch_id == fixture.snapshot->batch()->metadata.batch_id &&
        id.source_revision == fixture.snapshot->batch()->metadata.source_revision &&
        id.explorer_parameter_fingerprint ==
        fixture.snapshot->batch()->metadata.parameter_fingerprint &&
        id.local_parameter_version == fixture.snapshot->local_parameter_version() &&
        id.planner.action_name == expected_planner.action_name &&
        id.planner.planner_id == expected_planner.planner_id &&
        id.planner.use_start == expected_planner.use_start &&
        id.planner.configuration_identity ==
        expected_planner.relevant_configuration_identity &&
        id.planner.configuration_source == expected_planner.configuration_source &&
        id.planner.configuration_version == expected_planner.configuration_version,
        "frozen identity does not preserve joint source versions");
    });
    test("T2_identity_mismatch_rejected", []() {
      auto fixture = make_fixture();
      ++fixture.bundle.source_identity.map_snapshot_id;
      const auto preview = solve_baseline_preview(
        fixture.bundle, baseline_config(), fixture.received_at);
      require(preview.status == RosDecisionBridgeStatus::IDENTITY_MISMATCH && !preview.frozen,
        "tampered frozen identity produced a valid context");
    });
    test("T3_not_verified_preview_is_not_certified", []() {
      const auto fixture = make_fixture();
      require(!fixture.bundle.strict_map_association_verified &&
        !fixture.bundle.diagnostics.empty(),
        "NOT_VERIFIED association was upgraded");
      const auto preview = solve_baseline_preview(
        fixture.bundle, baseline_config(), fixture.received_at);
      require(preview.status == RosDecisionBridgeStatus::VALID &&
        preview.preview_label == "BASELINE_PREVIEW_ONLY",
        "NOT_VERIFIED association did not remain a baseline preview");
    });
    test("T4_online_risk_uses_admit_risk", []() {
      const auto fixture = make_fixture();
      const auto risks = build_risk_eligibility(fixture.bundle, current(),
        fixture.received_at + std::chrono::milliseconds(100),
        {std::chrono::milliseconds(500)});
      require(risks.valid_count > 0U && risks.unavailable_count == 0U,
        "valid D-Fix-1 risk admission was not mapped to VALID");
      for (const auto & diagnostic : risks.diagnostics) {
        require(diagnostic.admission == RiskAdmission::ONLINE_ADMISSIBLE &&
          diagnostic.eligibility.status == RiskEligibilityStatus::VALID &&
          diagnostic.eligibility.score.has_value(),
          "valid risk bypassed or disagreed with admit_risk");
      }
    });
    test("T5_expired_and_mismatched_risk_not_zero", []() {
      const auto fixture = make_fixture();
      const auto expired = build_risk_eligibility(fixture.bundle, current(),
        fixture.received_at + std::chrono::seconds(1),
        {std::chrono::milliseconds(500)});
      require(expired.valid_count == 0U && expired.unavailable_count > 0U,
        "expired risk remained valid");
      for (const auto & item : expired.eligible) {
        require(item.second.status == RiskEligibilityStatus::EXPIRED && !item.second.score,
          "expired risk was converted to a zero or valid score");
      }
      auto mismatched = fixture.bundle;
      ++mismatched.source_identity.candidate_batch_id;
      const auto rejected = build_risk_eligibility(mismatched, current(),
        fixture.received_at + std::chrono::milliseconds(100),
        {std::chrono::milliseconds(500)});
      require(rejected.valid_count == 0U, "identity-mismatched risk remained valid");
      for (const auto & item : rejected.eligible) {
        require(item.second.status == RiskEligibilityStatus::IDENTITY_MISMATCH &&
          !item.second.score, "identity mismatch was not preserved");
      }
    });
    test("T6_occupancy_only_change", []() {
      auto fixture = make_fixture();
      const auto before_maps = fixture.maps->observe();
      const auto candidates = fixture.candidates->observe();
      fixture.maps->receive_occupancy(occupancy(100), 10 * kSecond,
        fixture.received_at + std::chrono::milliseconds(10));
      const auto observation = observe_full_currency(*fixture.snapshot, before_maps,
        fixture.maps->observe(), candidates, candidates, 9U, planner(), planner());
      const auto converted = convert_full_currency(observation);
      require(observation.occupancy_changed && !observation.raw_cost_changed &&
        converted.decision.occupancy_changed && !converted.decision.raw_cost_changed,
        "occupancy-only change lost dimensional identity");
    });
    test("T7_simultaneous_occupancy_and_cost_change", []() {
      auto fixture = make_fixture();
      const auto before_maps = fixture.maps->observe();
      const auto candidates = fixture.candidates->observe();
      fixture.maps->receive_occupancy(occupancy(100), 10 * kSecond,
        fixture.received_at + std::chrono::milliseconds(10));
      fixture.maps->receive_cost(costmap(200), 10 * kSecond,
        fixture.received_at + std::chrono::milliseconds(10));
      const auto observation = observe_full_currency(*fixture.snapshot, before_maps,
        fixture.maps->observe(), candidates, candidates, 9U, planner(), planner());
      const auto converted = convert_full_currency(observation);
      require(observation.occupancy_changed && observation.raw_cost_changed &&
        converted.decision.occupancy_changed && converted.decision.raw_cost_changed &&
        converted.decision.hard_invalid(),
        "simultaneous occupancy and Costmap change did not remain hard invalid");
    });
    test("T8_indeterminate_fence_not_current", []() {
      auto fixture = make_fixture();
      const auto before_maps = fixture.maps->observe();
      const auto candidates = fixture.candidates->observe();
      fixture.maps->receive_occupancy(occupancy(), 10 * kSecond,
        fixture.received_at + std::chrono::milliseconds(10));
      const auto observation = observe_full_currency(*fixture.snapshot, before_maps,
        fixture.maps->observe(), candidates, candidates, 9U, planner(), planner());
      const auto converted = convert_full_currency(observation);
      require(observation.status == FullCurrencyStatus::INDETERMINATE &&
        observation.fence_changed && !converted.current &&
        !converted.risk_observation_usable && converted.decision.source_missing,
        "indeterminate fence was interpreted as CURRENT");
    });
    test("T9_fresh_reentry_occupancy_change", []() {
      FullCurrencyObservation observation;
      observation.status = FullCurrencyStatus::STALE;
      observation.occupancy_changed = true;
      require(fresh_input_reentry_eligible(observation),
        "legal occupancy change was not eligible for fresh input re-entry");
    });
    test("T10_fresh_reentry_rolling_geometry", []() {
      FullCurrencyObservation observation;
      observation.status = FullCurrencyStatus::STALE;
      observation.geometry_incompatible = true;
      observation.frozen_occupancy_geometry = CurrencyGeometryObservation{"map", 30U, 30U, 1.0, 0.0, 0.0, 0.0};
      observation.current_occupancy_geometry = CurrencyGeometryObservation{"map", 31U, 30U, 1.0, 1.0, 0.0, 0.0};
      observation.frozen_cost_geometry = observation.frozen_occupancy_geometry;
      observation.current_cost_geometry = observation.current_occupancy_geometry;
      require(fresh_input_reentry_eligible(observation),
        "compatible rolling geometry was not eligible for fresh input re-entry");
    });
    test("T11_fresh_reentry_joint_map_cost_change", []() {
      FullCurrencyObservation observation;
      observation.status = FullCurrencyStatus::STALE;
      observation.occupancy_changed = true;
      observation.raw_cost_changed = true;
      require(fresh_input_reentry_eligible(observation),
        "legal joint map/cost change was not eligible for fresh input re-entry");
    });
    test("T12_fresh_reentry_geometry_identity_rejected", []() {
      FullCurrencyObservation observation;
      observation.status = FullCurrencyStatus::STALE;
      observation.geometry_incompatible = true;
      observation.frozen_occupancy_geometry = CurrencyGeometryObservation{"map", 30U, 30U, 1.0, 0.0, 0.0, 0.0};
      observation.current_occupancy_geometry = CurrencyGeometryObservation{"odom", 31U, 30U, 1.0, 1.0, 0.0, 0.0};
      observation.frozen_cost_geometry = observation.frozen_occupancy_geometry;
      observation.current_cost_geometry = observation.current_occupancy_geometry;
      require(!fresh_input_reentry_eligible(observation),
        "incompatible frame was accepted for fresh input re-entry");
    });
    test("T13_fresh_reentry_fence_rejected", []() {
      FullCurrencyObservation observation;
      observation.status = FullCurrencyStatus::STALE;
      observation.occupancy_changed = true;
      observation.fence_changed = true;
      require(!fresh_input_reentry_eligible(observation),
        "fenced observation was accepted for fresh input re-entry");
    });
    test("T9_effective_horizon_clamped", []() {
      const auto fixture = make_fixture(2U, 5U);
      require(fixture.bundle.configured_horizon == 5U &&
        fixture.bundle.candidate_count == 2U && fixture.bundle.effective_horizon == 2U,
        "K_eff was not min(K_config,M)");
    });
    test("T10_frozen_directed_edge_mapping", []() {
      const auto fixture = make_fixture();
      const Edge edge{0U, 1U};
      const auto query = build_frozen_planner_query(
        fixture.bundle, fixture.bundle.source_identity, edge);
      require(query.request && query.request->identity.source_node_id == 0U &&
        query.request->identity.target_node_id == 1U &&
        query.request->start.position.x == query.request->relation.source_position.x &&
        query.request->goal.position.x == query.request->relation.target_position.x,
        "directed frozen edge endpoints changed");
      auto other = fixture.bundle.source_identity;
      ++other.freeze_id;
      const auto rejected = build_frozen_planner_query(fixture.bundle, other, edge);
      require(!rejected.request && rejected.status == PlannerQueryStatus::INVALID_REQUEST,
        "same numbered edge from another freeze was accepted");
    });
    test("T11_initial_baseline_dp", []() {
      const auto fixture = make_fixture();
      const auto preview = solve_baseline_preview(
        fixture.bundle, baseline_config(), fixture.received_at);
      require(preview.status == RosDecisionBridgeStatus::VALID && preview.frozen &&
        preview.competition && preview.competition->has_exact_k_sequence &&
        preview.competition->selected_sequence.size() == fixture.bundle.effective_horizon &&
        preview.objective && std::isfinite(*preview.objective) &&
        preview.submitted_q == 0U && preview.dp_solver_count == 0U &&
        preview.baseline_dp_count == 1U && preview.frozen->matrix_revision == 0U,
        "initial C_lower DP or budget accounting is invalid");
    });
  } catch (const std::exception & error) {
    std::cerr << "FAIL after " << passed << " cases: " << error.what() << '\n';
    return 1;
  }
  require(passed == 16U, "not all D-Fix-3.1 bridge cases ran");
  std::cout << "D-Fix-3.1 bridge tests passed: " << passed << "/16\n";
  return 0;
}
