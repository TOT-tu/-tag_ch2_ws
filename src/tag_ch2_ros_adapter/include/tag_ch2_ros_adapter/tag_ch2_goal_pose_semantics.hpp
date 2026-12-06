#pragma once

#include <geometry_msgs/msg/point.hpp>
#include <geometry_msgs/msg/pose.hpp>
#include <geometry_msgs/msg/pose_stamped.hpp>
#include <builtin_interfaces/msg/time.hpp>

#include <cmath>
#include <limits>
#include <string>
#include <stdexcept>

namespace tag_ch2::ros_adapter
{

// This is the online decision goal construction rule.  It mirrors the
// Explorer's build_goal_pose semantics: retain the current heading for a
// near target, otherwise face the travel vector to the selected endpoint.
inline geometry_msgs::msg::Quaternion quaternion_from_yaw(double yaw)
{
  geometry_msgs::msg::Quaternion q;
  q.w = std::cos(yaw * 0.5);
  q.z = std::sin(yaw * 0.5);
  return q;
}

inline geometry_msgs::msg::PoseStamped make_tag_ch2_goal_pose(
  const geometry_msgs::msg::Pose & robot_pose,
  const std::string & frame_id,
  const builtin_interfaces::msg::Time & stamp,
  const geometry_msgs::msg::Point & target)
{
  if (!std::isfinite(robot_pose.position.x) || !std::isfinite(robot_pose.position.y) ||
    !std::isfinite(target.x) || !std::isfinite(target.y))
  {
    throw std::invalid_argument("non-finite robot or target position");
  }
  geometry_msgs::msg::PoseStamped goal;
  goal.header.frame_id = frame_id;
  goal.header.stamp = stamp;
  goal.pose.position = target;
  goal.pose.orientation = robot_pose.orientation;
  const double dx = target.x - robot_pose.position.x;
  const double dy = target.y - robot_pose.position.y;
  if (std::hypot(dx, dy) > 0.05) {
    goal.pose.orientation = quaternion_from_yaw(std::atan2(dy, dx));
  }
  return goal;
}

}  // namespace tag_ch2::ros_adapter
