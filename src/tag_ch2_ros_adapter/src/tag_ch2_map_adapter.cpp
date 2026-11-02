#include "tag_ch2_ros_adapter/tag_ch2_map_adapter.hpp"

#include <cmath>
#include <stdexcept>

namespace tag_ch2::ros_adapter
{
namespace
{
std::int64_t nanoseconds(const builtin_interfaces::msg::Time & stamp)
{
  if (stamp.sec < 0 || stamp.nanosec >= 1000000000U) {
    throw std::invalid_argument("map timestamp must be non-negative and normalized");
  }
  return static_cast<std::int64_t>(stamp.sec) * 1000000000LL + stamp.nanosec;
}

MapMetadata metadata(
  const std_msgs::msg::Header & header, const geometry_msgs::msg::Pose & origin,
  const builtin_interfaces::msg::Time & load, const builtin_interfaces::msg::Time & update)
{
  if (header.frame_id.empty() || header.frame_id.find_first_not_of(" \t\r\n") ==
    std::string::npos)
  {
    throw std::invalid_argument("map frame_id must not be empty");
  }
  const auto & q = origin.orientation;
  const double values[]{origin.position.x, origin.position.y, origin.position.z,
    q.x, q.y, q.z, q.w};
  for (const double value : values) {
    if (!std::isfinite(value)) {throw std::invalid_argument("map pose must be finite");}
  }
  const long double norm = std::hypot(std::hypot(
      static_cast<long double>(q.x), q.y), std::hypot(static_cast<long double>(q.z), q.w));
  constexpr long double kQuaternionTolerance = 1.0e-9L;
  if (std::abs(norm - 1.0L) > kQuaternionTolerance ||
    std::abs(q.x) > kQuaternionTolerance || std::abs(q.y) > kQuaternionTolerance)
  {
    throw std::invalid_argument("origin quaternion must be unit length and planar yaw-only");
  }
  return {header.frame_id, nanoseconds(header.stamp), nanoseconds(load), nanoseconds(update),
    origin.position.z, {q.x, q.y, q.z, q.w}};
}

GridGeometry geometry(
  std::size_t width, std::size_t height, double resolution,
  const geometry_msgs::msg::Pose & origin)
{
  const auto & q = origin.orientation;
  const double yaw = std::atan2(2.0 * (q.w * q.z + q.x * q.y),
      1.0 - 2.0 * (q.y * q.y + q.z * q.z));
  GridGeometry result{width, height, resolution, {origin.position.x, origin.position.y}, yaw};
  validate_grid_geometry(result);
  return result;
}
}  // namespace

AdaptedMap<ValidatedOccupancyGrid> adapt_occupancy_map(
  const nav_msgs::msg::OccupancyGrid & message)
{
  const auto meta = metadata(message.header, message.info.origin,
    message.info.map_load_time, builtin_interfaces::msg::Time{});
  const auto grid_geometry = geometry(message.info.width, message.info.height,
    message.info.resolution, message.info.origin);
  return {std::make_shared<const ValidatedOccupancyGrid>(grid_geometry, message.data), meta};
}

AdaptedMap<ValidatedCostGrid> adapt_raw_costmap(const nav2_msgs::msg::Costmap & message)
{
  const auto meta = metadata(message.header, message.metadata.origin,
    message.metadata.map_load_time, message.metadata.update_time);
  const auto grid_geometry = geometry(message.metadata.size_x, message.metadata.size_y,
    message.metadata.resolution, message.metadata.origin);
  return {std::make_shared<const ValidatedCostGrid>(grid_geometry, message.data), meta};
}

}  // namespace tag_ch2::ros_adapter
