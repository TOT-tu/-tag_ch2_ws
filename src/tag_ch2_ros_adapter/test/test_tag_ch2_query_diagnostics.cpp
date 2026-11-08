#include "tag_ch2_ros_adapter/tag_ch2_query_diagnostics.hpp"

#include <iostream>
#include <stdexcept>
#include <string>

namespace
{
using namespace tag_ch2::ros_adapter;

void require(bool condition, const std::string & message)
{
  if (!condition) {throw std::runtime_error(message);}
}

nav_msgs::msg::OccupancyGrid occupancy()
{
  nav_msgs::msg::OccupancyGrid value;
  value.header.frame_id = "map";
  value.info.width = 3;
  value.info.height = 2;
  value.info.resolution = 0.5;
  value.info.origin.orientation.w = 1.0;
  value.data = {0, 1, 2, 3, 4, 5};
  return value;
}

void test_content_delta()
{
  const auto first = occupancy();
  auto second = first;
  second.data[4] = 9;
  const auto delta = compare_occupancy_content(&first, second);
  require(!delta.geometry_changed && delta.changed_cell_count == 1U &&
    delta.changed_indices.size() == 1U && delta.changed_indices.front() == 4U,
    "unchanged geometry did not report one changed cell");
  auto changed_geometry = second;
  changed_geometry.info.width = 4;
  changed_geometry.data.push_back(7);
  const auto geometry_delta = compare_occupancy_content(&second, changed_geometry);
  require(geometry_delta.geometry_changed && geometry_delta.changed_cell_count == 7U,
    "geometry change was compared as an index-wise update");
  const auto initial = compare_occupancy_content(nullptr, first);
  require(initial.changed_cell_count == first.data.size() &&
    initial.changed_indices.size() == first.data.size(), "initial content was not recorded");
}

void test_uint64_json()
{
  const auto encoded = json_uint64_string(11561791086751714418ULL);
  require(encoded == "\"11561791086751714418\"", "uint64 JSON encoding lost precision");
  const auto restored = std::stoull(encoded.substr(1, encoded.size() - 2));
  require(restored == 11561791086751714418ULL, "uint64 JSON round trip changed identity");
}
}  // namespace

int main()
{
  try {
    test_content_delta();
    test_uint64_json();
    std::cout << "query diagnostics tests passed\n";
    return 0;
  } catch (const std::exception & error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
