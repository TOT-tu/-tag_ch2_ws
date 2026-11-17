#pragma once

#include "tag_ch2_ros_adapter/tag_ch2_joint_snapshot.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace tag_ch2::ros_adapter
{

enum class PlannerQueryStatus
{
  SUCCESS,
  INVALID_REQUEST,
  INVALID_ENDPOINT,
  NO_VALID_PATH,
  TIMEOUT,
  SERVER_UNAVAILABLE,
  PLANNER_FAILURE,
  CANCELED,
  INVALID_RESULT,
  STALE
};

// B3.2 maps the Nav2 action result to this transport-independent input.  The
// STALE state is intentionally absent: B3.3 alone performs currency checks.
enum class PlannerExecutionStatus
{
  SUCCESS,
  INVALID_ENDPOINT,
  NO_VALID_PATH,
  TIMEOUT,
  SERVER_UNAVAILABLE,
  PLANNER_FAILURE,
  CANCELED
};

struct PlannerPose
{
  Point2d position;
  double yaw{};
  std::string frame_id;
};

struct PlannerQueryIdentity
{
  std::uint64_t joint_snapshot_id{};
  std::uint64_t candidate_pool_snapshot_id{};
  std::uint64_t map_snapshot_id{};
  std::uint64_t map_epoch{};
  std::uint64_t occupancy_content_version{};
  std::uint64_t cost_content_version{};
  std::string candidate_session_id;
  std::uint64_t candidate_batch_id{};
  std::string source_revision;
  std::uint64_t parameter_fingerprint{};
  std::uint64_t local_parameter_version{};
  std::size_t source_node_id{};
  std::size_t target_node_id{};
};

struct PlannerQueryRequest
{
  // Retains all frozen geometry/version data throughout an asynchronous B3.2
  // action.  It is never replaced by the latest map or candidate batch.
  std::shared_ptr<const JointDecisionSnapshot> snapshot;
  DirectedAccessRelation relation;
  PlannerQueryIdentity identity;
  PlannerPose start;
  PlannerPose goal;
  std::string action_name{"/compute_path_to_pose"};
  std::string planner_id{"GridBased"};
  bool use_start{true};
  double target_information_gain{};
  double heuristic_cost{kInfinity};
};

struct PlannerQueryBuildResult
{
  PlannerQueryStatus status{PlannerQueryStatus::INVALID_REQUEST};
  std::optional<PlannerQueryRequest> request;
  std::string reason;
};

// `source_node_id`/`target_node_id` must name an existing frozen relation;
// callers cannot supply replacement world endpoints.
PlannerQueryBuildResult build_planner_query_request(
  std::shared_ptr<const JointDecisionSnapshot> snapshot,
  std::size_t source_node_id, std::size_t target_node_id,
  std::string action_name = "/compute_path_to_pose",
  std::string planner_id = "GridBased", bool use_start = true);

struct PlannerExecutionResult
{
  PlannerExecutionStatus status{PlannerExecutionStatus::PLANNER_FAILURE};
  std::vector<Point2d> path;
  std::string path_frame_id;
  std::int32_t planner_error_code{};
  std::string planner_message;
  std::optional<double> elapsed_seconds;
  std::optional<double> nav2_planning_seconds;
  // Transport-provided terminal evidence; empty only for non-ROS synthetic
  // callers which did not have an Action result code to preserve.
  std::string raw_action_terminal;
};

struct PlannerQueryResult
{
  PlannerQueryStatus status{PlannerQueryStatus::INVALID_REQUEST};
  PlannerQueryIdentity identity;
  PlannerPose requested_start;
  PlannerPose requested_goal;
  std::int32_t planner_error_code{};
  std::string planner_message;
  std::optional<double> elapsed_seconds;
  std::optional<double> nav2_planning_seconds;
  std::optional<Point2d> path_start;
  std::optional<Point2d> path_goal;
  std::optional<double> path_polyline_length;
  std::optional<double> target_information_gain;
  std::optional<double> heuristic_cost;
  std::optional<UnifiedEdgeCost> unified_cost;
  std::optional<double> refined_cost;
  std::string reason;
};

// This function adapts an already completed planner response.  It performs no
// ROS call and never marks a request STALE; B3.3 owns live currency checks.
PlannerQueryResult adapt_planner_execution_result(
  const PlannerQueryRequest & request, const PlannerExecutionResult & result);

const char * to_string(PlannerQueryStatus status) noexcept;
const char * to_string(PlannerExecutionStatus status) noexcept;

}  // namespace tag_ch2::ros_adapter
