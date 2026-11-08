#include "tag_ch2_ros_adapter/tag_ch2_planner_query_contract.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_nav2_planner_adapter.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>

namespace
{
using namespace tag_ch2;
using namespace tag_ch2::ros_adapter;
using Message = frontier_exploration_ros2::msg::TagCh2FrontierBatch;
constexpr std::int64_t kSecond = 1000000000LL;
constexpr char kRevision[] = "43c2d60b926190d615670d38f7d765124f42b037";

void require(bool condition, const std::string & message)
{
  if (!condition) {throw std::runtime_error(message);}
}

void close(double actual, double expected, const std::string & message)
{
  require(std::abs(actual - expected) < 1.0e-10, message);
}

nav_msgs::msg::OccupancyGrid occupancy(std::int8_t changed = 0)
{
  nav_msgs::msg::OccupancyGrid value;
  value.header.frame_id = "map"; value.header.stamp.sec = 10;
  value.info.width = 30; value.info.height = 30; value.info.resolution = 1.0;
  value.info.origin.orientation.w = 1.0; value.data.assign(900U, 0);
  value.data[0] = changed;
  return value;
}

nav2_msgs::msg::Costmap cost()
{
  nav2_msgs::msg::Costmap value;
  value.header.frame_id = "map"; value.header.stamp.sec = 10;
  value.metadata.size_x = 30; value.metadata.size_y = 30; value.metadata.resolution = 1.0;
  value.metadata.origin.orientation.w = 1.0; value.data.assign(900U, 0);
  return value;
}

Message batch(std::uint64_t id, bool coincident = false)
{
  Message value;
  value.header.frame_id = "map"; value.header.stamp.sec = 10;
  value.schema_version = 2U; value.source_revision = kRevision;
  value.source_kind = "MAIN_FRONTIER_EXPLORER_POST_SUPPRESSION";
  value.session_id = "planner-contract-session"; value.batch_id = id;
  value.event_type = Message::EVENT_NORMAL_SELECTION;
  value.outcome = Message::OUTCOME_CANDIDATES_AVAILABLE;
  value.suppression_filter_executed = true; value.suppression_enabled = true;
  value.suppression_runtime_active = true; value.candidates_before_suppression = 3;
  value.candidates_after_suppression = 3; value.map_generation = 1;
  value.decision_map_generation = 2; value.costmap_generation = 3; value.local_costmap_generation = 4;
  value.robot_pose.position.x = 2.5; value.robot_pose.position.y = 2.5;
  value.robot_pose.orientation.z = std::sin(0.6 / 2.0);
  value.robot_pose.orientation.w = std::cos(0.6 / 2.0);
  value.robot_pose_stamp.sec = 10; value.robot_pose_source = "test";
  value.parameters.schema_version = 1; value.parameters.global_frame = "map";
  value.parameters.robot_base_frame = "base_footprint";
  value.parameters.fingerprint_fnv1a64 = formal_candidate_parameter_fingerprint(value.parameters);
  for (std::size_t index = 0; index < 3; ++index) {
    frontier_exploration_ros2::msg::TagCh2FrontierCandidate candidate;
    candidate.source_index = index; candidate.pre_suppression_source_index = index;
    candidate.centroid.x = 5.5 + static_cast<double>(index) * 2.0;
    candidate.centroid.y = index == 2U && coincident ? 5.5 : 5.5;
    if (index == 2U && coincident) {candidate.centroid.x = 7.5; candidate.centroid.y = 5.5;}
    if (index == 0U && coincident) {candidate.centroid.x = 2.5; candidate.centroid.y = 2.5;}
    candidate.center_point = candidate.centroid; candidate.has_goal_point = true;
    candidate.goal_point = candidate.centroid; candidate.size = static_cast<std::int32_t>(4U + index);
    value.candidates.push_back(candidate);
  }
  return value;
}

std::shared_ptr<const JointDecisionSnapshot> snapshot(
  std::uint64_t id = 1U, std::int8_t changed = 0, bool coincident = false)
{
  MapSnapshotStore store;
  store.receive_occupancy(occupancy(changed), 10 * kSecond);
  store.receive_cost(cost(), 10 * kSecond);
  auto maps = store.capture(10 * kSecond).snapshot;
  FrontierBatchAdapterConfig config; config.accepted_source_revisions = {kRevision};
  auto adapted = adapt_frontier_batch(batch(id, coincident), config).batch;
  JointSnapshotBuildRequest request;
  request.joint_snapshot_id = 100U + id; request.candidate_pool_snapshot_id = 200U + id;
  request.maps = maps; request.batch = adapted; request.required_source_revision = kRevision;
  request.max_candidates = 3U;
  request.unified_cost = {2.0, 1.0, 1.0, EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED, 0.0, 0.0, 1e-9};
  request.local_parameter_version = 9U; request.risk_configuration = {0.0, 65, {0.4, 0.2, 0.4}};
  FastCorridorWorkspace workspace;
  const auto result = build_joint_decision_snapshot(request, workspace);
  require(result.status == JointSnapshotBuildStatus::VALID_MAP_ASSOCIATION_NOT_VERIFIED,
    "test joint snapshot must be valid but unverified");
  return result.snapshot;
}

PlannerQueryRequest request_for(const std::shared_ptr<const JointDecisionSnapshot> & value,
  std::size_t source, std::size_t target)
{
  const auto build = build_planner_query_request(value, source, target);
  require(build.status == PlannerQueryStatus::SUCCESS && build.request, "request build failed");
  return *build.request;
}

void test_endpoints_and_yaw()
{
  const auto frozen = snapshot();
  const auto e0j = request_for(frozen, 0U, 1U);
  close(e0j.start.position.x, frozen->candidate_pool()->robot_pose().position.x, "e0j start x");
  close(e0j.start.yaw, frozen->candidate_pool()->robot_pose().yaw, "e0j robot start yaw");
  const double e0j_heading = std::atan2(e0j.goal.position.y - e0j.start.position.y,
    e0j.goal.position.x - e0j.start.position.x);
  close(e0j.goal.yaw, e0j_heading, "e0j goal heading");
  const auto eij = request_for(frozen, 1U, 2U);
  close(eij.start.yaw, eij.goal.yaw, "frontier-to-frontier yaws agree");
  const auto reverse = request_for(frozen, 2U, 1U);
  require(eij.identity.source_node_id != reverse.identity.source_node_id &&
    eij.start.yaw != reverse.start.yaw, "reverse relation reuses forward identity or heading");
  require(!build_planner_query_request(frozen, 1U, 1U).request, "self relation accepted");
  require(!build_planner_query_request(frozen, 0U, 99U).request, "unknown relation accepted");
  const auto coincident = snapshot(3U, 0, true);
  const auto & overlap_relations = coincident->candidate_pool()->relations();
  const auto e0same_relation = std::find_if(overlap_relations.begin(), overlap_relations.end(),
    [](const DirectedAccessRelation & relation) {
      return relation.source_node_id == 0U &&
        relation.source_position.x == relation.target_position.x &&
        relation.source_position.y == relation.target_position.y;
    });
  require(e0same_relation != overlap_relations.end(), "missing coincident e0j relation");
  const auto e0same = request_for(coincident, e0same_relation->source_node_id,
    e0same_relation->target_node_id);
  close(e0same.start.yaw, coincident->candidate_pool()->robot_pose().yaw,
    "coincident e0j start yaw");
  close(e0same.goal.yaw, coincident->candidate_pool()->robot_pose().yaw,
    "coincident e0j goal yaw");
  const auto eijsame_relation = std::find_if(overlap_relations.begin(), overlap_relations.end(),
    [](const DirectedAccessRelation & relation) {
      return relation.source_node_id > 0U && relation.target_node_id > 0U &&
        relation.source_position.x == relation.target_position.x &&
        relation.source_position.y == relation.target_position.y;
    });
  require(eijsame_relation != overlap_relations.end(), "missing coincident eij relation");
  const auto eijsame = request_for(coincident, eijsame_relation->source_node_id,
    eijsame_relation->target_node_id);
  close(eijsame.start.yaw, 0.0, "coincident eij start yaw");
  close(eijsame.goal.yaw, 0.0, "coincident eij goal yaw");
  PlannerExecutionResult one_point;
  one_point.status = PlannerExecutionStatus::SUCCESS;
  one_point.path_frame_id = "map";
  one_point.path = {e0same.start.position};
  require(adapt_planner_execution_result(e0same, one_point).status == PlannerQueryStatus::SUCCESS,
    "consistent single-point coincident path rejected");
}

void test_unified_cost_and_success()
{
  const auto request = request_for(snapshot(), 0U, 1U);
  PlannerExecutionResult planner;
  planner.status = PlannerExecutionStatus::SUCCESS; planner.path_frame_id = "map";
  planner.path = {{2.6, 2.5}, {4.0, 6.5}, {5.4, 5.5}}; planner.planner_error_code = 0;
  planner.elapsed_seconds = 0.2;
  const auto result = adapt_planner_execution_result(request, planner);
  require(result.status == PlannerQueryStatus::SUCCESS && result.unified_cost && result.refined_cost,
    "valid detour did not produce refined cost");
  const double raw = std::hypot(1.4, 4.0) + std::hypot(1.4, -1.0);
  close(*result.path_polyline_length, raw, "polyline length");
  const double compensated = 0.1 + raw + 0.1;
  close(result.unified_cost->refined_length, compensated, "endpoint-adjusted length");
  const double gain = request.target_information_gain;
  close(*result.refined_cost, 2.0 * (compensated - 1.0) / gain, "target gain refined cost");
  require(result.unified_cost->lower_bound_verified && *result.heuristic_cost <= *result.refined_cost + 1e-9,
    "lower-bound contract failed");
}

void test_failures()
{
  const auto request = request_for(snapshot(), 0U, 1U);
  auto tampered = request;
  tampered.goal.position.x += 1.0;
  PlannerExecutionResult nominal;
  nominal.status = PlannerExecutionStatus::SUCCESS;
  nominal.path_frame_id = "map";
  nominal.path = {{2.5, 2.5}, {5.5, 5.5}};
  require(adapt_planner_execution_result(tampered, nominal).status == PlannerQueryStatus::INVALID_REQUEST,
    "mutated frozen request endpoint accepted");
  tampered = request;
  tampered.target_information_gain += 1.0;
  require(adapt_planner_execution_result(tampered, nominal).status == PlannerQueryStatus::INVALID_REQUEST,
    "mutated frozen target gain accepted");
  for (const auto status : {PlannerExecutionStatus::NO_VALID_PATH, PlannerExecutionStatus::TIMEOUT,
      PlannerExecutionStatus::SERVER_UNAVAILABLE, PlannerExecutionStatus::PLANNER_FAILURE,
      PlannerExecutionStatus::CANCELED})
  {
    PlannerExecutionResult planner; planner.status = status;
    const auto result = adapt_planner_execution_result(request, planner);
    require(result.status != PlannerQueryStatus::SUCCESS && !result.refined_cost,
      "failure result supplied refined cost");
  }
  PlannerExecutionResult invalid; invalid.status = PlannerExecutionStatus::SUCCESS; invalid.path_frame_id = "map";
  require(adapt_planner_execution_result(request, invalid).status == PlannerQueryStatus::INVALID_RESULT,
    "empty successful path accepted");
  invalid.path = {{request.start.position.x, request.start.position.y}};
  require(adapt_planner_execution_result(request, invalid).status == PlannerQueryStatus::INVALID_RESULT,
    "single noncoincident path point accepted");
  invalid.path = {{NAN, 0.0}, {1.0, 1.0}};
  require(adapt_planner_execution_result(request, invalid).status == PlannerQueryStatus::INVALID_RESULT,
    "non-finite path accepted");
  invalid.path = {{2.5, 2.5}, {5.5, 5.5}}; invalid.path_frame_id = "odom";
  require(adapt_planner_execution_result(request, invalid).status == PlannerQueryStatus::INVALID_RESULT,
    "wrong path frame accepted");
}

void test_frozen_identity()
{
  const auto old_snapshot = snapshot(1U, 0); const auto old_request = request_for(old_snapshot, 0U, 1U);
  const auto new_snapshot = snapshot(2U, 1); const auto new_request = request_for(new_snapshot, 0U, 1U);
  require(old_request.identity.joint_snapshot_id != new_request.identity.joint_snapshot_id &&
    old_request.identity.candidate_batch_id != new_request.identity.candidate_batch_id,
    "different frozen batches share request identity");
  close(old_request.start.position.x, 2.5, "old frozen position mutated");
  require(old_request.snapshot.get() == old_snapshot.get(), "request lost immutable snapshot reference");
}

void test_nav2_mapping()
{
  nav_msgs::msg::Path path; path.header.frame_id = "map"; path.poses.resize(2U);
  path.poses[0].pose.position.x = 2.5; path.poses[0].pose.position.y = 2.5;
  path.poses[1].pose.position.x = 5.5; path.poses[1].pose.position.y = 5.5;
  require(adapt_nav2_action_result(Nav2ActionTerminal::SUCCEEDED, 0U, path, "ok", 0.01).status ==
    PlannerExecutionStatus::SUCCESS, "Nav2 success mapping");
  for (const auto code : {203U, 204U, 205U, 206U}) {
    require(adapt_nav2_action_result(Nav2ActionTerminal::ABORTED, code, std::nullopt, "endpoint", {}).status ==
      PlannerExecutionStatus::INVALID_ENDPOINT, "Nav2 endpoint mapping");
  }
  require(adapt_nav2_action_result(Nav2ActionTerminal::ABORTED, 208U, std::nullopt, "none", {}).status ==
    PlannerExecutionStatus::NO_VALID_PATH, "Nav2 no-path mapping");
  require(adapt_nav2_action_result(Nav2ActionTerminal::ABORTED, 207U, std::nullopt, "timeout", {}).status ==
    PlannerExecutionStatus::TIMEOUT, "Nav2 timeout mapping");
  require(adapt_nav2_action_result(Nav2ActionTerminal::ABORTED, std::nullopt, std::nullopt, "abort", {}).status ==
    PlannerExecutionStatus::PLANNER_FAILURE, "aborted must not mean no path");
  require(adapt_nav2_action_result(Nav2ActionTerminal::REJECTED, std::nullopt, std::nullopt, "reject", {}).status ==
    PlannerExecutionStatus::PLANNER_FAILURE, "rejection mapping");
}
}  // namespace

int main()
{
  try {
    test_endpoints_and_yaw(); test_unified_cost_and_success(); test_failures(); test_frozen_identity(); test_nav2_mapping();
    std::cout << "planner query contract tests passed\n";
    return 0;
  } catch (const std::exception & error) {
    std::cerr << "planner query contract test failure: " << error.what() << '\n';
    return 1;
  }
}
