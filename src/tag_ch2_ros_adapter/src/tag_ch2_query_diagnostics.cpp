#include "tag_ch2_ros_adapter/tag_ch2_query_diagnostics.hpp"

#include <algorithm>
#include <sstream>

namespace tag_ch2::ros_adapter
{
namespace
{
bool same_pose(const geometry_msgs::msg::Pose & left, const geometry_msgs::msg::Pose & right)
{
  return left.position.x == right.position.x && left.position.y == right.position.y &&
         left.position.z == right.position.z && left.orientation.x == right.orientation.x &&
         left.orientation.y == right.orientation.y && left.orientation.z == right.orientation.z &&
         left.orientation.w == right.orientation.w;
}

bool same_occupancy_geometry(
  const nav_msgs::msg::OccupancyGrid & left, const nav_msgs::msg::OccupancyGrid & right)
{
  return left.header.frame_id == right.header.frame_id &&
         left.info.width == right.info.width && left.info.height == right.info.height &&
         left.info.resolution == right.info.resolution && same_pose(left.info.origin, right.info.origin);
}

bool same_cost_geometry(const nav2_msgs::msg::Costmap & left, const nav2_msgs::msg::Costmap & right)
{
  return left.header.frame_id == right.header.frame_id &&
         left.metadata.size_x == right.metadata.size_x &&
         left.metadata.size_y == right.metadata.size_y &&
         left.metadata.resolution == right.metadata.resolution &&
         same_pose(left.metadata.origin, right.metadata.origin);
}

template<typename Value>
ContentDelta compare_values(
  bool geometry_same, const std::vector<Value> * previous, const std::vector<Value> & current)
{
  ContentDelta delta;
  delta.geometry_changed = !geometry_same;
  delta.previous_cell_count = previous ? previous->size() : 0U;
  delta.current_cell_count = current.size();
  if (!previous || !geometry_same) {
    delta.changed_cell_count = current.size();
    delta.changed_indices.resize(current.size());
    for (std::size_t index = 0; index < current.size(); ++index) {
      delta.changed_indices[index] = index;
    }
    return delta;
  }
  const auto count = std::min(previous->size(), current.size());
  for (std::size_t index = 0; index < count; ++index) {
    if ((*previous)[index] != current[index]) {delta.changed_indices.push_back(index);}
  }
  for (std::size_t index = count; index < current.size(); ++index) {
    delta.changed_indices.push_back(index);
  }
  delta.changed_cell_count = delta.changed_indices.size();
  return delta;
}
}  // namespace

ContentDelta compare_occupancy_content(
  const nav_msgs::msg::OccupancyGrid * previous,
  const nav_msgs::msg::OccupancyGrid & current)
{
  return compare_values(
    previous && same_occupancy_geometry(*previous, current),
    previous ? &previous->data : nullptr, current.data);
}

ContentDelta compare_costmap_content(
  const nav2_msgs::msg::Costmap * previous,
  const nav2_msgs::msg::Costmap & current)
{
  return compare_values(
    previous && same_cost_geometry(*previous, current),
    previous ? &previous->data : nullptr, current.data);
}

std::string json_uint64_string(std::uint64_t value)
{
  std::ostringstream output;
  output << '"' << value << '"';
  return output.str();
}
}  // namespace tag_ch2::ros_adapter
