// C2-2 reference-only ComputePathToPose runner.  Its only mutating operation
// is the audited ClearEntireCostmap recovery service after a confirmed action
// terminal.  It never subscribes to formal candidates or calls Admission/DP.
#include "tag_ch2_ros_adapter/tag_ch2_planner_action_executor.hpp"

#include <lifecycle_msgs/srv/get_state.hpp>
#include <nav2_msgs/srv/clear_entire_costmap.hpp>
#include <nav2_msgs/srv/get_costmap.hpp>
#include <nlohmann/json.hpp>
#include <rclcpp/rclcpp.hpp>

#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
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
  }

  int run()
  {
    try {
      load_request();
      costmap_ = create_client<nav2_msgs::srv::GetCostmap>("/reference/global_costmap/get_costmap");
      clear_ = create_client<nav2_msgs::srv::ClearEntireCostmap>(
        "/reference/global_costmap/clear_entirely_global_costmap");
      planner_state_ = create_client<lifecycle_msgs::srv::GetState>("/reference/planner_server/get_state");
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
      if (!completion_) {executor_->request_stop(Clock::now()); throw std::runtime_error("bounded action loop deadline");}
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
    request_ = std::move(request);
    audit_ = {{"schema", "c2_2_controlled_query_audit_v1"}, {"problem_id", request_->problem_id},
      {"reference_context_id", request_->reference_context_id}, {"query_id", query_id_},
      {"source_node_id", request_->source_node_id}, {"target_node_id", request_->target_node_id},
      {"submission_count", 0}, {"status", "STOP_INVALID"}};
  }

  std::vector<unsigned char> current_costmap()
  {
    const auto response = call<nav2_msgs::srv::GetCostmap>(costmap_,
      std::make_shared<nav2_msgs::srv::GetCostmap::Request>(), "get_costmap");
    return response->map.data;
  }

  PlannerActionSubmissionDecision consume_permit(const ControlledEdgeRequest & request)
  {
    if (permit_used_) {return {false, PlannerQueryStatus::STALE, "BaselinePermit already consumed"};}
    const auto state = call<lifecycle_msgs::srv::GetState>(planner_state_,
      std::make_shared<lifecycle_msgs::srv::GetState::Request>(), "planner get_state");
    if (state->current_state.id != 3U) {return {false, PlannerQueryStatus::STALE, "planner is not ACTIVE"};}
    const auto observed = current_costmap();
    const bool equal = observed == baseline_;
    audit_["baseline_before_submit"] = {{"equal", equal}, {"observed_bytes", observed.size()},
      {"baseline_bytes", baseline_.size()}, {"reference_context_id", request.reference_context_id}};
    if (!equal) {return {false, PlannerQueryStatus::STALE, "H0 Costmap mismatch before submit"};}
    permit_used_ = true;
    return {};
  }

  void post_and_restore()
  {
    const auto post = current_costmap();
    audit_["post_query_costmap"] = {{"equal_h0", post == baseline_}, {"changed_cell_count", changed(post)},
      {"changed_indices", changed_indices_}};
    const auto response = call<nav2_msgs::srv::ClearEntireCostmap>(clear_,
      std::make_shared<nav2_msgs::srv::ClearEntireCostmap::Request>(),
      "clear_entirely_global_costmap");
    (void)response;
    std::this_thread::sleep_for(std::chrono::duration<double>(get_parameter("restore_wait_seconds").as_double()));
    const auto restored1 = current_costmap();
    std::this_thread::sleep_for(std::chrono::duration<double>(get_parameter("restore_wait_seconds").as_double()));
    const auto restored2 = current_costmap();
    const bool ok = restored1 == baseline_ && restored2 == baseline_;
    audit_["restore"] = {{"service_called", true}, {"first_equal_h0", restored1 == baseline_},
      {"second_equal_h0", restored2 == baseline_}, {"first_changed_cell_count", changed(restored1)},
      {"second_changed_cell_count", changed(restored2)}};
    if (!ok) {stop_invalid_("RESTORE_SERVICE_SUCCESS_BUT_BASELINE_MISMATCH"); return;}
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
  Json action_json(const PlannerActionExecutionResult & value) const
  {
    Json goal_accepted = value.goal_accepted ? Json(*value.goal_accepted) : Json(nullptr);
    return Json{{"submission", to_string(value.submission)}, {"state", to_string(value.state)},
      {"source", to_string(value.source)}, {"goal_sent", value.goal_sent}, {"goal_accepted", goal_accepted},
      {"action_terminal_confirmed", value.action_terminal_confirmed}, {"status", to_string(value.status)},
      {"raw_action_terminal", value.execution.raw_action_terminal}, {"planner_error_code", value.execution.planner_error_code}, {"planner_message", value.execution.planner_message},
      {"cleanup", static_cast<int>(value.cleanup)}, {"reason", value.reason}};
  }
  void stop_invalid_(const std::string & reason) {audit_["status"] = "STOP_INVALID"; audit_["failure_reason"] = reason;}
  void write_audit() {audit_["submission_count"] = submission_count_; std::ofstream(audit_file_) << std::setw(2) << audit_ << '\n';}

  std::string baseline_file_, audit_file_; std::vector<unsigned char> baseline_; std::uint64_t query_id_{};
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
