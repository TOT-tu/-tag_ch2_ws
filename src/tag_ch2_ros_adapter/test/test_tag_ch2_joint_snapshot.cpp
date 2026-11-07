#include "tag_ch2_ros_adapter/tag_ch2_joint_snapshot.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

namespace
{
using namespace tag_ch2;
using namespace tag_ch2::ros_adapter;
using BatchMessage = frontier_exploration_ros2::msg::TagCh2FrontierBatch;
constexpr std::int64_t kSecond = 1000000000LL;
constexpr char kRuntimeRevision[] = "9e0f97e59d7f6430b7b4f6de70ec4df13d8a746f";

void require(bool condition, const std::string & message)
{
  if (!condition) {throw std::runtime_error(message);}
}

FrontierBatchAdapterConfig adapter_config()
{
  FrontierBatchAdapterConfig config;
  config.accepted_source_revisions = {kRuntimeRevision};
  return config;
}

nav_msgs::msg::OccupancyGrid occupancy(std::int8_t fill = 0)
{
  nav_msgs::msg::OccupancyGrid message;
  message.header.frame_id = "map";
  message.header.stamp.sec = 10;
  message.info.width = 40;
  message.info.height = 40;
  message.info.resolution = 1.0;
  message.info.origin.orientation.w = 1.0;
  message.data.assign(1600U, fill);
  return message;
}

nav2_msgs::msg::Costmap costmap(std::uint8_t fill = 0)
{
  nav2_msgs::msg::Costmap message;
  message.header.frame_id = "map";
  message.header.stamp.sec = 10;
  message.metadata.size_x = 40;
  message.metadata.size_y = 40;
  message.metadata.resolution = 1.0;
  message.metadata.origin.orientation.w = 1.0;
  message.data.assign(1600U, fill);
  return message;
}

std::shared_ptr<const MapSnapshot> maps(
  MapSnapshotStore & store, std::uint8_t cost_fill = 0)
{
  store.receive_occupancy(occupancy(), 10 * kSecond);
  store.receive_cost(costmap(cost_fill), 10 * kSecond);
  const CaptureResult captured = store.capture(10 * kSecond);
  require(captured.status == SnapshotStatus::VALID, "test map snapshot did not capture");
  return captured.snapshot;
}

BatchMessage batch(std::size_t count = 12U)
{
  BatchMessage message;
  message.header.frame_id = "map";
  message.header.stamp.sec = 10;
  message.schema_version = 2U;
  message.source_revision = kRuntimeRevision;
  message.source_kind = "MAIN_FRONTIER_EXPLORER_POST_SUPPRESSION";
  message.session_id = "frontier-explorer-test-session";
  message.batch_id = 1U;
  message.event_type = BatchMessage::EVENT_NORMAL_SELECTION;
  message.outcome = count == 0U ? BatchMessage::OUTCOME_NO_CANDIDATES :
    BatchMessage::OUTCOME_CANDIDATES_AVAILABLE;
  message.suppression_filter_executed = true;
  message.suppression_enabled = true;
  message.suppression_runtime_active = true;
  message.candidates_before_suppression = static_cast<std::uint32_t>(count + 2U);
  message.candidates_after_suppression = static_cast<std::uint32_t>(count);
  message.map_generation = 7;
  message.decision_map_generation = 8;
  message.costmap_generation = 9;
  message.local_costmap_generation = 10;
  message.robot_map_cell_x = 2;
  message.robot_map_cell_y = 2;
  message.search_min_goal_distance = 0.8;
  message.robot_pose.position.x = 2.5;
  message.robot_pose.position.y = 2.5;
  message.robot_pose.orientation.w = 1.0;
  message.robot_pose_stamp.sec = 10;
  message.robot_pose_source = "tf2 map<-base_footprint";
  message.parameters.schema_version = 1U;
  message.parameters.fingerprint_fnv1a64 = 2957709570153887629ULL;
  message.parameters.global_frame = "map";
  message.parameters.robot_base_frame = "base_footprint";
  for (std::size_t index = 0U; index < count; ++index) {
    frontier_exploration_ros2::msg::TagCh2FrontierCandidate candidate;
    candidate.source_index = static_cast<std::uint32_t>(index);
    candidate.pre_suppression_source_index = static_cast<std::uint32_t>(index + 1U);
    candidate.centroid.x = 5.5 + static_cast<double>(index);
    candidate.centroid.y = 8.5 + static_cast<double>(index % 3U);
    candidate.center_point = candidate.centroid;
    candidate.center_cell_x = static_cast<std::int32_t>(5U + index);
    candidate.center_cell_y = static_cast<std::int32_t>(8U + index % 3U);
    candidate.start_world_point.x = candidate.center_point.x - 0.5;
    candidate.start_world_point.y = candidate.center_point.y;
    candidate.start_cell_x = candidate.center_cell_x - 1;
    candidate.start_cell_y = candidate.center_cell_y;
    candidate.has_goal_point = true;
    candidate.goal_point = candidate.center_point;
    candidate.size = static_cast<std::int32_t>(index + 2U);
    message.candidates.push_back(std::move(candidate));
  }
  return message;
}

StrictMapAssociationEvidence caller_claimed_verified_evidence(const MapSnapshot & snapshot)
{
  StrictMapAssociationEvidence evidence;
  evidence.claimed_status = SourceAssociationStatus::VERIFIED;
  evidence.map_snapshot_id = snapshot.snapshot_id;
  evidence.epoch = snapshot.epoch;
  evidence.occupancy_content_version = snapshot.occupancy->content_version;
  evidence.cost_content_version = snapshot.cost->content_version;
  evidence.evidence = "caller claims exact content binding";
  return evidence;
}

JointSnapshotBuildRequest joint_request(
  std::shared_ptr<const MapSnapshot> frozen_maps,
  std::shared_ptr<const AdaptedFrontierBatch> frozen_batch)
{
  JointSnapshotBuildRequest request;
  request.joint_snapshot_id = 700U;
  request.candidate_pool_snapshot_id = 701U;
  request.maps = std::move(frozen_maps);
  request.batch = std::move(frozen_batch);
  request.required_source_revision = kRuntimeRevision;
  request.max_candidates = 12U;
  request.unified_cost = {1.0, 0.0, 0.0, EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED,
    0.0, 0.0, 1.0e-9};
  request.local_parameter_version = 33U;
  request.risk_configuration = {0.0, 65, {0.4, 0.2, 0.4}};
  return request;
}

std::vector<std::string> split_csv(const std::string & line)
{
  std::vector<std::string> values;
  std::stringstream input(line);
  std::string value;
  while (std::getline(input, value, ',')) {values.push_back(value);}
  return values;
}

void validate_real_evidence_if_configured()
{
#ifdef TAG_CH2_REAL_BATCH_EVIDENCE_CSV
  const std::string path = TAG_CH2_REAL_BATCH_EVIDENCE_CSV;
  if (path.empty()) {
    std::cout << "NOT_VERIFIED real candidate CSV path not configured\n";
    return;
  }
  std::ifstream input(path);
  require(input.good(), "configured B2.2.3-A real evidence CSV cannot be opened");
  std::string line;
  require(static_cast<bool>(std::getline(input, line)), "real evidence CSV is empty");
  const auto header = split_csv(line);
  auto column = [&](const std::string & name) {
      const auto found = std::find(header.begin(), header.end(), name);
      require(found != header.end(), "real evidence CSV lacks column " + name);
      return static_cast<std::size_t>(std::distance(header.begin(), found));
    };
  const auto evidence_col = column("evidence");
  const auto schema_col = column("schema_version");
  const auto revision_col = column("source_revision");
  const auto source_col = column("source_kind");
  const auto session_col = column("session_id");
  const auto batch_col = column("batch_id");
  const auto count_col = column("candidate_count");
  const auto index_col = column("source_index");
  const auto fingerprint_col = column("parameter_fingerprint_fnv1a64");
  std::map<std::pair<std::string, std::string>, std::vector<std::size_t>> indices;
  std::map<std::pair<std::string, std::string>, std::size_t> declared_counts;
  std::size_t rows = 0U;
  while (std::getline(input, line)) {
    if (line.empty()) {continue;}
    const auto values = split_csv(line);
    require(values.size() == header.size(), "real evidence CSV row width differs");
    require(values[evidence_col] == "REAL_ROS_VERIFIED" && values[schema_col] == "2" &&
      values[revision_col] == kRuntimeRevision &&
      values[source_col] == "MAIN_FRONTIER_EXPLORER_POST_SUPPRESSION" &&
      values[fingerprint_col] != "0", "real evidence source contract differs");
    const auto key = std::make_pair(values[session_col], values[batch_col]);
    indices[key].push_back(static_cast<std::size_t>(std::stoull(values[index_col])));
    declared_counts[key] = static_cast<std::size_t>(std::stoull(values[count_col]));
    ++rows;
  }
  require(rows == 27U && indices.size() == 2U,
    "B2.2.3-A evidence no longer contains the audited 27 rows in two batches");
  for (auto & item : indices) {
    std::sort(item.second.begin(), item.second.end());
    std::vector<std::size_t> expected(item.second.size());
    for (std::size_t index = 0U; index < expected.size(); ++index) {expected[index] = index;}
    require(item.second == expected && declared_counts[item.first] == item.second.size(),
      "real evidence batch source_index sequence or declared count differs");
  }
  std::cout << "REAL_ROS_VERIFIED offline candidate evidence rows=27 batches=2; "
    "map content association=NOT_VERIFIED\n";
#else
  std::cout << "NOT_VERIFIED real candidate CSV was not compiled into this test\n";
#endif
}
}  // namespace

int main()
{
  static_assert(!std::is_copy_assignable_v<JointDecisionSnapshot>);
  unsigned cases = 0U;
  auto test = [&](const char * name, const std::function<void()> & function) {
      function();
      ++cases;
      std::cout << "PASS " << name << '\n';
    };
  try {
    test("schema2_formal_adapter_and_deep_copy", []() {
      BatchMessage source = batch(12U);
      const auto result = adapt_frontier_batch(source, adapter_config());
      require(result.status == FrontierBatchAdaptStatus::VALID && result.batch,
        "valid formal batch was rejected");
      require(result.batch->metadata.session_id == source.session_id &&
        result.batch->metadata.batch_id == source.batch_id &&
        result.batch->metadata.source_revision == kRuntimeRevision &&
        result.batch->metadata.parameter_fingerprint == source.parameters.fingerprint_fnv1a64,
        "formal batch provenance was not retained");
      require(result.batch->candidates.size() == 12U &&
        result.batch->candidates[3].source_index == 3U &&
        result.batch->candidates[3].pre_suppression_source_index == 4U &&
        !result.batch->candidates[3].source_id,
        "candidate mapping or no-permanent-id contract differs");
      source.session_id = "mutated";
      source.candidates[3].goal_point.x = 999.0;
      require(result.batch->source_message->session_id == "frontier-explorer-test-session" &&
        result.batch->candidates[3].goal_point->x != 999.0,
        "adapted formal batch aliases the caller message");
    });

    test("invalid_sources_suppression_sequence_and_escape", []() {
      auto source = batch(2U);
      source.source_kind = "DEBUG_PROBE";
      require(adapt_frontier_batch(source, adapter_config()).status ==
        FrontierBatchAdaptStatus::INVALID_SOURCE, "debug source impersonated the formal stream");
      source = batch(2U);
      source.suppression_filter_executed = false;
      require(adapt_frontier_batch(source, adapter_config()).status ==
        FrontierBatchAdaptStatus::INVALID_SUPPRESSION_EVIDENCE,
        "normal batch without suppression evidence was accepted");
      source = batch(2U);
      source.candidates[1].source_index = 3U;
      require(adapt_frontier_batch(source, adapter_config()).status ==
        FrontierBatchAdaptStatus::INVALID_CANDIDATE_SEQUENCE,
        "non-dense source_index sequence was accepted");
      source = batch(2U);
      source.event_type = BatchMessage::EVENT_ESCAPE_SELECTION;
      source.suppression_filter_executed = false;
      auto adapted = adapt_frontier_batch(source, adapter_config());
      require(adapted.status == FrontierBatchAdaptStatus::VALID &&
        adapted.batch->metadata.processing_mode == CandidateProcessingMode::ESCAPE &&
        adapted.batch->metadata.suppression_status == SuppressionFilterStatus::NOT_VERIFIED,
        "escape batch was promoted to confirmed normal filtering");
      MapSnapshotStore map_store;
      FastCorridorWorkspace workspace;
      auto request = joint_request(maps(map_store), adapted.batch);
      require(build_joint_decision_snapshot(request, workspace).status ==
        JointSnapshotBuildStatus::ESCAPE_MODE_REJECTED,
        "escape batch entered the normal joint candidate pool");
    });

    test("batch_store_rejects_nonincreasing_identity", []() {
      FrontierBatchStore store(adapter_config());
      auto first = batch(1U);
      require(store.receive(first).status == FrontierBatchAdaptStatus::VALID,
        "first batch receive failed");
      first.candidates[0].goal_point.x = 30.0;
      require(store.receive(first).status == FrontierBatchAdaptStatus::INVALID_IDENTITY &&
        store.latest()->candidates[0].goal_point->x != 30.0 && store.receive_count() == 2U,
        "duplicate batch replaced the current immutable batch");
      first.session_id = "new-session";
      require(store.receive(first).status == FrontierBatchAdaptStatus::VALID,
        "new session did not start an independent batch sequence");
    });

    test("joint_snapshot_m_squared_unverified_and_immutable", []() {
      MapSnapshotStore map_store;
      auto frozen_maps = maps(map_store);
      auto source = batch(12U);
      auto adapted = adapt_frontier_batch(source, adapter_config()).batch;
      FastCorridorWorkspace workspace;
      auto request = joint_request(frozen_maps, adapted);
      const auto result = build_joint_decision_snapshot(request, workspace);
      require(result.status == JointSnapshotBuildStatus::VALID_MAP_ASSOCIATION_NOT_VERIFIED &&
        result.snapshot && result.snapshot->candidate_pool()->candidates().size() == 12U &&
        result.snapshot->candidate_pool()->relations().size() == 144U &&
        result.snapshot->relation_risks().size() == 144U,
        "unverified joint snapshot or m^2 relation graph differs");
      for (const auto & risk : result.snapshot->relation_risks()) {
        require(risk.status == JointRelationRiskStatus::MAP_ASSOCIATION_NOT_VERIFIED &&
          risk.features.status == RiskFeatureStatus::VALID &&
          risk.features.risk_score == 0.0 &&
          !risk.decision_risk_score,
          "unverified content association became a decision-usable zero/nonzero risk");
        require(risk.relation.source_position.x ==
          result.snapshot->candidate_pool()->relations()[&risk -
          result.snapshot->relation_risks().data()].source_position.x,
          "risk endpoint differs from its frozen access relation");
      }
      auto updated = occupancy();
      updated.data[0] = 100;
      map_store.receive_occupancy(updated, 10 * kSecond);
      source.candidates[0].goal_point.x = 35.0;
      require(result.snapshot->maps()->occupancy->grid->value(0) == 0 &&
        result.snapshot->batch()->candidates[0].goal_point->x != 35.0,
        "later map/message mutation changed an old joint snapshot");
    });

    test("forged_verified_claim_on_unrelated_snapshot_is_rejected", []() {
      MapSnapshotStore candidate_context_store;
      const auto candidate_context_maps = maps(candidate_context_store);
      auto source = batch(2U);
      source.map_generation = 100;
      auto adapted = adapt_frontier_batch(source, adapter_config()).batch;

      MapSnapshotStore unrelated_store;
      auto unrelated_occupancy = occupancy();
      unrelated_occupancy.data[0] = 100;
      unrelated_store.receive_occupancy(unrelated_occupancy, 10 * kSecond);
      unrelated_store.receive_cost(costmap(), 10 * kSecond);
      auto unrelated_maps = unrelated_store.capture(10 * kSecond).snapshot;
      require(unrelated_maps &&
        candidate_context_maps->occupancy->grid != unrelated_maps->occupancy->grid &&
        candidate_context_maps->occupancy->grid->value(0) !=
        unrelated_maps->occupancy->grid->value(0) &&
        candidate_context_maps->snapshot_id == unrelated_maps->snapshot_id &&
        candidate_context_maps->occupancy->content_version ==
        unrelated_maps->occupancy->content_version,
        "test setup did not create different maps with colliding local version numbers");
      FastCorridorWorkspace workspace;
      auto request = joint_request(unrelated_maps, adapted);
      request.map_evidence = caller_claimed_verified_evidence(*unrelated_maps);
      const auto result = build_joint_decision_snapshot(request, workspace);
      require(result.status ==
        JointSnapshotBuildStatus::STRICT_MAP_ASSOCIATION_VERIFICATION_UNAVAILABLE &&
        !result.snapshot,
        "caller forged strict verification for an unrelated map snapshot");
    });

    test("matching_versions_do_not_prove_strict_source", []() {
      MapSnapshotStore map_store;
      auto frozen_maps = maps(map_store);
      auto adapted = adapt_frontier_batch(batch(2U), adapter_config()).batch;
      FastCorridorWorkspace workspace;
      auto request = joint_request(frozen_maps, adapted);
      request.map_evidence = caller_claimed_verified_evidence(*frozen_maps);
      const auto result = build_joint_decision_snapshot(request, workspace);
      require(result.status ==
        JointSnapshotBuildStatus::STRICT_MAP_ASSOCIATION_VERIFICATION_UNAVAILABLE &&
        !result.snapshot,
        "matching caller fields were promoted to strict source verification");
    });

    test("association_conflicts_and_existing_risk_states", []() {
      MapSnapshotStore map_store;
      auto frozen_maps = maps(map_store);
      auto adapted = adapt_frontier_batch(batch(2U), adapter_config()).batch;
      FastCorridorWorkspace workspace;
      auto request = joint_request(frozen_maps, adapted);
      auto evidence = caller_claimed_verified_evidence(*frozen_maps);
      evidence.map_snapshot_id = frozen_maps->snapshot_id + 1U;
      request.map_evidence = evidence;
      require(build_joint_decision_snapshot(request, workspace).status ==
        JointSnapshotBuildStatus::MAP_ASSOCIATION_CONFLICT,
        "known snapshot-id conflict was silently downgraded");
      evidence = caller_claimed_verified_evidence(*frozen_maps);
      evidence.epoch = frozen_maps->epoch + 1U;
      request.map_evidence = evidence;
      require(build_joint_decision_snapshot(request, workspace).status ==
        JointSnapshotBuildStatus::MAP_ASSOCIATION_CONFLICT,
        "known epoch conflict was silently downgraded");
      evidence = caller_claimed_verified_evidence(*frozen_maps);
      evidence.occupancy_content_version = frozen_maps->occupancy->content_version + 1U;
      request.map_evidence = evidence;
      require(build_joint_decision_snapshot(request, workspace).status ==
        JointSnapshotBuildStatus::MAP_ASSOCIATION_CONFLICT,
        "known occupancy-version conflict was silently downgraded");
      evidence = caller_claimed_verified_evidence(*frozen_maps);
      evidence.cost_content_version = frozen_maps->cost->content_version + 1U;
      request.map_evidence = evidence;
      require(build_joint_decision_snapshot(request, workspace).status ==
        JointSnapshotBuildStatus::MAP_ASSOCIATION_CONFLICT,
        "known cost-version conflict was silently downgraded");
      request = joint_request(frozen_maps, adapted);
      auto mismatched_frame = batch(2U);
      mismatched_frame.header.frame_id = "odom";
      auto mismatched_batch = adapt_frontier_batch(mismatched_frame, adapter_config()).batch;
      request.batch = mismatched_batch;
      require(build_joint_decision_snapshot(request, workspace).status ==
        JointSnapshotBuildStatus::MAP_ASSOCIATION_CONFLICT,
        "known frame conflict was silently downgraded");
      request.map_evidence = {};
      request.batch = adapted;
      request.required_source_revision = "0000000000000000000000000000000000000000";
      require(build_joint_decision_snapshot(request, workspace).status ==
        JointSnapshotBuildStatus::SOURCE_REVISION_CONFLICT,
        "known source revision conflict was accepted");
      request = joint_request(frozen_maps, adapted);
      auto stale_source = batch(2U);
      stale_source.header.stamp.sec = 1;
      stale_source.robot_pose_stamp.sec = 1;
      request.batch = adapt_frontier_batch(stale_source, adapter_config()).batch;
      require(build_joint_decision_snapshot(request, workspace).status ==
        JointSnapshotBuildStatus::TEMPORAL_MISMATCH,
        "known candidate-map timestamp mismatch was accepted");

      MapSnapshotStore no_cost_store;
      auto no_cost_maps = maps(no_cost_store, 255U);
      request = joint_request(no_cost_maps, adapted);
      auto result = build_joint_decision_snapshot(request, workspace);
      require(result.status == JointSnapshotBuildStatus::VALID_MAP_ASSOCIATION_NOT_VERIFIED,
        "no-valid-cost is a relation state, not a snapshot construction failure");
      require(std::all_of(result.snapshot->relation_risks().begin(),
        result.snapshot->relation_risks().end(), [](const JointRelationRisk & risk) {
          return risk.status == JointRelationRiskStatus::NO_VALID_COST &&
                 !risk.decision_risk_score && !risk.features.risk_score;
        }), "missing navigation costs were converted to zero risk");

      request = joint_request(frozen_maps, adapted);
      request.risk_configuration.corridor_half_width = 100.0;
      result = build_joint_decision_snapshot(request, workspace);
      require(result.status == JointSnapshotBuildStatus::VALID_MAP_ASSOCIATION_NOT_VERIFIED &&
        std::all_of(result.snapshot->relation_risks().begin(),
        result.snapshot->relation_risks().end(), [](const JointRelationRisk & risk) {
          return risk.status == JointRelationRiskStatus::TRUNCATED &&
                 !risk.decision_risk_score && !risk.features.risk_score;
        }), "truncated corridor risk did not propagate as missing");
    });

    test("joint_snapshot_full_currency_checks", []() {
      MapSnapshotStore map_store;
      auto frozen_maps = maps(map_store);
      auto adapted = adapt_frontier_batch(batch(2U), adapter_config()).batch;
      FastCorridorWorkspace workspace;
      auto request = joint_request(frozen_maps, adapted);
      auto snapshot = build_joint_decision_snapshot(request, workspace).snapshot;
      require(check_joint_snapshot_currency(
          *snapshot, map_store, adapted->metadata, request.local_parameter_version).status ==
        JointSnapshotCurrencyStatus::CURRENT, "fresh joint snapshot is not current");
      auto changed_batch = adapted->metadata;
      changed_batch.batch_id += 1U;
      require(check_joint_snapshot_currency(
          *snapshot, map_store, changed_batch, request.local_parameter_version).status ==
        JointSnapshotCurrencyStatus::CANDIDATE_BATCH_CHANGED,
        "candidate batch change was not detected");
      changed_batch = adapted->metadata;
      changed_batch.source_version.map_generation =
        *changed_batch.source_version.map_generation + 1U;
      require(check_joint_snapshot_currency(
          *snapshot, map_store, changed_batch, request.local_parameter_version).status ==
        JointSnapshotCurrencyStatus::CANDIDATE_SOURCE_VERSION_CHANGED,
        "candidate generation change was not detected");
      changed_batch = adapted->metadata;
      changed_batch.parameter_fingerprint += 1U;
      require(check_joint_snapshot_currency(
          *snapshot, map_store, changed_batch, request.local_parameter_version).status ==
        JointSnapshotCurrencyStatus::EXPLORER_PARAMETERS_CHANGED,
        "explorer parameter fingerprint change was not detected");
      require(check_joint_snapshot_currency(
          *snapshot, map_store, adapted->metadata, request.local_parameter_version + 1U).status ==
        JointSnapshotCurrencyStatus::LOCAL_PARAMETERS_CHANGED,
        "local parameter change was not detected");
      auto changed_map = occupancy();
      changed_map.data[0] = 100;
      map_store.receive_occupancy(changed_map, 10 * kSecond);
      require(map_store.is_current_epoch(*frozen_maps) &&
        check_joint_snapshot_currency(
          *snapshot, map_store, adapted->metadata, request.local_parameter_version).status ==
        JointSnapshotCurrencyStatus::OCCUPANCY_CONTENT_CHANGED,
        "is_current_epoch incorrectly passed the complete joint validity check");

      MapSnapshotStore changed_cost_store;
      auto changed_cost_maps = maps(changed_cost_store);
      request = joint_request(changed_cost_maps, adapted);
      snapshot = build_joint_decision_snapshot(request, workspace).snapshot;
      auto changed_cost = costmap();
      changed_cost.data[0] = 254U;
      changed_cost_store.receive_cost(changed_cost, 10 * kSecond);
      require(check_joint_snapshot_currency(
          *snapshot, changed_cost_store, adapted->metadata,
          request.local_parameter_version).status ==
        JointSnapshotCurrencyStatus::COST_CONTENT_CHANGED,
        "cost content version change was not detected");

      MapSnapshotStore reset_store;
      auto reset_maps = maps(reset_store);
      request = joint_request(reset_maps, adapted);
      snapshot = build_joint_decision_snapshot(request, workspace).snapshot;
      reset_store.notify_time_reset();
      require(check_joint_snapshot_currency(
          *snapshot, reset_store, adapted->metadata, request.local_parameter_version).status ==
        JointSnapshotCurrencyStatus::MAP_EPOCH_CHANGED,
        "epoch change was not detected");
    });

    test("offline_27_row_real_candidate_evidence", []() {
      validate_real_evidence_if_configured();
    });

    std::cout << "B2.2.3-B joint snapshot cases passed: " << cases << '\n';
    return 0;
  } catch (const std::exception & error) {
    std::cerr << "B2.2.3-B failure after " << cases << " cases: " << error.what() << '\n';
    return 1;
  }
}
