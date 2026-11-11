#include "tag_ch2_ros_adapter/tag_ch2_planner_query_contract.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace tag_ch2::ros_adapter
{
namespace
{
bool finite(const Point2d & point)
{
  return std::isfinite(point.x) && std::isfinite(point.y);
}

bool finite_pose(const PlannerPose & pose)
{
  return finite(pose.position) && std::isfinite(pose.yaw) && !pose.frame_id.empty();
}

double heading(const Point2d & start, const Point2d & goal)
{
  return std::atan2(goal.y - start.y, goal.x - start.x);
}

PlannerQueryResult base_result(const PlannerQueryRequest & request,
  const PlannerExecutionResult & execution)
{
  PlannerQueryResult result;
  result.identity = request.identity;
  result.requested_start = request.start;
  result.requested_goal = request.goal;
  result.planner_error_code = execution.planner_error_code;
  result.planner_message = execution.planner_message;
  result.elapsed_seconds = execution.elapsed_seconds;
  result.nav2_planning_seconds = execution.nav2_planning_seconds;
  return result;
}

PlannerQueryStatus transport_status(PlannerExecutionStatus status)
{
  switch (status) {
    case PlannerExecutionStatus::INVALID_ENDPOINT: return PlannerQueryStatus::INVALID_ENDPOINT;
    case PlannerExecutionStatus::NO_VALID_PATH: return PlannerQueryStatus::NO_VALID_PATH;
    case PlannerExecutionStatus::TIMEOUT: return PlannerQueryStatus::TIMEOUT;
    case PlannerExecutionStatus::SERVER_UNAVAILABLE: return PlannerQueryStatus::SERVER_UNAVAILABLE;
    case PlannerExecutionStatus::PLANNER_FAILURE: return PlannerQueryStatus::PLANNER_FAILURE;
    case PlannerExecutionStatus::CANCELED: return PlannerQueryStatus::CANCELED;
    case PlannerExecutionStatus::SUCCESS: break;
  }
  throw std::logic_error("success has no transport failure status");
}

bool same_point(const Point2d & left, const Point2d & right)
{
  return left.x == right.x && left.y == right.y;
}

bool request_matches_frozen_snapshot(const PlannerQueryRequest & request)
{
  if (!request.snapshot || !request.snapshot->maps() || !request.snapshot->candidate_pool() ||
    request.identity.joint_snapshot_id != request.snapshot->snapshot_id() ||
    request.identity.candidate_pool_snapshot_id != request.snapshot->candidate_pool()->snapshot_id() ||
    request.identity.map_snapshot_id != request.snapshot->maps()->snapshot_id ||
    request.identity.map_epoch != request.snapshot->maps()->epoch ||
    request.identity.occupancy_content_version != request.snapshot->maps()->occupancy->content_version ||
    request.identity.cost_content_version != request.snapshot->maps()->cost->content_version ||
    request.identity.candidate_session_id != request.snapshot->batch()->metadata.session_id ||
    request.identity.candidate_batch_id != request.snapshot->batch()->metadata.batch_id ||
    request.identity.source_revision != request.snapshot->batch()->metadata.source_revision ||
    request.identity.parameter_fingerprint != request.snapshot->batch()->metadata.parameter_fingerprint ||
    request.identity.local_parameter_version != request.snapshot->local_parameter_version() ||
    request.action_name.empty() || request.planner_id.empty())
  {
    return false;
  }
  const auto & pool = *request.snapshot->candidate_pool();
  const auto relation = std::find_if(pool.relations().begin(), pool.relations().end(),
    [&request](const DirectedAccessRelation & value) {
      return value.source_node_id == request.identity.source_node_id &&
        value.target_node_id == request.identity.target_node_id;
    });
  if (relation == pool.relations().end() || request.identity.source_node_id == request.identity.target_node_id ||
    request.identity.target_node_id == 0U || request.relation.source_node_id != relation->source_node_id ||
    request.relation.target_node_id != relation->target_node_id ||
    !same_point(request.relation.source_position, relation->source_position) ||
    !same_point(request.relation.target_position, relation->target_position) ||
    !same_point(request.start.position, relation->source_position) ||
    !same_point(request.goal.position, relation->target_position) || request.start.frame_id != pool.map_frame_id() ||
    request.goal.frame_id != pool.map_frame_id())
  {
    return false;
  }
  const bool same_position = same_point(relation->source_position, relation->target_position);
  const double direction = same_position ? 0.0 : heading(relation->source_position, relation->target_position);
  const double expected_start_yaw = relation->source_node_id == 0U ? pool.robot_pose().yaw :
    (same_position ? 0.0 : direction);
  const double expected_goal_yaw = same_position ?
    (relation->source_node_id == 0U ? pool.robot_pose().yaw : 0.0) : direction;
  const auto target = std::find_if(pool.candidates().begin(), pool.candidates().end(),
    [&relation](const CandidatePoolEntry & value) {
      return value.candidate_id == relation->target_candidate.candidate_id;
    });
  if (target == pool.candidates().end() || target->candidate.source.frontier_size < 0) {
    return false;
  }
  const double expected_gain = static_cast<double>(target->candidate.source.frontier_size);
  const double expected_heuristic = transform_path_length(
    euclidean_distance(relation->source_position, relation->target_position), expected_gain,
    request.snapshot->unified_cost());
  return request.start.yaw == expected_start_yaw && request.goal.yaw == expected_goal_yaw &&
         request.target_information_gain == expected_gain && request.heuristic_cost == expected_heuristic;
}
}  // namespace

PlannerQueryBuildResult build_planner_query_request(
  std::shared_ptr<const JointDecisionSnapshot> snapshot,
  std::size_t source_node_id, std::size_t target_node_id,
  std::string action_name, std::string planner_id, bool use_start)
{
  if (!snapshot || !snapshot->maps() || !snapshot->candidate_pool() || source_node_id == target_node_id ||
    target_node_id == 0U || action_name.empty() || planner_id.empty() ||
    snapshot->unified_cost().endpoint_policy != EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED)
  {
    return {PlannerQueryStatus::INVALID_REQUEST, std::nullopt,
      "snapshot and non-self frontier-target relation are required"};
  }
  const auto & relations = snapshot->candidate_pool()->relations();
  const auto relation = std::find_if(relations.begin(), relations.end(),
    [source_node_id, target_node_id](const DirectedAccessRelation & value) {
      return value.source_node_id == source_node_id && value.target_node_id == target_node_id;
    });
  if (relation == relations.end()) {
    return {PlannerQueryStatus::INVALID_REQUEST, std::nullopt,
      "requested node pair is not a frozen directed access relation"};
  }
  const auto & pool = *snapshot->candidate_pool();
  const auto entry = std::find_if(pool.candidates().begin(), pool.candidates().end(),
    [&relation](const CandidatePoolEntry & value) {
      return value.candidate_id == relation->target_candidate.candidate_id;
    });
  if (entry == pool.candidates().end() || entry->candidate.source.frontier_size < 0) {
    return {PlannerQueryStatus::INVALID_ENDPOINT, std::nullopt,
      "frozen target candidate is absent or has invalid information gain"};
  }
  const Point2d start = relation->source_position;
  const Point2d goal = relation->target_position;
  const auto & robot = pool.robot_pose();
  if (!finite(start) || !finite(goal) || !finite(robot.position) || !std::isfinite(robot.yaw) ||
    pool.map_frame_id().empty() || relation->candidate_pool_snapshot_id != pool.snapshot_id() ||
    relation->parameter_version != pool.parameter_version())
  {
    return {PlannerQueryStatus::INVALID_ENDPOINT, std::nullopt,
      "frozen relation endpoints, robot pose, frame, or identity are invalid"};
  }
  const bool same_position = start.x == goal.x && start.y == goal.y;
  const double direction = same_position ? 0.0 : heading(start, goal);
  const double start_yaw = source_node_id == 0U ? robot.yaw : (same_position ? 0.0 : direction);
  PlannerPose request_start{start, start_yaw, pool.map_frame_id()};
  PlannerPose request_goal{goal, same_position ? (source_node_id == 0U ? robot.yaw : 0.0) : direction,
    pool.map_frame_id()};
  if (!finite_pose(request_start) || !finite_pose(request_goal)) {
    return {PlannerQueryStatus::INVALID_ENDPOINT, std::nullopt, "request pose is non-finite"};
  }
  const double gain = static_cast<double>(entry->candidate.source.frontier_size);
  PlannerQueryRequest request;
  request.snapshot = std::move(snapshot);
  request.relation = *relation;
  request.identity = {request.snapshot->snapshot_id(), pool.snapshot_id(), request.snapshot->maps()->snapshot_id,
    request.snapshot->maps()->epoch, request.snapshot->maps()->occupancy->content_version,
    request.snapshot->maps()->cost->content_version, request.snapshot->batch()->metadata.session_id,
    request.snapshot->batch()->metadata.batch_id, request.snapshot->batch()->metadata.source_revision,
    request.snapshot->batch()->metadata.parameter_fingerprint, request.snapshot->local_parameter_version(),
    source_node_id, target_node_id};
  request.start = std::move(request_start);
  request.goal = std::move(request_goal);
  request.action_name = std::move(action_name);
  request.planner_id = std::move(planner_id);
  request.use_start = use_start;
  request.target_information_gain = gain;
  request.heuristic_cost = transform_path_length(
    euclidean_distance(start, goal), gain, request.snapshot->unified_cost());
  if (!std::isfinite(request.heuristic_cost)) {
    return {PlannerQueryStatus::INVALID_REQUEST, std::nullopt,
      "frozen unified-cost configuration cannot produce a finite heuristic cost"};
  }
  return {PlannerQueryStatus::SUCCESS, std::move(request), "frozen planner request constructed"};
}

PlannerQueryResult adapt_planner_execution_result(
  const PlannerQueryRequest & request, const PlannerExecutionResult & execution)
{
  PlannerQueryResult output = base_result(request, execution);
  if (!finite_pose(request.start) || !finite_pose(request.goal) || !request_matches_frozen_snapshot(request) ||
    request.start.frame_id != request.goal.frame_id || !std::isfinite(request.target_information_gain) ||
    !std::isfinite(request.heuristic_cost))
  {
    output.status = PlannerQueryStatus::INVALID_REQUEST;
    output.reason = "request no longer satisfies the frozen query contract";
    return output;
  }
  if (execution.elapsed_seconds && (!std::isfinite(*execution.elapsed_seconds) || *execution.elapsed_seconds < 0.0)) {
    output.status = PlannerQueryStatus::INVALID_RESULT;
    output.reason = "planner elapsed duration is invalid";
    return output;
  }
  if (execution.status != PlannerExecutionStatus::SUCCESS) {
    output.status = transport_status(execution.status);
    output.reason = "planner did not report a successful path";
    return output;
  }
  if (execution.path_frame_id != request.start.frame_id || execution.path.empty() ||
    !std::all_of(execution.path.begin(), execution.path.end(), finite))
  {
    output.status = PlannerQueryStatus::INVALID_RESULT;
    output.reason = "successful planner response has empty, non-finite, or frame-mismatched path";
    return output;
  }
  const double raw_length = path_polyline_length(execution.path);
  const double direct = euclidean_distance(request.start.position, request.goal.position);
  const double epsilon = request.snapshot->unified_cost().epsilon;
  if (!std::isfinite(raw_length) || raw_length < 0.0 || !std::isfinite(epsilon) || epsilon < 0.0 ||
    (direct > epsilon && (execution.path.size() < 2U || raw_length <= epsilon)))
  {
    output.status = PlannerQueryStatus::INVALID_RESULT;
    output.reason = "non-coincident request requires a non-degenerate planner polyline";
    return output;
  }
  if (direct <= epsilon && (euclidean_distance(execution.path.front(), request.start.position) > epsilon ||
    euclidean_distance(execution.path.back(), request.goal.position) > epsilon))
  {
    output.status = PlannerQueryStatus::INVALID_RESULT;
    output.reason = "coincident request path is not consistent with the requested position";
    return output;
  }
  const UnifiedEdgeCost cost = compute_unified_edge_cost(request.start.position, request.goal.position,
    execution.path, request.target_information_gain, request.snapshot->unified_cost());
  if (!cost.valid_path || !cost.lower_bound_verified || !std::isfinite(cost.lower_cost) ||
    !std::isfinite(cost.refined_cost))
  {
    output.status = PlannerQueryStatus::INVALID_RESULT;
    output.reason = "unified path cost is invalid or does not verify its lower bound";
    return output;
  }
  output.status = PlannerQueryStatus::SUCCESS;
  output.path_start = execution.path.front();
  output.path_goal = execution.path.back();
  output.path_polyline_length = raw_length;
  output.target_information_gain = request.target_information_gain;
  output.heuristic_cost = request.heuristic_cost;
  output.unified_cost = cost;
  output.refined_cost = cost.refined_cost;
  output.reason = "successful frozen request with a valid unified path cost";
  return output;
}

const char * to_string(PlannerQueryStatus status) noexcept
{
  switch (status) {
    case PlannerQueryStatus::SUCCESS: return "SUCCESS";
    case PlannerQueryStatus::INVALID_REQUEST: return "INVALID_REQUEST";
    case PlannerQueryStatus::INVALID_ENDPOINT: return "INVALID_ENDPOINT";
    case PlannerQueryStatus::NO_VALID_PATH: return "NO_VALID_PATH";
    case PlannerQueryStatus::TIMEOUT: return "TIMEOUT";
    case PlannerQueryStatus::SERVER_UNAVAILABLE: return "SERVER_UNAVAILABLE";
    case PlannerQueryStatus::PLANNER_FAILURE: return "PLANNER_FAILURE";
    case PlannerQueryStatus::CANCELED: return "CANCELED";
    case PlannerQueryStatus::INVALID_RESULT: return "INVALID_RESULT";
    case PlannerQueryStatus::STALE: return "STALE";
  }
  return "UNKNOWN";
}

const char * to_string(PlannerExecutionStatus status) noexcept
{
  switch (status) {
    case PlannerExecutionStatus::SUCCESS: return "SUCCESS";
    case PlannerExecutionStatus::INVALID_ENDPOINT: return "INVALID_ENDPOINT";
    case PlannerExecutionStatus::NO_VALID_PATH: return "NO_VALID_PATH";
    case PlannerExecutionStatus::TIMEOUT: return "TIMEOUT";
    case PlannerExecutionStatus::SERVER_UNAVAILABLE: return "SERVER_UNAVAILABLE";
    case PlannerExecutionStatus::PLANNER_FAILURE: return "PLANNER_FAILURE";
    case PlannerExecutionStatus::CANCELED: return "CANCELED";
  }
  return "UNKNOWN";
}

}  // namespace tag_ch2::ros_adapter
