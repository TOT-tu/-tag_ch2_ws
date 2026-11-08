#include "tag_ch2_ros_adapter/tag_ch2_frontier_batch_adapter.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_joint_snapshot.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_map_snapshot.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_nav2_planner_adapter.hpp"

#include <rclcpp/rclcpp.hpp>
#include <rclcpp_action/rclcpp_action.hpp>

#include <chrono>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <memory>
#include <stdexcept>

namespace tag_ch2::ros_adapter
{
using ComputePath = nav2_msgs::action::ComputePathToPose;
using GoalHandle = rclcpp_action::ClientGoalHandle<ComputePath>;

class SingleEdgeQuery final : public rclcpp::Node
{
public:
  SingleEdgeQuery() : Node("tag_ch2_single_edge_query")
  {
    if (!get_parameter("use_sim_time").as_bool()) {throw std::invalid_argument("use_sim_time=true required");}
    revision_ = declare_parameter<std::string>("required_source_revision", "");
    if (revision_.size() != 40U) {throw std::invalid_argument("required_source_revision must be full SHA");}
    mode_ = declare_parameter<std::string>("relation_mode", "robot_to_frontier");
    if (mode_ != "robot_to_frontier" && mode_ != "frontier_to_frontier") {
      throw std::invalid_argument("relation_mode must be robot_to_frontier or frontier_to_frontier");
    }
    output_ = declare_parameter<std::string>("output_directory", "/tmp/tag_ch2_b3_2_evidence");
    std::filesystem::create_directories(output_);
    deadline_s_ = declare_parameter("query_deadline_s", 10.0);
    if (!std::isfinite(deadline_s_) || deadline_s_ <= 0.0) {throw std::invalid_argument("invalid deadline");}
    FreshnessPolicy policy;
    maps_ = std::make_unique<MapSnapshotStore>(policy);
    FrontierBatchAdapterConfig config; config.accepted_source_revisions = {revision_};
    batches_ = std::make_unique<FrontierBatchStore>(config);
    action_ = rclcpp_action::create_client<ComputePath>(this, "/compute_path_to_pose");
    const auto map_topic = declare_parameter<std::string>("occupancy_topic", "/map");
    const auto cost_topic = declare_parameter<std::string>("raw_cost_topic", "/global_costmap/costmap_raw");
    const auto batch_topic = declare_parameter<std::string>("candidate_topic", "/explore/tag_ch2/frontier_batch");
    map_sub_ = create_subscription<nav_msgs::msg::OccupancyGrid>(map_topic,
      rclcpp::QoS(10).reliable().transient_local(), [this](nav_msgs::msg::OccupancyGrid::ConstSharedPtr msg) {receive_map(*msg);});
    cost_sub_ = create_subscription<nav2_msgs::msg::Costmap>(cost_topic,
      rclcpp::QoS(10).reliable().durability_volatile(), [this](nav2_msgs::msg::Costmap::ConstSharedPtr msg) {receive_cost(*msg);});
    batch_sub_ = create_subscription<frontier_exploration_ros2::msg::TagCh2FrontierBatch>(batch_topic,
      rclcpp::QoS(10).reliable().durability_volatile(), [this](frontier_exploration_ros2::msg::TagCh2FrontierBatch::ConstSharedPtr msg) {batches_->receive(*msg);});
    timer_ = create_wall_timer(std::chrono::milliseconds(100), [this]() {tick();});
  }
private:
  void receive_map(const nav_msgs::msg::OccupancyGrid & message)
  {try {maps_->receive_occupancy(message, get_clock()->now().nanoseconds());} catch (const std::exception & e) {failure_ = e.what();}}
  void receive_cost(const nav2_msgs::msg::Costmap & message)
  {try {maps_->receive_cost(message, get_clock()->now().nanoseconds());} catch (const std::exception & e) {failure_ = e.what();}}
  void tick()
  {
    if (terminal_) {return;}
    if (sent_ && std::chrono::duration<double>(std::chrono::steady_clock::now() - submitted_).count() > deadline_s_) {
      PlannerExecutionResult timeout; timeout.status = PlannerExecutionStatus::TIMEOUT;
      timeout.planner_message = "client deadline exceeded"; finish(adapt_planner_execution_result(*request_, timeout));
      if (handle_) {action_->async_cancel_goal(handle_);} return;
    }
    if (sent_) {return;}
    const auto batch = batches_->latest(); if (!batch) {return;}
    const auto capture = maps_->capture(get_clock()->now().nanoseconds()); if (!capture.snapshot) {return;}
    if (!action_->action_server_is_ready()) {return;}
    JointSnapshotBuildRequest joint;
    joint.joint_snapshot_id = 1; joint.candidate_pool_snapshot_id = 1; joint.maps = capture.snapshot; joint.batch = batch;
    joint.required_source_revision = revision_; joint.max_candidates = 12;
    joint.unified_cost = {1.0, 0.0, 0.0, EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED, 0.0, 0.0, 1e-9};
    joint.local_parameter_version = 1; joint.risk_configuration = {0.5, 65, {0.4, 0.2, 0.4}};
    joint.map_evidence.claimed_status = SourceAssociationStatus::NOT_VERIFIED;
    const auto built = build_joint_decision_snapshot(joint, workspace_);
    if (!built.snapshot || (built.status != JointSnapshotBuildStatus::VALID_MAP_ASSOCIATION_NOT_VERIFIED &&
      built.status != JointSnapshotBuildStatus::VALID)) {failure_ = built.reason; return;}
    const auto & relations = built.snapshot->candidate_pool()->relations();
    const auto found = std::find_if(relations.begin(), relations.end(), [this](const auto & edge) {
      return mode_ == "robot_to_frontier" ? edge.source_node_id == 0U : edge.source_node_id > 0U && edge.target_node_id > 0U;
    });
    if (found == relations.end()) {failure_ = "requested frozen relation type absent"; return;}
    const auto made = build_planner_query_request(built.snapshot, found->source_node_id, found->target_node_id);
    if (!made.request) {failure_ = made.reason; return;}
    request_ = std::make_shared<const PlannerQueryRequest>(*made.request); sent_ = true; submitted_ = std::chrono::steady_clock::now();
    const auto now = get_clock()->now();
    auto goal = make_compute_path_goal(*request_, static_cast<std::int32_t>(now.seconds()), now.nanoseconds() % 1000000000LL);
    rclcpp_action::Client<ComputePath>::SendGoalOptions options;
    options.goal_response_callback = [this](GoalHandle::SharedPtr handle) {
      if (terminal_) {return;} if (!handle) {PlannerExecutionResult r; r.status = PlannerExecutionStatus::PLANNER_FAILURE; r.planner_message = "action goal rejected"; finish(adapt_planner_execution_result(*request_, r)); return;} handle_ = handle;};
    options.result_callback = [this](const GoalHandle::WrappedResult & wrapped) {
      if (terminal_) {return;} Nav2ActionTerminal terminal = Nav2ActionTerminal::ABORTED;
      if (wrapped.code == rclcpp_action::ResultCode::SUCCEEDED) terminal = Nav2ActionTerminal::SUCCEEDED;
      else if (wrapped.code == rclcpp_action::ResultCode::CANCELED) terminal = Nav2ActionTerminal::CANCELED;
      std::optional<nav_msgs::msg::Path> path; std::optional<std::uint16_t> code; std::optional<double> planning;
      if (wrapped.result) {path = wrapped.result->path; code = wrapped.result->error_code; planning = wrapped.result->planning_time.sec + wrapped.result->planning_time.nanosec * 1e-9;}
      auto execution = adapt_nav2_action_result(terminal, code, path, "Nav2 action terminal", planning);
      execution.elapsed_seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - submitted_).count();
      finish(adapt_planner_execution_result(*request_, execution));};
    action_->async_send_goal(goal, options);
  }
  void finish(PlannerQueryResult result)
  {
    if (terminal_) {return;} terminal_ = true;
    std::ofstream out(std::filesystem::path(output_) / "TAG_CH2_B3_2_SINGLE_EDGE.json");
    out << "{\n\"mode\":\"" << mode_ << "\",\n\"status\":\"" << to_string(result.status)
        << "\",\n\"source_node\":" << result.identity.source_node_id << ",\n\"target_node\":" << result.identity.target_node_id
        << ",\n\"joint_snapshot_id\":" << result.identity.joint_snapshot_id << ",\n\"map_epoch\":" << result.identity.map_epoch
        << ",\n\"occupancy_content\":" << result.identity.occupancy_content_version << ",\n\"cost_content\":" << result.identity.cost_content_version
        << ",\n\"nav2_error_code\":" << result.planner_error_code
        << ",\n\"start\": [" << result.requested_start.position.x << ',' << result.requested_start.position.y << ',' << result.requested_start.yaw << ']'
        << ",\n\"goal\": [" << result.requested_goal.position.x << ',' << result.requested_goal.position.y << ',' << result.requested_goal.yaw << ']';
    if (result.path_start) {out << ",\n\"path_start\": [" << result.path_start->x << ',' << result.path_start->y << ']';}
    if (result.path_goal) {out << ",\n\"path_goal\": [" << result.path_goal->x << ',' << result.path_goal->y << ']';}
    if (result.path_polyline_length) {out << ",\n\"path_length\": " << *result.path_polyline_length;}
    if (result.heuristic_cost) {out << ",\n\"heuristic_cost\": " << *result.heuristic_cost;}
    if (result.refined_cost) {out << ",\n\"refined_cost\": " << *result.refined_cost;}
    if (result.unified_cost) {out << ",\n\"lower_bound_verified\": " << (result.unified_cost->lower_bound_verified ? "true" : "false");}
    if (result.elapsed_seconds) {out << ",\n\"client_seconds\": " << *result.elapsed_seconds;}
    if (result.nav2_planning_seconds) {out << ",\n\"nav2_planning_seconds\": " << *result.nav2_planning_seconds;}
    out << ",\n\"reason\":\"" << result.reason << "\"\n}\n";
    rclcpp::shutdown();
  }
  std::unique_ptr<MapSnapshotStore> maps_; std::unique_ptr<FrontierBatchStore> batches_; FastCorridorWorkspace workspace_;
  rclcpp_action::Client<ComputePath>::SharedPtr action_; rclcpp::Subscription<nav_msgs::msg::OccupancyGrid>::SharedPtr map_sub_;
  rclcpp::Subscription<nav2_msgs::msg::Costmap>::SharedPtr cost_sub_; rclcpp::Subscription<frontier_exploration_ros2::msg::TagCh2FrontierBatch>::SharedPtr batch_sub_; rclcpp::TimerBase::SharedPtr timer_;
  std::shared_ptr<const PlannerQueryRequest> request_; GoalHandle::SharedPtr handle_; std::chrono::steady_clock::time_point submitted_;
  std::string revision_, mode_, output_, failure_; double deadline_s_{}; bool sent_{}, terminal_{};
};
}  // namespace tag_ch2::ros_adapter
int main(int argc, char ** argv) {rclcpp::init(argc, argv); try {rclcpp::spin(std::make_shared<tag_ch2::ros_adapter::SingleEdgeQuery>());} catch (const std::exception & e) {std::cerr << e.what() << '\n'; return 1;} return 0;}
