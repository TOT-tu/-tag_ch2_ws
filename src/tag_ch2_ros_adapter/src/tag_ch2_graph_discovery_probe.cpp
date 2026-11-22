#include "tag_ch2_ros_adapter/tag_ch2_graph_confirmation.hpp"

#include <nlohmann/json.hpp>
#include <rclcpp/rclcpp.hpp>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <thread>
#include <algorithm>

namespace
{
using Json = nlohmann::json;
using namespace tag_ch2::ros_adapter;

class GraphProbe final : public rclcpp::Node
{
public:
  GraphProbe() : Node("c4_1_c2_graph_discovery_probe", "/reference")
  {
    declare_parameter<std::string>("qualification_file", "");
    declare_parameter<std::string>("output_file", "");
  }

  int run()
  {
    const auto qualification_file = get_parameter("qualification_file").as_string();
    const auto output_file = get_parameter("output_file").as_string();
    if (qualification_file.empty() || output_file.empty() ||
      !std::filesystem::is_regular_file(qualification_file) ||
      std::filesystem::is_symlink(qualification_file)) {return 2;}
    Json qualification; std::ifstream(qualification_file) >> qualification;
    const auto publishers = qualification.at("graph").at("map_publishers");
    if (!publishers.is_array() || publishers.size() != 1U) {return 3;}
    const auto p = publishers.front();
    GraphExpectation expected;
    expected.publisher = {p.at("node_name").get<std::string>(),
      p.at("node_namespace").get<std::string>(), p.at("topic_type").get<std::string>(),
      p.at("reliability").get<std::string>(), p.at("durability").get<std::string>(),
      p.at("gid").get<std::vector<std::uint8_t>>()};
    const auto started = std::chrono::steady_clock::now();
    std::vector<TimedGraphObservation> observations;
    GraphConfirmationConfig config;
    while (std::chrono::steady_clock::now() - started <= config.timeout) {
      rclcpp::spin_some(get_node_base_interface());
      GraphObservation current;
      for (const auto & info : get_publishers_info_by_topic("/reference/map")) {
        const auto reliability = info.qos_profile().reliability() ==
          rclcpp::ReliabilityPolicy::Reliable ? "RELIABLE" : "BEST_EFFORT";
        const auto durability = info.qos_profile().durability() ==
          rclcpp::DurabilityPolicy::TransientLocal ? "TRANSIENT_LOCAL" : "VOLATILE";
        current.publishers.push_back({info.node_name(), info.node_namespace(), info.topic_type(),
          reliability, durability, {info.endpoint_gid().begin(), info.endpoint_gid().end()}});
      }
      const auto owned = [this](const char * node_name, const char * node_namespace,
          const char * service_name, const char * service_type) -> GraphServiceIdentity::ServiceCheck {
          GraphServiceIdentity::ServiceCheck result;
          try {
            const auto all = get_service_names_and_types_by_node(node_name, node_namespace);
            const auto it = all.find(service_name);
            result.discovered = true;
            result.owned = it != all.end() &&
              std::find(it->second.begin(), it->second.end(), service_type) != it->second.end();
            result.identity_conflict = !result.owned;
            return result;
          } catch (const std::exception &) {
            return result;
          }
        };
      current.services.get_costmap_services = count_services("/reference/global_costmap/get_costmap");
      current.services.clear_services = count_services(
        "/reference/global_costmap/clear_entirely_global_costmap");
      current.services.send_goal_services = count_services(
        "/reference/compute_path_to_pose/_action/send_goal");
      auto get = owned("global_costmap", "/reference/global_costmap",
        "/reference/global_costmap/get_costmap", "nav2_msgs/srv/GetCostmap");
      auto clear = owned("global_costmap", "/reference/global_costmap",
        "/reference/global_costmap/clear_entirely_global_costmap", "nav2_msgs/srv/ClearEntireCostmap");
      auto goal = owned("planner_server", "/reference",
        "/reference/compute_path_to_pose/_action/send_goal", "nav2_msgs/action/ComputePathToPose_SendGoal");
      if (current.services.get_costmap_services == 0U) {get.identity_conflict = false;}
      if (current.services.clear_services == 0U) {clear.identity_conflict = false;}
      if (current.services.send_goal_services == 0U) {goal.identity_conflict = false;}
      current.services.get_costmap_owned = get.owned;
      current.services.clear_owned = clear.owned;
      current.services.send_goal_owned = goal.owned;
      current.services.get_costmap_discovered = get.discovered;
      current.services.clear_discovered = clear.discovered;
      current.services.send_goal_discovered = goal.discovered;
      current.services.get_costmap_identity_conflict = get.identity_conflict;
      current.services.clear_identity_conflict = clear.identity_conflict;
      current.services.send_goal_identity_conflict = goal.identity_conflict;
      const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - started);
      observations.push_back({elapsed, current});
      if (confirm_graph_observations(observations, expected, config).status == "GRAPH_CONFIRMED") {
        Json out = { {"status", "PASS"}, {"action_submission_count", 0},
          {"graph_confirmation", "GRAPH_CONFIRMED"}, {"observation_count", observations.size()} };
        std::ofstream(output_file) << out.dump(2) << '\n';
        return 0;
      }
      std::this_thread::sleep_for(config.observation_interval);
    }
    Json out = {{"status", "FAIL"}, {"action_submission_count", 0},
      {"graph_confirmation", "GRAPH_DISCOVERY_TIMEOUT"}, {"observation_count", observations.size()}};
    std::ofstream(output_file) << out.dump(2) << '\n';
    return 1;
  }
};
}

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  auto node = std::make_shared<GraphProbe>();
  const auto result = node->run();
  rclcpp::shutdown();
  return result;
}
