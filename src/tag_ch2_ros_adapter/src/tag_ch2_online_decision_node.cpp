#include "tag_ch2_ros_adapter/tag_ch2_decision_ros_bridge.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_query_configuration.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_real_decision_oracle.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_real_decision_probe_support.hpp"

#include <frontier_exploration_ros2/msg/tag_ch2_decision_request.hpp>
#include <frontier_exploration_ros2/msg/tag_ch2_decision_result.hpp>
#include <frontier_exploration_ros2/msg/tag_ch2_decision_cancel.hpp>
#include <frontier_exploration_ros2/msg/tag_ch2_frontier_batch.hpp>
#include <nav_msgs/msg/occupancy_grid.hpp>
#include <nav2_msgs/msg/costmap.hpp>
#include <rclcpp/rclcpp.hpp>
#include <nlohmann/json.hpp>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

namespace tag_ch2::ros_adapter
{

class OnlineDecisionNode final : public rclcpp::Node
{
public:
  OnlineDecisionNode()
  : Node("tag_ch2_online_decision_node")
  {
    if (!get_parameter("use_sim_time").as_bool()) {
      throw std::invalid_argument("tag_ch2 online decision requires use_sim_time=true");
    }
    source_revision_ = declare_parameter<std::string>("required_source_revision", "");
    if (source_revision_.empty()) {throw std::invalid_argument("required_source_revision is required");}
    planner_ = {declare_parameter<std::string>("planner_action_name", "/compute_path_to_pose"),
      declare_parameter<std::string>("planner_id", "GridBased"),
      declare_parameter<bool>("planner_use_start", true), "online", "tag_ch2_online_parameters", 1U};
    output_directory_ = declare_parameter<std::string>("output_directory", "");
    QueryConfigurationValues values;
    values.max_candidates = static_cast<std::size_t>(declare_parameter<std::int64_t>("max_candidates", 12));
    values.sensor_range_m = declare_parameter("sensor_range_m", 1.5);
    values.gain_exponent = declare_parameter("gain_exponent", 1.0);
    values.distance_weight = declare_parameter("distance_weight", 1.0);
    values.cost_epsilon = declare_parameter("cost_epsilon", 1.0e-9);
    values.corridor_half_width_m = declare_parameter("corridor_half_width_m", 0.5);
    values.occupied_threshold = declare_parameter("occupied_threshold", 65);
    values.risk_weight_occupied = declare_parameter("risk_weight_occupied", 0.4);
    values.risk_weight_unknown = declare_parameter("risk_weight_unknown", 0.2);
    values.risk_weight_navigation_cost = declare_parameter("risk_weight_navigation_cost", 0.4);
    values.max_candidate_map_time_delta_ns = static_cast<std::int64_t>(
      declare_parameter("max_candidate_map_time_delta_s", 2.0) * 1.0e9);
    configuration_ = make_frozen_query_configuration(values);
    run_id_ = static_cast<std::uint64_t>(declare_parameter<std::int64_t>("run_id", 1));
    planning_horizon_ = static_cast<std::size_t>(declare_parameter<std::int64_t>("planning_horizon", 4));
    decision_config_.query_budget = static_cast<std::size_t>(declare_parameter<std::int64_t>("query_budget", 3));
    decision_config_.dp_budget = static_cast<std::size_t>(declare_parameter<std::int64_t>("dp_budget", 32));
    decision_config_.phase1_alpha = declare_parameter("phase1_alpha", 0.4);
    decision_config_.horizon = planning_horizon_;
    decision_config_.max_refreezes = 0U;
    decision_config_.prepare_duration = std::chrono::duration_cast<SteadyDuration>(
      std::chrono::duration<double>(declare_parameter("prepare_timeout_s", 5.0)));
    decision_config_.cycle_duration = std::chrono::duration_cast<SteadyDuration>(
      std::chrono::duration<double>(declare_parameter("decision_cycle_duration_s", 24.0)));
    decision_config_.cost_max_age = std::chrono::duration_cast<SteadyDuration>(
      std::chrono::duration<double>(declare_parameter("cost_max_age_s", 24.0)));
    server_wait_seconds_ = declare_parameter("server_wait_timeout_s", 5.0);
    query_seconds_ = declare_parameter("query_deadline_s", 10.0);
    cleanup_seconds_ = declare_parameter("cleanup_timeout_s", 5.0);
    oracle_query_wait_seconds_ = declare_parameter("oracle_query_wait_timeout_s", 16.0);
    oracle_cleanup_wait_seconds_ = declare_parameter("oracle_cleanup_wait_timeout_s", 6.0);
    risk_max_age_ = std::chrono::duration_cast<SteadyDuration>(
      std::chrono::duration<double>(declare_parameter("risk_max_age_s", 24.0)));
    maps_ = std::make_shared<MapSnapshotStore>(FreshnessPolicy{});
    FrontierBatchAdapterConfig adapter; adapter.accepted_source_revisions = {source_revision_};
    candidates_ = std::make_shared<FrontierBatchStore>(adapter);
    auto qos = rclcpp::QoS(10); qos.reliable(); qos.durability_volatile();
    request_sub_ = create_subscription<frontier_exploration_ros2::msg::TagCh2DecisionRequest>(
      "/explore/tag_ch2/decision_request", qos,
      [this](frontier_exploration_ros2::msg::TagCh2DecisionRequest::ConstSharedPtr message) {
        handle_request(*message);
      });
    cancel_sub_ = create_subscription<frontier_exploration_ros2::msg::TagCh2DecisionCancel>(
      "/explore/tag_ch2/decision_cancel", qos,
      [this](frontier_exploration_ros2::msg::TagCh2DecisionCancel::ConstSharedPtr message) {
        handle_cancel(*message);
      });
    batch_sub_ = create_subscription<frontier_exploration_ros2::msg::TagCh2FrontierBatch>(
      "/explore/tag_ch2/frontier_batch", qos,
      [this](frontier_exploration_ros2::msg::TagCh2FrontierBatch::ConstSharedPtr message) {
        candidates_->receive(*message); latest_batch_ = *message;
      });
    occupancy_sub_ = create_subscription<nav_msgs::msg::OccupancyGrid>(
      "/map", rclcpp::QoS(10).reliable().transient_local(),
      [this](nav_msgs::msg::OccupancyGrid::ConstSharedPtr message) {
        maps_->receive_occupancy(*message, get_clock()->now().nanoseconds());
      });
    cost_sub_ = create_subscription<nav2_msgs::msg::Costmap>(
      "/global_costmap/costmap_raw", rclcpp::QoS(10).reliable(),
      [this](nav2_msgs::msg::Costmap::ConstSharedPtr message) {
        maps_->receive_cost(*message, get_clock()->now().nanoseconds());
      });
    result_pub_ = create_publisher<frontier_exploration_ros2::msg::TagCh2DecisionResult>(
      "/explore/tag_ch2/decision_result", qos);
    timer_ = create_wall_timer(std::chrono::milliseconds(25), [this]() {ros_timer_tick();});
    RCLCPP_INFO(get_logger(), "TAG_CH2 online decision node ready; query_budget=%zu", decision_config_.query_budget);
  }

  ~OnlineDecisionNode() override
  {
    if (oracle_) {oracle_->ros_request_stop(); oracle_->ros_shutdown();}
    if (worker_.joinable()) {worker_.join();}
  }

private:
  void handle_cancel(const frontier_exploration_ros2::msg::TagCh2DecisionCancel & cancel)
  {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!active_request_ || cancel.session_id != active_request_->session_id ||
      cancel.batch_id != active_request_->batch_id || cancel.decision_id != active_request_->decision_id) {
      return;
    }
    if (oracle_) {
      oracle_->ros_request_stop();
      RCLCPP_WARN(get_logger(), "TAG_CH2 online decision cancellation requested for decision %lu",
        static_cast<unsigned long>(cancel.decision_id));
    }
  }

  void handle_request(const frontier_exploration_ros2::msg::TagCh2DecisionRequest & request)
  {
    std::lock_guard<std::mutex> lock(mutex_);
    if (worker_.joinable() || active_request_ || request.decision_id == 0U ||
      request.batch_id != request.batch.batch_id || request.session_id != request.batch.session_id ||
      request.source_revision != source_revision_ || request.batch.source_revision != source_revision_ ||
      request.parameter_fingerprint != request.batch.parameters.fingerprint_fnv1a64)
    {
      publish_terminal(request, frontier_exploration_ros2::msg::TagCh2DecisionResult::STATUS_NO_VALID_DECISION,
        "REQUEST_IDENTITY_OR_SINGLE_INFLIGHT_GATE");
      return;
    }
    candidates_->receive(request.batch);
    const auto captured = maps_->capture(get_clock()->now().nanoseconds());
    const auto batch = candidates_->latest();
    if (!captured.snapshot || !batch) {
      publish_terminal(request, frontier_exploration_ros2::msg::TagCh2DecisionResult::STATUS_NO_VALID_DECISION,
        "MISSING_JOINT_SNAPSHOT");
      return;
    }
    JointSnapshotBuildRequest joint;
    joint.joint_snapshot_id = ++snapshot_id_;
    joint.candidate_pool_snapshot_id = ++pool_id_;
    joint.maps = captured.snapshot; joint.batch = batch; joint.required_source_revision = source_revision_;
    joint.max_candidates = configuration_.values.max_candidates;
    joint.unified_cost = configuration_.unified_cost; joint.local_parameter_version = configuration_.local_parameter_version;
    joint.risk_configuration = configuration_.risk_configuration;
    joint.max_candidate_map_time_delta_ns = configuration_.values.max_candidate_map_time_delta_ns;
    joint.map_evidence.claimed_status = SourceAssociationStatus::NOT_VERIFIED;
    const auto built = build_joint_decision_snapshot(joint, workspace_);
    if (!built.snapshot) {
      publish_terminal(request, frontier_exploration_ros2::msg::TagCh2DecisionResult::STATUS_NO_VALID_DECISION, built.reason);
      return;
    }
    RosFrozenDecisionRequest frozen_request;
    frozen_request.joint_snapshot = built.snapshot;
    frozen_request.run_id = run_id_;
    frozen_request.decision_id = request.decision_id;
    frozen_request.freeze_id = ++freeze_id_;
    frozen_request.planning_horizon = planning_horizon_;
    frozen_request.planner = planner_;
    frozen_request.frozen_at = std::chrono::steady_clock::now();
    const auto bundle = build_ros_frozen_decision_bundle(frozen_request);
    if (!bundle.bundle) {
      publish_terminal(request, frontier_exploration_ros2::msg::TagCh2DecisionResult::STATUS_NO_VALID_DECISION, bundle.reason);
      return;
    }
    if (observe_ros_decision_currency(*bundle.bundle, *maps_, *candidates_, configuration_.local_parameter_version,
        planner_).full.status != FullCurrencyStatus::CURRENT) {
      publish_terminal(request, frontier_exploration_ros2::msg::TagCh2DecisionResult::STATUS_NO_VALID_DECISION,
        "INITIAL_CURRENCY_NOT_CURRENT");
      return;
    }
    RealRosDecisionOracleConfig config;
    config.maps = maps_; config.candidates = candidates_; config.initial_bundle = *bundle.bundle;
    config.current_planner = planner_; config.current_local_parameter_version = configuration_.local_parameter_version;
    config.transport_action_name = planner_.action_name; config.transport = make_rclcpp_planner_action_transport(this, planner_.action_name);
    config.executor_config.server_wait_seconds = server_wait_seconds_;
    config.executor_config.query_seconds = query_seconds_;
    config.executor_config.cleanup_seconds = cleanup_seconds_;
    config.cost_admission.max_age = decision_config_.cost_max_age;
    config.cost_admission.decision_deadline = std::chrono::steady_clock::now() + decision_config_.cycle_duration;
    config.risk_admission.max_age = risk_max_age_; config.required_source_revision = source_revision_;
    config.max_candidates = configuration_.values.max_candidates;
    config.max_candidate_map_time_delta_ns = configuration_.values.max_candidate_map_time_delta_ns;
    config.query_wait_timeout = std::chrono::duration_cast<std::chrono::seconds>(
      std::chrono::duration<double>(oracle_query_wait_seconds_));
    config.cleanup_wait_timeout = std::chrono::duration_cast<std::chrono::seconds>(
      std::chrono::duration<double>(oracle_cleanup_wait_seconds_));
    oracle_ = std::make_shared<RealRosDecisionOracle>(std::move(config));
    const auto decision_id = request.decision_id;
    active_request_ = request;
    active_batch_ = request.batch;
    cleanup_requested_ = false;
    worker_done_.store(false);
    worker_ = std::thread([this, decision_id]() {
      std::optional<DecisionResult> result;
      std::string error;
      auto oracle = oracle_;
      try {result = run_decision_cycle(*oracle, decision_config_, decision_id);}
      catch (const std::exception & exc) {error = exc.what();}
      std::lock_guard<std::mutex> lock(mutex_);
      worker_result_ = std::move(result);
      worker_error_ = std::move(error);
      worker_done_.store(true);
    });
  }

  void ros_timer_tick()
  {
    auto oracle = oracle_;
    if (!oracle) {return;}
    oracle->ros_tick(std::chrono::steady_clock::now());
    if (worker_done_.load() && !cleanup_requested_) {
      oracle->ros_request_stop();
      cleanup_requested_ = true;
    }
    if (worker_done_.load() && cleanup_requested_ && oracle->ros_idle()) {
      finalize_completed_request();
    }
  }

  void finalize_completed_request()
  {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!active_request_ || !worker_done_.load() || !oracle_ || !oracle_->ros_idle()) {return;}
    const auto request = *active_request_;
    const auto result = worker_result_;
    const auto error = worker_error_;
    frontier_exploration_ros2::msg::TagCh2DecisionResult message;
    message.session_id = request.session_id; message.decision_id = request.decision_id;
    message.batch_id = request.batch_id; message.query_cleanup_confirmed = true;
    if (!result) {
      message.status = frontier_exploration_ros2::msg::TagCh2DecisionResult::STATUS_NO_VALID_DECISION;
      message.reason = error.empty() ? "NO_VALID_DECISION" : error;
    } else {
      using ResultMsg = frontier_exploration_ros2::msg::TagCh2DecisionResult;
      switch (result->selection_status) {
        case DecisionSelectionStatus::ONLINE_SELECTED: message.status = ResultMsg::STATUS_ONLINE_SELECTED; break;
        case DecisionSelectionStatus::FALLBACK_SELECTED: message.status = ResultMsg::STATUS_FALLBACK_SELECTED; break;
        case DecisionSelectionStatus::RESTART_REQUIRED: message.status = ResultMsg::STATUS_RESTART_REQUIRED; break;
        case DecisionSelectionStatus::QUERY_CLEANUP_UNCONFIRMED: message.status = ResultMsg::STATUS_QUERY_CLEANUP_UNCONFIRMED; break;
        default: message.status = ResultMsg::STATUS_NO_VALID_DECISION; break;
      }
      message.reason = std::string(to_string(result->stop_reason)) + ":" + to_string(result->terminal_stage) +
        (result->reason.empty() ? "" : (":" + result->reason));
      message.submitted_queries = result->submitted_q;
      message.matrix_revision = result->final_matrix_revision.value_or(0U);
      if (result->selected_first && *result->selected_first > 0U &&
        *result->selected_first <= request.source_indices.size() &&
        request.source_indices[*result->selected_first - 1U] < request.batch.candidates.size()) {
        const auto sequence_index = *result->selected_first - 1U;
        const auto & selected = request.batch.candidates[request.source_indices[sequence_index]];
        message.selected_source_index = selected.source_index;
        message.selected_sequence_index = static_cast<std::uint32_t>(sequence_index);
        if (selected.has_goal_point) {
          message.selected_goal.header.frame_id = request.batch.header.frame_id;
          message.selected_goal.header.stamp = request.batch.header.stamp;
          message.selected_goal.pose.position.x = selected.goal_point.x;
          message.selected_goal.pose.position.y = selected.goal_point.y;
          message.selected_goal.pose.orientation.w = 1.0;
        } else {message.status = ResultMsg::STATUS_NO_VALID_DECISION;}
      }
    }
    if (worker_.joinable()) {worker_.join();}
    oracle_->ros_shutdown();
    result_pub_->publish(message);
    write_audit(request, message, message.reason);
    active_request_.reset(); active_batch_.reset(); worker_result_.reset(); worker_error_.clear();
    cleanup_requested_ = false; oracle_.reset(); worker_done_.store(false);
  }

  void publish_terminal(const frontier_exploration_ros2::msg::TagCh2DecisionRequest & request, std::uint8_t status, const std::string & reason)
  {
    frontier_exploration_ros2::msg::TagCh2DecisionResult message;
    message.session_id = request.session_id; message.decision_id = request.decision_id; message.batch_id = request.batch_id;
    message.status = status; message.reason = reason; message.query_cleanup_confirmed = oracle_ ? oracle_->ros_idle() : true;
    result_pub_->publish(message);
    write_audit(request, message, reason);
  }

  void write_audit(
    const frontier_exploration_ros2::msg::TagCh2DecisionRequest & request,
    const frontier_exploration_ros2::msg::TagCh2DecisionResult & result,
    const std::string & detail)
  {
    if (output_directory_.empty()) {return;}
    try {
      std::filesystem::create_directories(output_directory_);
      const auto path = std::filesystem::path(output_directory_) /
        ("decision_" + std::to_string(request.decision_id) + ".json");
      nlohmann::json audit = {
        {"session_id", request.session_id}, {"batch_id", request.batch_id},
        {"decision_id", request.decision_id}, {"status", result.status},
        {"reason", detail}, {"selected_source_index", result.selected_source_index},
        {"submitted_queries", result.submitted_queries}, {"matrix_revision", result.matrix_revision},
        {"query_cleanup_confirmed", result.query_cleanup_confirmed}};
      std::ofstream out(path);
      out << audit.dump(2) << '\n';
    } catch (const std::exception & error) {
      RCLCPP_ERROR(get_logger(), "Failed to write TAG_CH2 online audit: %s", error.what());
    }
  }

  std::string source_revision_; std::string output_directory_; PlannerConfigurationIdentity planner_;
  double server_wait_seconds_{5.0}, query_seconds_{10.0}, cleanup_seconds_{5.0};
  double oracle_query_wait_seconds_{16.0}, oracle_cleanup_wait_seconds_{6.0};
  QueryConfigurationValues values_; FrozenQueryConfiguration configuration_;
  DecisionCycleConfig decision_config_; std::size_t planning_horizon_{4U};
  std::uint64_t run_id_{1U}, snapshot_id_{0U}, pool_id_{0U}, freeze_id_{0U};
  SteadyDuration risk_max_age_{}; FastCorridorWorkspace workspace_;
  std::shared_ptr<MapSnapshotStore> maps_; std::shared_ptr<FrontierBatchStore> candidates_;
  std::shared_ptr<RealRosDecisionOracle> oracle_; std::thread worker_; std::mutex mutex_;
  std::atomic<bool> worker_done_{false};
  bool cleanup_requested_{false};
  std::optional<frontier_exploration_ros2::msg::TagCh2DecisionRequest> active_request_;
  std::optional<frontier_exploration_ros2::msg::TagCh2FrontierBatch> active_batch_;
  std::optional<DecisionResult> worker_result_;
  std::string worker_error_;
  std::optional<frontier_exploration_ros2::msg::TagCh2FrontierBatch> latest_batch_;
  rclcpp::Subscription<frontier_exploration_ros2::msg::TagCh2DecisionRequest>::SharedPtr request_sub_;
  rclcpp::Subscription<frontier_exploration_ros2::msg::TagCh2DecisionCancel>::SharedPtr cancel_sub_;
  rclcpp::Subscription<frontier_exploration_ros2::msg::TagCh2FrontierBatch>::SharedPtr batch_sub_;
  rclcpp::Subscription<nav_msgs::msg::OccupancyGrid>::SharedPtr occupancy_sub_;
  rclcpp::Subscription<nav2_msgs::msg::Costmap>::SharedPtr cost_sub_;
  rclcpp::Publisher<frontier_exploration_ros2::msg::TagCh2DecisionResult>::SharedPtr result_pub_;
  rclcpp::TimerBase::SharedPtr timer_;
};

}  // namespace tag_ch2::ros_adapter

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  try {rclcpp::spin(std::make_shared<tag_ch2::ros_adapter::OnlineDecisionNode>());}
  catch (const std::exception & exc) {std::cerr << "tag_ch2_online_decision_node: " << exc.what() << std::endl; rclcpp::shutdown(); return 1;}
  rclcpp::shutdown(); return 0;
}
