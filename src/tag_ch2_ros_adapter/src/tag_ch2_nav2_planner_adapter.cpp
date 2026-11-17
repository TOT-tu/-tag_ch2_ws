#include "tag_ch2_ros_adapter/tag_ch2_nav2_planner_adapter.hpp"

#include <cmath>
#include <stdexcept>

namespace tag_ch2::ros_adapter
{
namespace
{
geometry_msgs::msg::PoseStamped pose(const PlannerPose & value, std::int32_t sec, std::uint32_t nsec)
{
  if (!std::isfinite(value.position.x) || !std::isfinite(value.position.y) || !std::isfinite(value.yaw) ||
    value.frame_id.empty() || sec < 0 || nsec >= 1000000000U)
  {throw std::invalid_argument("invalid frozen pose or ROS stamp");}
  geometry_msgs::msg::PoseStamped result;
  result.header.frame_id = value.frame_id; result.header.stamp.sec = sec; result.header.stamp.nanosec = nsec;
  result.pose.position.x = value.position.x; result.pose.position.y = value.position.y;
  result.pose.orientation.z = std::sin(value.yaw / 2.0); result.pose.orientation.w = std::cos(value.yaw / 2.0);
  return result;
}

PlannerExecutionStatus mapped(Nav2ActionTerminal terminal, std::optional<std::uint16_t> code)
{
  if (terminal == Nav2ActionTerminal::SUCCEEDED) {
    return code && *code == 0U ? PlannerExecutionStatus::SUCCESS : PlannerExecutionStatus::PLANNER_FAILURE;
  }
  if (terminal == Nav2ActionTerminal::TIMEOUT) {return PlannerExecutionStatus::TIMEOUT;}
  if (terminal == Nav2ActionTerminal::SERVER_UNAVAILABLE) {return PlannerExecutionStatus::SERVER_UNAVAILABLE;}
  if (terminal == Nav2ActionTerminal::CANCELED) {return PlannerExecutionStatus::CANCELED;}
  if (terminal == Nav2ActionTerminal::REJECTED) {return PlannerExecutionStatus::PLANNER_FAILURE;}
  if (!code) {return PlannerExecutionStatus::PLANNER_FAILURE;}
  switch (*code) {
    case 0: return PlannerExecutionStatus::PLANNER_FAILURE;
    case 203: case 204: case 205: case 206: return PlannerExecutionStatus::INVALID_ENDPOINT;
    case 207: return PlannerExecutionStatus::TIMEOUT;
    case 208: return PlannerExecutionStatus::NO_VALID_PATH;
    default: return PlannerExecutionStatus::PLANNER_FAILURE;
  }
}
}  // namespace

nav2_msgs::action::ComputePathToPose::Goal make_compute_path_goal(
  const PlannerQueryRequest & request, std::int32_t stamp_sec, std::uint32_t stamp_nanosec)
{
  return make_compute_path_goal(
    request.start, request.goal, request.planner_id, request.use_start, stamp_sec, stamp_nanosec);
}

nav2_msgs::action::ComputePathToPose::Goal make_compute_path_goal(
  const PlannerPose & start, const PlannerPose & goal_pose, const std::string & planner_id,
  bool use_start, std::int32_t stamp_sec, std::uint32_t stamp_nanosec)
{
  if (planner_id.empty()) {throw std::invalid_argument("planner id is required");}
  nav2_msgs::action::ComputePathToPose::Goal goal;
  goal.start = pose(start, stamp_sec, stamp_nanosec);
  goal.goal = pose(goal_pose, stamp_sec, stamp_nanosec);
  goal.planner_id = planner_id; goal.use_start = use_start;
  return goal;
}

PlannerExecutionResult adapt_nav2_action_result(
  Nav2ActionTerminal terminal, std::optional<std::uint16_t> error_code,
  const std::optional<nav_msgs::msg::Path> & path, const std::string & message,
  std::optional<double> planning_seconds)
{
  PlannerExecutionResult result;
  result.status = mapped(terminal, error_code); result.planner_error_code = error_code.value_or(-1);
  result.planner_message = message + (error_code ? "" : "; Nav2 error code unavailable");
  result.nav2_planning_seconds = planning_seconds;
  result.raw_action_terminal = to_string(terminal);
  if (path) {
    result.path_frame_id = path->header.frame_id;
    for (const auto & pose_value : path->poses) {
      if (!pose_value.header.frame_id.empty() && pose_value.header.frame_id != path->header.frame_id) {
        result.status = PlannerExecutionStatus::PLANNER_FAILURE;
        result.planner_message += "; path pose frame conflicts with path frame"; result.path.clear(); return result;
      }
      result.path.push_back({pose_value.pose.position.x, pose_value.pose.position.y});
    }
  }
  if (terminal == Nav2ActionTerminal::SUCCEEDED && error_code && *error_code != 0U) {
    result.status = PlannerExecutionStatus::PLANNER_FAILURE;
    result.planner_message += "; action succeeded with non-zero Nav2 error code";
  }
  return result;
}

const char * to_string(Nav2ActionTerminal terminal) noexcept
{
  switch (terminal) {
    case Nav2ActionTerminal::SUCCEEDED: return "SUCCEEDED";
    case Nav2ActionTerminal::CANCELED: return "CANCELED";
    case Nav2ActionTerminal::ABORTED: return "ABORTED";
    case Nav2ActionTerminal::REJECTED: return "REJECTED";
    case Nav2ActionTerminal::SERVER_UNAVAILABLE: return "SERVER_UNAVAILABLE";
    case Nav2ActionTerminal::TIMEOUT: return "TIMEOUT";
  }
  return "UNKNOWN";
}
}  // namespace tag_ch2::ros_adapter
