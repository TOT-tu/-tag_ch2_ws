// C2-2 reference-only ComputePathToPose runner.  Its only mutating operation
// is the audited ClearEntireCostmap recovery service after a confirmed action
// terminal.  It never subscribes to formal candidates or calls Admission/DP.
#include "tag_ch2_ros_adapter/tag_ch2_planner_action_executor.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_action_evidence.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_graph_confirmation.hpp"

#include <lifecycle_msgs/srv/get_state.hpp>
#include <nav2_msgs/srv/clear_entire_costmap.hpp>
#include <nav2_msgs/srv/get_costmap.hpp>
#include <nlohmann/json.hpp>
#include <rclcpp/rclcpp.hpp>

#include <chrono>
#include <algorithm>
#include <array>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <filesystem>
#include <sstream>
#include <thread>

namespace
{
using tag_ch2::EndpointPolicy;
using tag_ch2::UnifiedCostConfig;
using namespace tag_ch2::ros_adapter;
using Json = nlohmann::json;
using Clock = PlannerActionExecutor::Clock;

class Probe final : public rclcpp::Node
{
  struct CostmapRead
  {
    std::vector<unsigned char> raw;
    std::string frame_id;
    Json geometry;
  };
public:
  Probe()
  : Node("c2_controlled_query", "/reference")
  {
    declare_parameter<std::string>("request_file", "");
    declare_parameter<std::string>("audit_file", "");
    declare_parameter<std::string>("baseline_costmap_file", "");
    declare_parameter<double>("server_wait_seconds", 5.0);
    declare_parameter<double>("query_seconds", 15.0);
    declare_parameter<double>("cleanup_seconds", 5.0);
    declare_parameter<double>("restore_wait_seconds", 0.45);
    declare_parameter<std::string>("pre_query_qualification_file", "");
  }

  int run()
  {
    try {
      load_request();
      costmap_ = create_client<nav2_msgs::srv::GetCostmap>("/reference/global_costmap/get_costmap");
      clear_ = create_client<nav2_msgs::srv::ClearEntireCostmap>(
        "/reference/global_costmap/clear_entirely_global_costmap");
      planner_state_ = create_client<lifecycle_msgs::srv::GetState>("/reference/planner_server/get_state");
      confirm_graph_discovery();
      transport_ = make_rclcpp_planner_action_transport(this, request_->action_name);
      PlannerActionExecutorCallbacks callbacks;
      callbacks.before_submit_controlled = [this](const ControlledEdgeRequest & request, Clock::time_point) {
          return consume_permit(request);
        };
      callbacks.event = [this](const PlannerActionExecutorEvent & event) {
          if (event.type == PlannerActionExecutorEventType::SUBMISSION_ATTEMPT) {++submission_count_;}
          if (event.completion) {completion_ = *event.completion;}
        };
      executor_ = std::make_unique<PlannerActionExecutor>(
        PlannerActionExecutorConfig{get_parameter("server_wait_seconds").as_double(),
          get_parameter("query_seconds").as_double(), get_parameter("cleanup_seconds").as_double()},
        transport_, std::move(callbacks));

      const auto started = executor_->start_controlled(query_id_, request_, Clock::now());
      if (!started.accepted) {throw std::runtime_error(started.reason);}
      const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
      while (!completion_ && std::chrono::steady_clock::now() < deadline) {
        rclcpp::spin_some(get_node_base_interface());
        executor_->tick(Clock::now());
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
      }
      if (!completion_) {
        // The outer deadline is a stop request, not an immediate process abort:
        // keep servicing callbacks and ticking the existing lifecycle until the
        // bounded cleanup window has either confirmed a terminal result or ends.
        executor_->request_stop(Clock::now());
        const auto cleanup_deadline = std::chrono::steady_clock::now() +
          std::chrono::duration<double>(get_parameter("cleanup_seconds").as_double() + 2.0);
        while (!completion_ && std::chrono::steady_clock::now() < cleanup_deadline) {
          rclcpp::spin_some(get_node_base_interface());
          executor_->tick(Clock::now());
          std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        if (!completion_) {
          stop_invalid_("OUTER_DEADLINE_CLEANUP_UNCONFIRMED");
          write_audit();
          return 1;
        }
      }
      audit_["action"] = action_json(*completion_);
      if (!completion_->action_terminal_confirmed ||
        completion_->submission == PlannerActionSubmission::SUBMISSION_UNCERTAIN ||
        completion_->state == PlannerActionState::CLEANUP_UNCONFIRMED)
      {
        stop_invalid_("unconfirmed action lifecycle; recovery refused");
      } else {
        post_and_restore();
      }
    } catch (const std::exception & error) {
      stop_invalid_(error.what());
    }
    write_audit();
    return audit_.value("status", "STOP_INVALID") == "PASS" ? 0 : 1;
  }

private:
  template<typename ServiceT>
  typename ServiceT::Response::SharedPtr call(
    typename rclcpp::Client<ServiceT>::SharedPtr client, typename ServiceT::Request::SharedPtr request,
    const char * name)
  {
    if (!client->wait_for_service(std::chrono::seconds(5))) {
      throw std::runtime_error(std::string("missing required service: ") + name);
    }
    auto future = client->async_send_request(request);
    if (rclcpp::spin_until_future_complete(get_node_base_interface(), future, std::chrono::seconds(5)) !=
      rclcpp::FutureReturnCode::SUCCESS)
    {throw std::runtime_error(std::string("bounded service timeout: ") + name);}
    return future.get();
  }

  void load_request()
  {
    const auto file = get_parameter("request_file").as_string();
    baseline_file_ = get_parameter("baseline_costmap_file").as_string();
    audit_file_ = get_parameter("audit_file").as_string();
    if (file.empty() || baseline_file_.empty() || audit_file_.empty()) {
      throw std::runtime_error("request_file, baseline_costmap_file, and audit_file are required");
    }
    std::ifstream in(file); Json value; in >> value;
    baseline_frame_id_ = value.at("baseline_frame_id").get<std::string>();
    baseline_geometry_ = value.at("baseline_geometry");
    planner_configuration_identity_ = value.at("planner_configuration_identity").get<std::string>();
    std::ifstream baseline(baseline_file_, std::ios::binary);
    baseline_.assign(std::istreambuf_iterator<char>(baseline), {});
    if (baseline_.empty()) {throw std::runtime_error("baseline Costmap bytes are missing");}
    auto pose = [](const Json & p) {return PlannerPose{{p.at("x").get<double>(), p.at("y").get<double>()},
             p.at("yaw").get<double>(), p.at("frame_id").get<std::string>()};};
    auto request = std::make_shared<ControlledEdgeRequest>();
    request->problem_id = value.at("problem_id").get<std::string>();
    request->reference_context_id = value.at("reference_context_id").get<std::string>();
    request->baseline_hash = value.at("baseline_hash").get<std::string>();
    request->relation_identity = value.at("relation_identity").get<std::string>();
    request->source_node_id = value.at("source_node_id").get<std::size_t>();
    request->target_node_id = value.at("target_node_id").get<std::size_t>();
    request->start = pose(value.at("start")); request->goal = pose(value.at("goal"));
    request->action_name = value.at("action_name").get<std::string>();
    request->planner_id = value.at("planner_id").get<std::string>();
    request->use_start = value.at("use_start").get<bool>();
    request->target_information_gain = value.at("target_information_gain").get<double>();
    request->heuristic_cost = value.at("heuristic_cost").get<double>();
    request->unified_cost = {value.at("unified_cost").at("w_d").get<double>(),
      value.at("unified_cost").at("r_s").get<double>(), value.at("unified_cost").at("gamma").get<double>(),
      EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED, 0.0, 0.0,
      value.at("unified_cost").at("epsilon").get<double>()};
    query_id_ = value.at("query_id").get<std::uint64_t>();
    const std::array<const char *, 5> c3_fields{
      "c3_attempt_binding_schema", "batch_id", "relation_index", "attempt_sequence", "attempt_id"};
    bool has_c3_binding = false;
    for (const auto * field : c3_fields) {has_c3_binding = has_c3_binding || value.contains(field);}
    if (has_c3_binding) {
      for (const auto * field : c3_fields) {
        if (!value.contains(field)) {
          throw std::runtime_error(std::string("C3 request binding is incomplete: missing ") + field);
        }
      }
      if (value.at("c3_attempt_binding_schema").get<std::string>() !=
        ControlledEdgeRequest::C3_BINDING_SCHEMA)
      {
        throw std::runtime_error("unsupported C3 request binding schema");
      }
      request->c3_attempt_binding_schema = value.at("c3_attempt_binding_schema").get<std::string>();
      request->batch_id = value.at("batch_id").get<std::string>();
      request->relation_index = value.at("relation_index").get<std::size_t>();
      request->attempt_sequence = value.at("attempt_sequence").get<std::size_t>();
      request->attempt_id = value.at("attempt_id").get<std::string>();
    }
    request_ = std::move(request);
    load_graph_qualification();
    const auto width = baseline_geometry_.at("width").get<std::size_t>();
    const auto resolution = baseline_geometry_.at("resolution").get<double>();
    const auto origin_x = baseline_geometry_.at("origin_x").get<double>();
    const auto origin_y = baseline_geometry_.at("origin_y").get<double>();
    // Match NavFn's nearest-cell world-to-grid conversion for start-cell
    // clearing classification in the post-query mutation audit.
    const auto cell_x_signed = static_cast<long long>(std::llround(
      (request_->start.position.x - origin_x) / resolution));
    const auto cell_y_signed = static_cast<long long>(std::llround(
      (request_->start.position.y - origin_y) / resolution));
    const auto height = baseline_geometry_.at("height").get<std::size_t>();
    start_index_valid_ = cell_x_signed >= 0 && cell_y_signed >= 0 &&
      static_cast<std::size_t>(cell_x_signed) < width && static_cast<std::size_t>(cell_y_signed) < height;
    if (start_index_valid_) {
      start_index_ = static_cast<std::size_t>(cell_y_signed) * width + static_cast<std::size_t>(cell_x_signed);
    }
    audit_ = {{"schema", "c2_2_controlled_query_audit_v1"}, {"problem_id", request_->problem_id},
      {"reference_context_id", request_->reference_context_id}, {"query_id", query_id_},
      {"source_node_id", request_->source_node_id}, {"target_node_id", request_->target_node_id},
      {"submission_count", 0}, {"status", "STOP_INVALID"}};
    if (request_->c3_attempt_binding_schema) {
      audit_["c3_attempt_binding_schema"] = *request_->c3_attempt_binding_schema;
      audit_["batch_id"] = *request_->batch_id;
      audit_["relation_index"] = *request_->relation_index;
      audit_["attempt_sequence"] = *request_->attempt_sequence;
      audit_["attempt_id"] = *request_->attempt_id;
      audit_["relation_identity"] = request_->relation_identity;
    }
  }

  static std::string qos_reliability(const rclcpp::TopicEndpointInfo & info)
  {
    switch (info.qos_profile().reliability()) {
      case rclcpp::ReliabilityPolicy::Reliable: return "RELIABLE";
      case rclcpp::ReliabilityPolicy::BestEffort: return "BEST_EFFORT";
      default: return "UNKNOWN";
    }
  }

  static std::string qos_durability(const rclcpp::TopicEndpointInfo & info)
  {
    switch (info.qos_profile().durability()) {
      case rclcpp::DurabilityPolicy::TransientLocal: return "TRANSIENT_LOCAL";
      case rclcpp::DurabilityPolicy::Volatile: return "VOLATILE";
      default: return "UNKNOWN";
    }
  }

  static std::vector<std::uint8_t> endpoint_gid(const rclcpp::TopicEndpointInfo & info)
  {
    return {info.endpoint_gid().begin(), info.endpoint_gid().end()};
  }

  void load_graph_qualification()
  {
    const auto path = get_parameter("pre_query_qualification_file").as_string();
    if (path.empty() || !std::filesystem::is_regular_file(path) || std::filesystem::is_symlink(path)) {
      throw std::runtime_error("pre_query_qualification_file is missing or not a regular file");
    }
    std::ifstream in(path); Json qualification; in >> qualification;
    if (qualification.value("status", "") != "PASS") {
      throw std::runtime_error("pre-query qualification is not PASS");
    }
    if (qualification.value("context_id", "") != request_->reference_context_id) {
      throw std::runtime_error("pre-query qualification Context ID mismatch");
    }
    const auto & publishers = qualification.at("graph").at("map_publishers");
    if (!publishers.is_array() || publishers.size() != 1U) {
      throw std::runtime_error("pre-query qualification map publisher identity is not unique");
    }
    const auto & publisher = publishers.front();
    auto & expected = graph_expectation_.publisher;
    expected.node_name = publisher.at("node_name").get<std::string>();
    expected.node_namespace = publisher.at("node_namespace").get<std::string>();
    expected.topic_type = publisher.at("topic_type").get<std::string>();
    expected.reliability = publisher.at("reliability").get<std::string>();
    expected.durability = publisher.at("durability").get<std::string>();
    expected.gid = publisher.at("gid").get<std::vector<std::uint8_t>>();
    if (expected.node_name != "fixed_map_source" || expected.node_namespace != "/reference" ||
      expected.topic_type != "nav_msgs/msg/OccupancyGrid" || expected.reliability != "RELIABLE" ||
      expected.durability != "TRANSIENT_LOCAL" || expected.gid.empty())
    {
      throw std::runtime_error("pre-query qualification publisher identity is invalid");
    }
  }

  GraphServiceIdentity::ServiceCheck owned_service(
    const char * node_name, const char * node_namespace, const char * service_name,
    const char * service_type)
  {
    GraphServiceIdentity::ServiceCheck result;
    try {
      const auto owned = get_service_names_and_types_by_node(node_name, node_namespace);
      const auto found = owned.find(service_name);
      result.discovered = true;
      if (found != owned.end()) {
        result.owned = std::find(found->second.begin(), found->second.end(), service_type) !=
          found->second.end();
        result.identity_conflict = !result.owned && !found->second.empty();
      }
      return result;
    } catch (const std::exception &) {
      return result;
    }
  }

  GraphObservation observe_graph()
  {
    GraphObservation observation;
    for (const auto & info : get_publishers_info_by_topic("/reference/map")) {
      observation.publishers.push_back({info.node_name(), info.node_namespace(), info.topic_type(),
        qos_reliability(info), qos_durability(info), endpoint_gid(info)});
    }
    observation.services.get_costmap_services = count_services("/reference/global_costmap/get_costmap");
    observation.services.clear_services = count_services(
      "/reference/global_costmap/clear_entirely_global_costmap");
    observation.services.send_goal_services = count_services(
      "/reference/compute_path_to_pose/_action/send_goal");
    auto get = owned_service("global_costmap", "/reference/global_costmap",
      "/reference/global_costmap/get_costmap", "nav2_msgs/srv/GetCostmap");
    auto clear = owned_service("global_costmap", "/reference/global_costmap",
      "/reference/global_costmap/clear_entirely_global_costmap", "nav2_msgs/srv/ClearEntireCostmap");
    auto goal = owned_service("planner_server", "/reference",
      "/reference/compute_path_to_pose/_action/send_goal", "nav2_msgs/action/ComputePathToPose_SendGoal");
    if (observation.services.get_costmap_services == 0U) {get.identity_conflict = false;}
    if (observation.services.clear_services == 0U) {clear.identity_conflict = false;}
    if (observation.services.send_goal_services == 0U) {goal.identity_conflict = false;}
    observation.services.get_costmap_owned = get.owned;
    observation.services.clear_owned = clear.owned;
    observation.services.send_goal_owned = goal.owned;
    observation.services.get_costmap_discovered = get.discovered;
    observation.services.clear_discovered = clear.discovered;
    observation.services.send_goal_discovered = goal.discovered;
    observation.services.get_costmap_identity_conflict = get.identity_conflict;
    observation.services.clear_identity_conflict = clear.identity_conflict;
    observation.services.send_goal_identity_conflict = goal.identity_conflict;
    return observation;
  }

  Json graph_observation_json(const GraphObservation & observation, std::int64_t elapsed_ms,
    GraphObservationStatus status) const
  {
    Json publishers = Json::array();
    for (const auto & publisher : observation.publishers) {
      publishers.push_back({{"node_name", publisher.node_name}, {"node_namespace", publisher.node_namespace},
        {"topic_type", publisher.topic_type}, {"reliability", publisher.reliability},
        {"durability", publisher.durability}, {"gid", publisher.gid}});
    }
    return {{"relative_steady_time_ms", elapsed_ms},
      {"observation_status", graph_observation_status_text(status)},
      {"map_publisher_count", observation.publishers.size()}, {"map_publishers", publishers}, {"service_counts", {
        {"get_costmap_services", observation.services.get_costmap_services},
        {"clear_services", observation.services.clear_services},
        {"send_goal_services", observation.services.send_goal_services}}},
      {"service_identity_checks", {
        {"get_costmap", {{"discovered", observation.services.get_costmap_discovered},
          {"owned", observation.services.get_costmap_owned},
          {"identity_conflict", observation.services.get_costmap_identity_conflict}}},
        {"clear_entirely_global_costmap", {{"discovered", observation.services.clear_discovered},
          {"owned", observation.services.clear_owned},
          {"identity_conflict", observation.services.clear_identity_conflict}}},
        {"compute_path_to_pose_send_goal", {{"discovered", observation.services.send_goal_discovered},
          {"owned", observation.services.send_goal_owned},
          {"identity_conflict", observation.services.send_goal_identity_conflict}}}}}};
  }

  void confirm_graph_discovery()
  {
    const GraphConfirmationConfig config{};
    const auto started = std::chrono::steady_clock::now();
    std::vector<TimedGraphObservation> observations;
    Json records = Json::array();
    std::string final_reason = "graph confirmation deadline expired";
    while (std::chrono::steady_clock::now() - started <= config.timeout) {
      rclcpp::spin_some(get_node_base_interface());
      auto observation = observe_graph();
      const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - started);
      if (elapsed > config.timeout) {
        break;
      }
      const auto status = classify_graph_observation(observation, graph_expectation_);
      records.push_back(graph_observation_json(observation, elapsed.count(), status));
      observations.push_back({elapsed, observation});
      if (graph_observation_is_fatal(status))
      {
        final_reason = status == GraphObservationStatus::GRAPH_DUPLICATE_SOURCE ? "duplicate map source" :
          status == GraphObservationStatus::GRAPH_SOURCE_IDENTITY_MISMATCH ? "map source identity mismatch" :
          "required service identity mismatch";
        break;
      }
      const auto result = confirm_graph_observations(observations, graph_expectation_, config);
      if (result.status == "GRAPH_CONFIRMED") {
        audit_["graph_confirmation"] = {{"status", "GRAPH_CONFIRMED"},
          {"graph_timeout_ms", config.timeout.count()},
          {"graph_classification_version", "SERVICE_DISCOVERY_V2"},
          {"observation_interval_ms", config.observation_interval.count()},
          {"minimum_stable_observations", config.minimum_stable_observations},
          {"minimum_stable_separation_ms", config.minimum_stable_separation.count()},
          {"observation_count", records.size()}, {"elapsed_ms", elapsed.count()},
          {"final_reason", result.final_reason},
          {"last_observation_status", result.last_observation_status},
          {"metadata_pending_observation_count", result.metadata_pending_observation_count},
          {"observations", records}};
        return;
      }
      final_reason = result.final_reason;
      const auto remaining = config.timeout - elapsed;
      std::this_thread::sleep_for(std::min(config.observation_interval, remaining));
    }
    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
      std::chrono::steady_clock::now() - started);
    const std::string status = final_reason == "duplicate map source" ? "GRAPH_DUPLICATE_SOURCE" :
      final_reason == "map source identity mismatch" ? "GRAPH_SOURCE_IDENTITY_MISMATCH" :
      final_reason == "required service identity mismatch" ? "GRAPH_SERVICE_IDENTITY_MISMATCH" :
      "GRAPH_DISCOVERY_TIMEOUT";
    audit_["graph_confirmation"] = {{"status", status},
      {"graph_timeout_ms", config.timeout.count()},
      {"graph_classification_version", "SERVICE_DISCOVERY_V2"},
      {"observation_interval_ms", config.observation_interval.count()},
      {"minimum_stable_observations", config.minimum_stable_observations},
      {"minimum_stable_separation_ms", config.minimum_stable_separation.count()},
      {"observation_count", records.size()}, {"elapsed_ms", elapsed.count()},
      {"final_reason", final_reason}, {"last_observation_status", observations.empty() ? "" :
          graph_observation_status_text(classify_graph_observation(observations.back().observation, graph_expectation_))},
      {"metadata_pending_observation_count", std::count_if(observations.begin(), observations.end(),
        [this](const TimedGraphObservation & value) {
          return classify_graph_observation(value.observation, graph_expectation_) ==
            GraphObservationStatus::GRAPH_SOURCE_METADATA_PENDING;
        })},
      {"observations", records}};
    const std::string error_prefix = status == "GRAPH_DUPLICATE_SOURCE" ? "GRAPH_DUPLICATE_SOURCE" :
      status == "GRAPH_SOURCE_IDENTITY_MISMATCH" ? "GRAPH_SOURCE_IDENTITY_MISMATCH" :
      status == "GRAPH_SERVICE_IDENTITY_MISMATCH" ? "GRAPH_SERVICE_IDENTITY_MISMATCH" :
      "GRAPH_DISCOVERY_TIMEOUT";
    throw std::runtime_error(error_prefix + ": " + final_reason);
  }

  CostmapRead current_costmap()
  {
    const auto response = call<nav2_msgs::srv::GetCostmap>(costmap_,
      std::make_shared<nav2_msgs::srv::GetCostmap::Request>(), "get_costmap");
    const auto & map = response->map;
    const auto & origin = map.metadata.origin;
    CostmapRead read;
    read.raw = map.data; read.frame_id = map.header.frame_id;
    read.geometry = {{"width", map.metadata.size_x}, {"height", map.metadata.size_y},
      {"resolution", map.metadata.resolution}, {"origin_x", origin.position.x},
      {"origin_y", origin.position.y}, {"origin_z", origin.position.z}, {"origin_yaw", 0.0}};
    return read;
  }

  PlannerActionSubmissionDecision consume_permit(const ControlledEdgeRequest & request)
  {
    if (permit_used_) {return {false, PlannerQueryStatus::STALE, "BaselinePermit already consumed"};}
    const auto graph = observe_graph();
    const auto graph_status = classify_graph_observation(graph, graph_expectation_);
    const auto graph_status_text = graph_observation_status_text(graph_status);
    audit_["final_graph_check"] = {{"status", graph_status_text},
      {"publisher_count", graph.publishers.size()},
      {"get_costmap_services", graph.services.get_costmap_services},
      {"clear_services", graph.services.clear_services},
      {"send_goal_services", graph.services.send_goal_services}};
    if (!graph_gate_allows_submission(graph, graph_expectation_)) {
      return {false, PlannerQueryStatus::STALE,
        std::string("final graph identity check failed: ") + graph_status_text};
    }
    const auto get_costmap_count = graph.services.get_costmap_services;
    const auto clear_count = graph.services.clear_services;
    const auto send_goal_count = graph.services.send_goal_services;
    const auto map_publishers = graph.publishers.size();
    audit_["instance_ownership"] = {{"get_costmap_services", get_costmap_count},
      {"clear_services", clear_count}, {"send_goal_services", send_goal_count},
      {"map_publishers", map_publishers}};
    if (get_costmap_count != 1U || clear_count != 1U || send_goal_count != 1U || map_publishers != 1U) {
      return {false, PlannerQueryStatus::STALE, "controlled instance ownership is not unique"};
    }
    const auto state = call<lifecycle_msgs::srv::GetState>(planner_state_,
      std::make_shared<lifecycle_msgs::srv::GetState::Request>(), "planner get_state");
    if (state->current_state.id != 3U) {return {false, PlannerQueryStatus::STALE, "planner is not ACTIVE"};}
    if (!start_index_valid_) {return {false, PlannerQueryStatus::STALE, "start pose is outside baseline Costmap"};}
    const auto observed = current_costmap();
    const bool geometry_equal = observed.frame_id == baseline_frame_id_ && observed.geometry == baseline_geometry_;
    const bool equal = geometry_equal && observed.raw == baseline_;
    audit_["baseline_before_submit"] = {{"equal", equal}, {"geometry_equal", geometry_equal},
      {"frame_id", observed.frame_id}, {"observed_geometry", observed.geometry},
      {"baseline_geometry", baseline_geometry_}, {"observed_bytes", observed.raw.size()},
      {"baseline_bytes", baseline_.size()}, {"reference_context_id", request.reference_context_id},
      {"planner_configuration_identity", planner_configuration_identity_}};
    if (!equal) {return {false, PlannerQueryStatus::STALE, "H0 Costmap mismatch before submit"};}
    const auto final_graph = observe_graph();
    const auto final_graph_status = classify_graph_observation(final_graph, graph_expectation_);
    audit_["final_graph_check_before_permit"] = {
      {"status", graph_observation_status_text(final_graph_status)},
      {"publisher_count", final_graph.publishers.size()},
      {"get_costmap_services", final_graph.services.get_costmap_services},
      {"clear_services", final_graph.services.clear_services},
      {"send_goal_services", final_graph.services.send_goal_services}};
    if (!graph_gate_allows_submission(final_graph, graph_expectation_)) {
      return {false, PlannerQueryStatus::STALE, "final graph identity check before permit failed"};
    }
    permit_used_ = true;
    return {};
  }

  void post_and_restore()
  {
    const auto post = current_costmap();
    const bool post_geometry_equal = post.frame_id == baseline_frame_id_ && post.geometry == baseline_geometry_;
    const auto changed_count = changed(post.raw);
    const auto mutation = classify_mutation(post);
    audit_["post_query_costmap"] = {{"equal_h0", post_geometry_equal && post.raw == baseline_},
      {"geometry_equal", post_geometry_equal}, {"changed_cell_count", changed_count},
      {"changed_indices", changed_indices_}, {"mutation_classification", mutation},
      {"navfn_start_linear_index", start_index_},
      {"baseline_start_cell_cost", start_index_ < baseline_.size() ? Json(baseline_[start_index_]) : Json(nullptr)},
      {"post_start_cell_cost", start_index_ < post.raw.size() ? Json(post.raw[start_index_]) : Json(nullptr)} };
    const bool mutation_valid = mutation == "NO_CHANGE" || mutation == "EXPECTED_NAVFN_START_CLEAR";
    const auto response = call<nav2_msgs::srv::ClearEntireCostmap>(clear_,
      std::make_shared<nav2_msgs::srv::ClearEntireCostmap::Request>(),
      "clear_entirely_global_costmap");
    (void)response;
    std::this_thread::sleep_for(std::chrono::duration<double>(get_parameter("restore_wait_seconds").as_double()));
    const auto restored1 = current_costmap();
    std::this_thread::sleep_for(std::chrono::duration<double>(get_parameter("restore_wait_seconds").as_double()));
    const auto restored2 = current_costmap();
    const bool restored1_ok = restored1.frame_id == baseline_frame_id_ && restored1.geometry == baseline_geometry_ && restored1.raw == baseline_;
    const bool restored2_ok = restored2.frame_id == baseline_frame_id_ && restored2.geometry == baseline_geometry_ && restored2.raw == baseline_;
    const bool ok = restored1_ok && restored2_ok;
    audit_["restore"] = {{"service_called", true}, {"first_equal_h0", restored1_ok},
      {"second_equal_h0", restored2_ok}, {"first_changed_cell_count", changed(restored1.raw)},
      {"second_changed_cell_count", changed(restored2.raw)}};
    if (!ok) {
      if (audit_.contains("action")) {audit_["action"]["query_validity"] = "REFERENCE_DATA_INVALID";}
      stop_invalid_("RESTORE_SERVICE_SUCCESS_BUT_BASELINE_MISMATCH"); return;
    }
    if (!mutation_valid) {
      if (audit_.contains("action")) {audit_["action"]["query_validity"] = "REFERENCE_DATA_INVALID";}
      stop_invalid_("POST_QUERY_COSTMAP_UNEXPECTED_MUTATION"); return;
    }
    if (audit_.contains("action")) {
      const auto status = audit_["action"].value("status", "");
      audit_["action"]["query_validity"] = status == "SUCCESS" ? "L2_QUERY_VALID" :
        "L2_BASELINE_VERIFIED";
    }
    audit_["status"] = "PASS";
  }

  std::size_t changed(const std::vector<unsigned char> & value)
  {
    if (value.size() != baseline_.size()) {return std::max(value.size(), baseline_.size());}
    changed_indices_ = Json::array(); std::size_t n = 0;
    for (std::size_t i = 0; i < value.size(); ++i) {
      if (value[i] != baseline_[i]) {++n; changed_indices_.push_back(i);}
    }
    return n;
  }
  std::string classify_mutation(const CostmapRead & read) const
  {
    if (read.frame_id != baseline_frame_id_ || read.geometry != baseline_geometry_) {return "GEOMETRY_CHANGED";}
    if (read.raw == baseline_) {return "NO_CHANGE";}
    if (start_index_valid_ && changed_indices_.size() == 1U &&
      changed_indices_[0].get<std::size_t>() == start_index_ &&
      start_index_ < baseline_.size() && start_index_ < read.raw.size() &&
      baseline_[start_index_] != 0U && read.raw[start_index_] == 0U) {
      return "EXPECTED_NAVFN_START_CLEAR";
    }
    return "UNEXPECTED_COSTMAP_MUTATION";
  }
  Json action_json(const PlannerActionExecutionResult & value) const
  {
    Json result = serialize_planner_action_execution_result(value);
    if (value.controlled_result && value.controlled_request) {
      const auto & r = *value.controlled_result; const auto & q = *value.controlled_request;
      result["path_polyline_length_m"] = r.path_polyline_length ? Json(*r.path_polyline_length) : Json(nullptr);
      result["path_start"] = r.path_start ? Json{{"x", r.path_start->x}, {"y", r.path_start->y}} : Json(nullptr);
      result["path_goal"] = r.path_goal ? Json{{"x", r.path_goal->x}, {"y", r.path_goal->y}} : Json(nullptr);
      result["target_information_gain"] = q.target_information_gain;
      result["heuristic_cost"] = q.heuristic_cost;
      result["path_validity"] = r.status == PlannerQueryStatus::SUCCESS ? "VALID" : "INVALID";
      result["query_validity"] = r.status == PlannerQueryStatus::SUCCESS ? "PENDING_VALIDATION" : "REFERENCE_DATA_INVALID";
      result["reference_cost"] = r.refined_cost ? Json(*r.refined_cost) : Json(nullptr);
      result["start_endpoint_deviation_m"] = r.unified_cost ? Json(r.unified_cost->start_deviation) : Json(nullptr);
      result["goal_endpoint_deviation_m"] = r.unified_cost ? Json(r.unified_cost->goal_deviation) : Json(nullptr);
      result["refined_length_m"] = r.unified_cost ? Json(r.unified_cost->refined_length) : Json(nullptr);
      result["unified_cost"] = r.unified_cost ? Json{{"lower_length", r.unified_cost->lower_length},
        {"refined_length", r.unified_cost->refined_length}, {"lower_cost", r.unified_cost->lower_cost},
        {"refined_cost", r.unified_cost->refined_cost}, {"valid_path", r.unified_cost->valid_path},
        {"lower_bound_verified", r.unified_cost->lower_bound_verified}} : Json(nullptr);
    } else {
      result["path_validity"] = "INVALID"; result["query_validity"] = "REFERENCE_DATA_INVALID";
      result["reference_cost"] = nullptr; result["raw_path"] = nullptr;
    }
    return result;
  }
  void stop_invalid_(const std::string & reason) {audit_["status"] = "STOP_INVALID"; audit_["failure_reason"] = reason;}
  void write_audit() {audit_["submission_count"] = submission_count_; std::ofstream(audit_file_) << std::setw(2) << audit_ << '\n';}

  std::string baseline_file_, audit_file_, baseline_frame_id_, planner_configuration_identity_;
  Json baseline_geometry_; std::vector<unsigned char> baseline_; std::uint64_t query_id_{}; std::size_t start_index_{};
  bool start_index_valid_{};
  GraphExpectation graph_expectation_;
  std::shared_ptr<const ControlledEdgeRequest> request_; std::shared_ptr<PlannerActionTransport> transport_;
  std::unique_ptr<PlannerActionExecutor> executor_; std::optional<PlannerActionExecutionResult> completion_;
  rclcpp::Client<nav2_msgs::srv::GetCostmap>::SharedPtr costmap_;
  rclcpp::Client<nav2_msgs::srv::ClearEntireCostmap>::SharedPtr clear_;
  rclcpp::Client<lifecycle_msgs::srv::GetState>::SharedPtr planner_state_;
  bool permit_used_{}; std::size_t submission_count_{}; Json audit_; Json changed_indices_ = Json::array();
};
}  // namespace

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv); auto probe = std::make_shared<Probe>(); const int code = probe->run();
  rclcpp::shutdown(); return code;
}
