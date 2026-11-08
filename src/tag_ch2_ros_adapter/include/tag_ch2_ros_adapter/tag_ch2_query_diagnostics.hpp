#pragma once

#include <nav2_msgs/msg/costmap.hpp>
#include <nav_msgs/msg/occupancy_grid.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace tag_ch2::ros_adapter
{

struct ContentDelta
{
  bool geometry_changed{};
  std::size_t previous_cell_count{};
  std::size_t current_cell_count{};
  std::size_t changed_cell_count{};
  std::vector<std::size_t> changed_indices;
};

ContentDelta compare_occupancy_content(
  const nav_msgs::msg::OccupancyGrid * previous,
  const nav_msgs::msg::OccupancyGrid & current);

ContentDelta compare_costmap_content(
  const nav2_msgs::msg::Costmap * previous,
  const nav2_msgs::msg::Costmap & current);

// JSON string form is deliberately quoted so uint64 values above 2^53 remain exact.
std::string json_uint64_string(std::uint64_t value);

}  // namespace tag_ch2::ros_adapter
