#include "tag_ch2_ros_adapter/tag_ch2_goal_pose_semantics.hpp"

#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
using tag_ch2::ros_adapter::make_tag_ch2_goal_pose;
constexpr double kPi = 3.14159265358979323846;

struct Case {std::string name; double x; double y; double expected_yaw;};

double yaw(const geometry_msgs::msg::Quaternion & q)
{
  return std::atan2(2.0 * q.w * q.z, 1.0 - 2.0 * q.z * q.z);
}

double wrap(double value)
{
  while (value > kPi) value -= 2.0 * kPi;
  while (value < -kPi) value += 2.0 * kPi;
  return value;
}

void require(bool condition, const std::string & message)
{
  if (!condition) throw std::runtime_error(message);
}
}

int main(int argc, char ** argv)
{
  try {
    geometry_msgs::msg::Pose robot;
    robot.position.x = 0.0; robot.position.y = 0.0;
    robot.orientation.w = std::cos(0.37 * 0.5);
    robot.orientation.z = std::sin(0.37 * 0.5);
    geometry_msgs::msg::Point target;
    builtin_interfaces::msg::Time stamp;
    stamp.sec = 7; stamp.nanosec = 11;
    const std::vector<Case> cases{{"east", 1.0, 0.0, 0.0}, {"north", 0.0, 1.0, kPi / 2.0},
      {"west", -1.0, 0.0, kPi}, {"south", 0.0, -1.0, -kPi / 2.0},
      {"diagonal", 1.0, 1.0, kPi / 4.0}};
    std::ofstream csv;
    if (argc > 1) {
      csv.open(argv[1]);
      csv << "test_case,robot_x,robot_y,target_x,target_y,original_yaw,tag_ch2_yaw,yaw_difference,position_difference,expected_behavior,actual_behavior\n";
    }
    for (const auto & c : cases) {
      target.x = c.x; target.y = c.y;
      const auto tag_ch2 = make_tag_ch2_goal_pose(robot, "map", stamp, target);
      const double original_yaw = std::atan2(c.y - robot.position.y, c.x - robot.position.x);
      const double difference = std::abs(wrap(original_yaw - yaw(tag_ch2.pose.orientation)));
      require(difference < 1e-6, c.name + " parity mismatch");
      require(std::abs(target.x - tag_ch2.pose.position.x) < 1e-12 &&
        std::abs(target.y - tag_ch2.pose.position.y) < 1e-12, c.name + " position mismatch");
      if (csv) csv << c.name << ",0,0," << c.x << "," << c.y << "," << original_yaw << "," << yaw(tag_ch2.pose.orientation) << "," << difference << ",0,travel_vector,PARITY\n";
    }
    target.x = 0.01; target.y = 0.0;
    const auto near_goal = make_tag_ch2_goal_pose(robot, "map", stamp, target);
    require(std::abs(wrap(yaw(near_goal.pose.orientation) - 0.37)) < 1e-6, "near target did not retain robot heading");
    if (csv) csv << "near_target,0,0,0.01,0,0.37," << yaw(near_goal.pose.orientation) << ",0,0,retain_current_heading,PARITY\n";
    bool rejected = false;
    target.x = std::numeric_limits<double>::quiet_NaN();
    try { (void)make_tag_ch2_goal_pose(robot, "map", stamp, target); } catch (const std::invalid_argument &) { rejected = true; }
    require(rejected, "non-finite endpoint was not rejected");
    std::cout << "tag_ch2 goal pose parity tests passed\n";
    return 0;
  } catch (const std::exception & error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
