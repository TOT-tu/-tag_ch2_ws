#pragma once

#include "tag_ch2_ros_adapter/tag_ch2_planner_query_contract.hpp"

#include <nav2_msgs/action/compute_path_to_pose.hpp>

#include <cstdint>
#include <optional>

namespace tag_ch2::ros_adapter
{
enum class Nav2ActionTerminal {SUCCEEDED, CANCELED, ABORTED, REJECTED, SERVER_UNAVAILABLE, TIMEOUT};

nav2_msgs::action::ComputePathToPose::Goal make_compute_path_goal(
  const PlannerQueryRequest & request, std::int32_t stamp_sec, std::uint32_t stamp_nanosec);

PlannerExecutionResult adapt_nav2_action_result(
  Nav2ActionTerminal terminal, std::optional<std::uint16_t> error_code,
  const std::optional<nav_msgs::msg::Path> & path, const std::string & message,
  std::optional<double> planning_seconds);
}  // namespace tag_ch2::ros_adapter
