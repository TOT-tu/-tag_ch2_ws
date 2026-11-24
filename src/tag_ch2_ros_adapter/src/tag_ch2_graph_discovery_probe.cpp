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

std::string reliability_text(rclcpp::ReliabilityPolicy value)
{
  switch (value) {
    case rclcpp::ReliabilityPolicy::Reliable: return "RELIABLE";
    case rclcpp::ReliabilityPolicy::BestEffort: return "BEST_EFFORT";
    default: return "UNKNOWN";
  }
}

std::string durability_text(rclcpp::DurabilityPolicy value)
{
  switch (value) {
    case rclcpp::DurabilityPolicy::TransientLocal: return "TRANSIENT_LOCAL";
    case rclcpp::DurabilityPolicy::Volatile: return "VOLATILE";
    default: return "UNKNOWN";
  }
}

Json observation_json(const GraphObservation & observation, std::int64_t elapsed_ms,
  GraphObservationStatus status)
{
  Json publishers = Json::array();
  for (const auto & publisher : observation.publishers) {
    publishers.push_back({{"node_name", publisher.node_name}, {"node_namespace", publisher.node_namespace},
      {"topic_type", publisher.topic_type}, {"reliability", publisher.reliability},
      {"durability", publisher.durability}, {"gid", publisher.gid}});
  }
  const auto & services = observation.services;
  return {{"relative_steady_time_ms", elapsed_ms},
    {"observation_status", graph_observation_status_text(status)},
    {"map_publisher_count", observation.publishers.size()}, {"map_publishers", publishers},
    {"service_counts", {{"get_costmap_services", services.get_costmap_services},
      {"clear_services", services.clear_services}, {"send_goal_services", services.send_goal_services}}},
    {"service_identity_checks", {
      {"get_costmap", {{"discovered", services.get_costmap_discovered},
        {"owned", services.get_costmap_owned}, {"identity_conflict", services.get_costmap_identity_conflict}}},
      {"clear_entirely_global_costmap", {{"discovered", services.clear_discovered},
        {"owned", services.clear_owned}, {"identity_conflict", services.clear_identity_conflict}}},
      {"compute_path_to_pose_send_goal", {{"discovered", services.send_goal_discovered},
        {"owned", services.send_goal_owned}, {"identity_conflict", services.send_goal_identity_conflict}}}}}};
}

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
        const auto reliability = reliability_text(info.qos_profile().reliability());
        const auto durability = durability_text(info.qos_profile().durability());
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
            if (it != all.end()) {
              result.owned = std::find(it->second.begin(), it->second.end(), service_type) !=
                it->second.end();
              result.identity_conflict = !result.owned && !it->second.empty();
            }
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
      if (elapsed > config.timeout) {
        break;
      }
      observations.push_back({elapsed, current});
      const auto result = confirm_graph_observations(observations, expected, config);
      const auto status = classify_graph_observation(current, expected);
      if (graph_observation_is_fatal(status)) {
        Json out = {{"status", "FAIL"}, {"action_submission_count", 0},
          {"graph_timeout_ms", config.timeout.count()},
          {"graph_classification_version", "SERVICE_DISCOVERY_V2"},
          {"observation_interval_ms", config.observation_interval.count()},
          {"minimum_stable_observations", config.minimum_stable_observations},
          {"minimum_stable_separation_ms", config.minimum_stable_separation.count()},
          {"graph_confirmation", result.status},
          {"graph_confirmation_detail", {{"status", result.status},
            {"observation_count", result.observation_count},
            {"elapsed_ms", result.elapsed.count()}, {"final_reason", result.final_reason},
            {"last_observation_status", result.last_observation_status},
            {"metadata_pending_observation_count", result.metadata_pending_observation_count},
            {"observations", Json::array()}}}};
        for (const auto & item : observations) {
          out["graph_confirmation_detail"]["observations"].push_back(
            observation_json(item.observation, item.elapsed.count(),
              classify_graph_observation(item.observation, expected)));
        }
        std::ofstream(output_file) << out.dump(2) << '\n';
        return 1;
      }
      if (result.status == "GRAPH_CONFIRMED") {
        Json out = { {"status", "PASS"}, {"action_submission_count", 0},
          {"graph_timeout_ms", config.timeout.count()},
          {"graph_classification_version", "SERVICE_DISCOVERY_V2"},
          {"observation_interval_ms", config.observation_interval.count()},
          {"minimum_stable_observations", config.minimum_stable_observations},
          {"minimum_stable_separation_ms", config.minimum_stable_separation.count()},
          {"graph_confirmation", "GRAPH_CONFIRMED"}, {"observation_count", observations.size()},
          {"graph_confirmation_detail", {{"status", result.status},
            {"observation_count", result.observation_count}, {"elapsed_ms", result.elapsed.count()},
            {"final_reason", result.final_reason}, {"last_observation_status", result.last_observation_status},
            {"metadata_pending_observation_count", result.metadata_pending_observation_count},
            {"observations", Json::array()}}}};
        for (const auto & item : observations) {
          out["graph_confirmation_detail"]["observations"].push_back(
            observation_json(item.observation, item.elapsed.count(),
              classify_graph_observation(item.observation, expected)));
        }
        std::ofstream(output_file) << out.dump(2) << '\n';
        return 0;
      }
      const auto remaining = config.timeout - elapsed;
      std::this_thread::sleep_for(std::min(config.observation_interval, remaining));
    }
    const auto result = confirm_graph_observations(observations, expected, config);
    Json out = {{"status", "FAIL"}, {"action_submission_count", 0},
      {"graph_timeout_ms", config.timeout.count()},
      {"graph_classification_version", "SERVICE_DISCOVERY_V2"},
      {"observation_interval_ms", config.observation_interval.count()},
      {"minimum_stable_observations", config.minimum_stable_observations},
      {"minimum_stable_separation_ms", config.minimum_stable_separation.count()},
      {"graph_confirmation", result.status}, {"observation_count", observations.size()},
      {"graph_confirmation_detail", {{"status", result.status},
        {"observation_count", result.observation_count}, {"elapsed_ms", result.elapsed.count()},
        {"final_reason", result.final_reason}, {"last_observation_status", result.last_observation_status},
        {"metadata_pending_observation_count", result.metadata_pending_observation_count},
        {"observations", Json::array()}}}};
    for (const auto & item : observations) {
      out["graph_confirmation_detail"]["observations"].push_back(
        observation_json(item.observation, item.elapsed.count(),
          classify_graph_observation(item.observation, expected)));
    }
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
