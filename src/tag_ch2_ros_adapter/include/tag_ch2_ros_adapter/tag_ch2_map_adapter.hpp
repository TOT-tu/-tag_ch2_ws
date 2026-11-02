#pragma once

#include "tag_ch2_path_refinement/tag_ch2_cost_features.hpp"
#include "tag_ch2_path_refinement/tag_ch2_occupancy_features.hpp"
#include <nav_msgs/msg/occupancy_grid.hpp>
#include <nav2_msgs/msg/costmap.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <string>

namespace tag_ch2::ros_adapter
{

struct MapMetadata
{
  std::string frame_id;
  std::int64_t stamp_ns{};
  std::int64_t map_load_time_ns{};
  std::int64_t update_time_ns{};
  double origin_z{};
  std::array<double, 4> quaternion_xyzw{};
};

template<typename Grid>
struct AdaptedMap
{
  std::shared_ptr<const Grid> grid;
  MapMetadata metadata;
};

// Deep-copy and validate complete messages. No CostmapUpdate or lossy
// OccupancyGrid-to-navigation-cost overload is provided.
AdaptedMap<ValidatedOccupancyGrid> adapt_occupancy_map(
  const nav_msgs::msg::OccupancyGrid & message);
AdaptedMap<ValidatedCostGrid> adapt_raw_costmap(const nav2_msgs::msg::Costmap & message);

}  // namespace tag_ch2::ros_adapter
