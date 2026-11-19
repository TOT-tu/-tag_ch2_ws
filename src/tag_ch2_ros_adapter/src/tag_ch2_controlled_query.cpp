#include "tag_ch2_ros_adapter/tag_ch2_controlled_query.hpp"

#include <algorithm>
#include <cmath>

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
  return PlannerQueryStatus::PLANNER_FAILURE;
}
}  // namespace

bool controlled_request_is_valid(const ControlledEdgeRequest & request, std::string * reason)
{
  const bool valid = !request.problem_id.empty() && !request.reference_context_id.empty() &&
    !request.baseline_hash.empty() && !request.relation_identity.empty() &&
    request.source_node_id != request.target_node_id && request.target_node_id != 0U &&
    finite_pose(request.start) && finite_pose(request.goal) &&
    request.start.frame_id == request.goal.frame_id && !request.action_name.empty() &&
    !request.planner_id.empty() && request.use_start &&
    std::isfinite(request.target_information_gain) && request.target_information_gain >= 0.0 &&
    std::isfinite(request.heuristic_cost) && request.heuristic_cost >= 0.0 &&
    request.unified_cost.endpoint_policy == EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED &&
    std::isfinite(request.unified_cost.epsilon) && request.unified_cost.epsilon >= 0.0 &&
    ((!request.c3_attempt_binding_schema && !request.batch_id && !request.relation_index &&
      !request.attempt_sequence && !request.attempt_id) ||
     (request.c3_attempt_binding_schema && request.batch_id && request.relation_index.has_value() &&
      request.attempt_sequence.has_value() && request.attempt_id &&
      *request.c3_attempt_binding_schema == ControlledEdgeRequest::C3_BINDING_SCHEMA &&
      !request.batch_id->empty() && !request.attempt_id->empty()));
  if (!valid && reason) {*reason = "controlled request has missing identity or invalid frozen relation fields";}
  return valid;
}

ControlledQueryResult adapt_controlled_execution_result(
  const ControlledEdgeRequest & request, const PlannerExecutionResult & execution)
{
  ControlledQueryResult output;
  output.problem_id = request.problem_id;
  output.reference_context_id = request.reference_context_id;
  output.baseline_hash = request.baseline_hash;
  output.source_node_id = request.source_node_id;
  output.target_node_id = request.target_node_id;
  output.requested_start = request.start;
  output.requested_goal = request.goal;
  output.planner_error_code = execution.planner_error_code;
  output.planner_message = execution.planner_message;
  output.elapsed_seconds = execution.elapsed_seconds;
  output.nav2_planning_seconds = execution.nav2_planning_seconds;
  std::string request_reason;
  if (!controlled_request_is_valid(request, &request_reason)) {
    output.status = PlannerQueryStatus::INVALID_REQUEST;
    output.reason = request_reason;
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
  const double epsilon = request.unified_cost.epsilon;
  if (!std::isfinite(raw_length) || raw_length < 0.0 ||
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
  const auto cost = compute_unified_edge_cost(request.start.position, request.goal.position,
      execution.path, request.target_information_gain, request.unified_cost);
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
  output.unified_cost = cost;
  output.refined_cost = cost.refined_cost;
  output.reason = "successful controlled request with a valid unified path cost";
  return output;
}
}  // namespace tag_ch2::ros_adapter
