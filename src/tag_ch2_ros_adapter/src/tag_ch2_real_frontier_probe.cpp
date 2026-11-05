#include "tag_ch2_ros_adapter/tag_ch2_frontier_probe_contract.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_map_adapter.hpp"

#include <frontier_exploration_ros2/debug/debug_analyzer.hpp>
#include <frontier_exploration_ros2/qos_utils.hpp>

#include <geometry_msgs/msg/pose.hpp>
#include <nav_msgs/msg/occupancy_grid.hpp>
#include <rclcpp/rclcpp.hpp>
#include <tf2/exceptions.h>
#include <tf2/time.h>
#include <tf2_ros/buffer.h>
#include <tf2_ros/transform_listener.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace tag_ch2::ros_adapter
{
namespace
{

std::int64_t stamp_ns(const builtin_interfaces::msg::Time & stamp)
{
  if (stamp.sec < 0 || stamp.nanosec >= 1000000000U) {
    throw std::invalid_argument("timestamp must be non-negative and normalized");
  }
  return static_cast<std::int64_t>(stamp.sec) * 1000000000LL + stamp.nanosec;
}

double yaw(const geometry_msgs::msg::Quaternion & quaternion)
{
  return std::atan2(
    2.0 * (quaternion.w * quaternion.z + quaternion.x * quaternion.y),
    1.0 - 2.0 * (quaternion.y * quaternion.y + quaternion.z * quaternion.z));
}

const char * position_source(RepresentativePositionSource source)
{
  switch (source) {
    case RepresentativePositionSource::GOAL_POINT: return "GOAL_POINT";
    case RepresentativePositionSource::CENTER_FALLBACK: return "CENTER_FALLBACK";
    case RepresentativePositionSource::INVALID_POSITION: return "INVALID_POSITION";
  }
  return "UNKNOWN";
}

const char * navigation_status(NavigationFeasibilityStatus status)
{
  switch (status) {
    case NavigationFeasibilityStatus::POSITION_VALID_PATH_NOT_VERIFIED:
      return "POSITION_VALID_PATH_NOT_VERIFIED";
    case NavigationFeasibilityStatus::INVALID_POSITION: return "INVALID_POSITION";
  }
  return "UNKNOWN";
}

bool same_optional_point(
  const std::optional<Point2d> & lhs, const std::optional<Point2d> & rhs)
{
  return lhs.has_value() == rhs.has_value() &&
         (!lhs || (lhs->x == rhs->x && lhs->y == rhs->y));
}

bool same_diagnostic(
  const ObserverCandidateDiagnostic & lhs,
  const ObserverCandidateDiagnostic & rhs)
{
  return lhs.source_index == rhs.source_index &&
         lhs.goal_validation == rhs.goal_validation &&
         lhs.center_validation == rhs.center_validation &&
         lhs.position_source == rhs.position_source &&
         lhs.navigation_status == rhs.navigation_status &&
         same_optional_point(lhs.representative_position, rhs.representative_position) &&
         lhs.observer_only_unified_cost == rhs.observer_only_unified_cost;
}

bool same_batch(const ObserverBatchDiagnostic & lhs, const ObserverBatchDiagnostic & rhs)
{
  if (lhs.formal_pool_status != rhs.formal_pool_status ||
    lhs.formal_pool_reason != rhs.formal_pool_reason ||
    lhs.candidates.size() != rhs.candidates.size())
  {
    return false;
  }
  for (std::size_t index = 0U; index < lhs.candidates.size(); ++index) {
    if (!same_diagnostic(lhs.candidates[index], rhs.candidates[index])) {
      return false;
    }
  }
  return true;
}

}  // namespace

// Passive diagnostic: subscriptions + TF lookup + file output only. No publishers,
// services, action clients, control calls, or mutable explorer state are created.
class RealFrontierProbe : public rclcpp::Node
{
public:
  RealFrontierProbe()
  : Node("tag_ch2_real_frontier_probe"),
    tf_buffer_(std::make_shared<tf2_ros::Buffer>(get_clock())),
    tf_listener_(std::make_shared<tf2_ros::TransformListener>(*tf_buffer_))
  {
    if (!get_parameter("use_sim_time").as_bool()) {
      throw std::invalid_argument("real bookstore probe requires use_sim_time=true");
    }
    read_parameters();
    open_outputs();
    create_subscriptions();
    started_ = std::chrono::steady_clock::now();
    timer_ = create_wall_timer(
      std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::duration<double>(1.0 / update_rate_hz_)),
      [this]() {tick();});
    RCLCPP_INFO(
      get_logger(),
      "passive real-frontier probe ready: map='%s' costmap='%s' local='%s'; no action clients",
      map_topic_.c_str(), costmap_topic_.c_str(), local_costmap_topic_.c_str());
  }

  bool passed() const noexcept {return passed_;}

private:
  void read_parameters()
  {
    map_topic_ = declare_parameter<std::string>("map_topic", "/map");
    costmap_topic_ = declare_parameter<std::string>(
      "costmap_topic", "/global_costmap/costmap");
    local_costmap_topic_ = declare_parameter<std::string>(
      "local_costmap_topic", "/local_costmap/costmap");
    global_frame_ = declare_parameter<std::string>("global_frame", "map");
    robot_base_frame_ = declare_parameter<std::string>("robot_base_frame", "base_footprint");

    analyzer_config_.frontier_map_optimization_enabled =
      declare_parameter("frontier_map_optimization_enabled", true);
    analyzer_config_.sigma_s = declare_parameter("sigma_s", 2.0);
    analyzer_config_.sigma_r = declare_parameter("sigma_r", 30.0);
    analyzer_config_.dilation_kernel_radius_cells =
      declare_parameter("dilation_kernel_radius_cells", 1);
    analyzer_config_.occ_threshold = declare_parameter("occ_threshold", 65);
    analyzer_config_.min_frontier_size_cells =
      declare_parameter("min_frontier_size_cells", 5);
    analyzer_config_.frontier_candidate_min_goal_distance_m =
      declare_parameter("frontier_candidate_min_goal_distance_m", 0.0);
    analyzer_config_.frontier_selection_min_distance =
      declare_parameter("frontier_selection_min_distance", 0.5);
    analyzer_config_.frontier_visit_tolerance =
      declare_parameter("frontier_visit_tolerance", 0.3);
    analyzer_config_.mrtsp_solver = declare_parameter<std::string>("mrtsp_solver", "dp");
    analyzer_config_.dp_solver_candidate_limit = static_cast<std::size_t>(
      std::max<std::int64_t>(
        1, declare_parameter<std::int64_t>("dp_solver_candidate_limit", 15)));
    analyzer_config_.dp_planning_horizon = static_cast<std::size_t>(
      std::max<std::int64_t>(
        1, declare_parameter<std::int64_t>("dp_planning_horizon", 10)));
    analyzer_config_.sensor_effective_range_m =
      declare_parameter("sensor_effective_range_m", 1.5);
    analyzer_config_.weight_distance_wd = declare_parameter("weight_distance_wd", 1.0);
    analyzer_config_.weight_gain_ws = declare_parameter("weight_gain_ws", 1.0);
    analyzer_config_.max_linear_speed_vmax =
      declare_parameter("max_linear_speed_vmax", 0.5);
    analyzer_config_.max_angular_speed_wmax =
      declare_parameter("max_angular_speed_wmax", 1.0);
    analyzer_config_.analyze_mrtsp_scores = true;
    analyzer_config_.analyze_dp_pruning = true;

    unified_cost_.distance_weight = declare_parameter(
      "observer_unified_distance_weight", analyzer_config_.weight_distance_wd);
    unified_cost_.sensor_range = declare_parameter(
      "observer_unified_sensor_range", analyzer_config_.sensor_effective_range_m);
    unified_cost_.gain_exponent = declare_parameter(
      "observer_unified_gain_exponent", analyzer_config_.weight_gain_ws);
    unified_cost_.endpoint_policy = EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED;
    unified_cost_.epsilon = declare_parameter("observer_unified_epsilon", 1.0e-9);

    observation_limit_ = static_cast<std::size_t>(
      std::max<std::int64_t>(
        1, declare_parameter<std::int64_t>("observation_count", 3)));
    update_rate_hz_ = std::clamp(declare_parameter("probe_update_rate_hz", 1.0), 0.1, 10.0);
    timeout_s_ = declare_parameter("probe_timeout_s", 30.0);
    output_directory_ = declare_parameter<std::string>(
      "output_directory", "/tmp/tag_ch2_b2_2_2_evidence");
    if (!std::isfinite(timeout_s_) || timeout_s_ <= 0.0) {
      throw std::invalid_argument("probe_timeout_s must be finite and positive");
    }
    if (map_topic_.empty() || costmap_topic_.empty() || global_frame_.empty() ||
      robot_base_frame_.empty())
    {
      throw std::invalid_argument("topics and frames must not be empty");
    }

    qos_profiles_ = frontier_exploration_ros2::resolve_topic_qos_profiles(
      declare_parameter<std::string>("map_qos_durability", "transient_local"),
      declare_parameter<std::string>("map_qos_reliability", "reliable"),
      declare_parameter("map_qos_depth", 1),
      declare_parameter<std::string>("costmap_qos_reliability", "reliable"),
      declare_parameter("costmap_qos_depth", 10),
      declare_parameter<std::string>("local_costmap_qos_reliability", "inherit"),
      declare_parameter("local_costmap_qos_depth", -1));
  }

  void open_outputs()
  {
    std::filesystem::create_directories(output_directory_);
    csv_.open(output_directory_ + "/TAG_CH2_B2_2_2_REAL_CANDIDATES.csv");
    if (!csv_) {
      throw std::runtime_error("cannot open real candidate CSV");
    }
    csv_.exceptions(std::ios::badbit | std::ios::failbit);
    csv_ << std::setprecision(17);
    csv_ << "evidence,scene,observation_id,sim_time_ns,map_stamp_ns,costmap_stamp_ns,"
            "map_width,map_height,"
            "map_resolution,map_origin_x,map_origin_y,map_yaw,robot_x,robot_y,robot_yaw,"
            "raw_frontiers,optimized_frontiers,source_index,source_id,centroid_x,centroid_y,"
            "center_x,center_y,goal_present,goal_x,goal_y,start_world_x,start_world_y,"
            "frontier_size,center_cell_x,center_cell_y,start_cell_x,start_cell_y,"
            "robot_center_distance_present,robot_center_distance_m,visible_bounds_present,"
            "visible_min_x,visible_min_y,visible_max_x,visible_max_y,source_frame,"
            "candidate_mode,suppression_status,map_generation,goal_validation,center_validation,"
            "representative_source,representative_x,representative_y,navigation_status,"
            "observer_only_unified_cost,formal_pool_status,repeat_consistent,active_selection_mode,"
            "decision_map_geometry_changed,decision_map_config_changed,decision_map_output_changed\n";
  }

  void create_subscriptions()
  {
    map_subscription_ = create_subscription<nav_msgs::msg::OccupancyGrid>(
      map_topic_, qos_profiles_.make_map_qos(qos_profiles_.map_durability),
      [this](nav_msgs::msg::OccupancyGrid::ConstSharedPtr message) {
        std::lock_guard<std::mutex> lock(mutex_);
        map_message_ = std::move(message);
      });
    costmap_subscription_ = create_subscription<nav_msgs::msg::OccupancyGrid>(
      costmap_topic_, qos_profiles_.make_costmap_qos(),
      [this](nav_msgs::msg::OccupancyGrid::ConstSharedPtr message) {
        std::lock_guard<std::mutex> lock(mutex_);
        costmap_message_ = std::move(message);
      });
    local_costmap_subscription_ = create_subscription<nav_msgs::msg::OccupancyGrid>(
      local_costmap_topic_, qos_profiles_.make_local_costmap_qos(),
      [this](nav_msgs::msg::OccupancyGrid::ConstSharedPtr message) {
        std::lock_guard<std::mutex> lock(mutex_);
        local_costmap_message_ = std::move(message);
      });
  }

  std::optional<geometry_msgs::msg::Pose> current_pose()
  {
    try {
      const auto transform = tf_buffer_->lookupTransform(
        global_frame_, robot_base_frame_, tf2::TimePointZero, tf2::durationFromSec(0.2));
      geometry_msgs::msg::Pose pose;
      pose.position.x = transform.transform.translation.x;
      pose.position.y = transform.transform.translation.y;
      pose.position.z = transform.transform.translation.z;
      pose.orientation = transform.transform.rotation;
      return pose;
    } catch (const tf2::TransformException & error) {
      RCLCPP_WARN_THROTTLE(
        get_logger(), *get_clock(), 5000, "waiting for TF %s <- %s: %s",
        global_frame_.c_str(), robot_base_frame_.c_str(), error.what());
      return std::nullopt;
    }
  }

  void tick()
  {
    if (finished_) {
      return;
    }
    if (std::chrono::duration<double>(std::chrono::steady_clock::now() - started_).count() >
      timeout_s_)
    {
      fail("timed out before collecting the requested observations");
      return;
    }

    nav_msgs::msg::OccupancyGrid::ConstSharedPtr map_message;
    nav_msgs::msg::OccupancyGrid::ConstSharedPtr costmap_message;
    nav_msgs::msg::OccupancyGrid::ConstSharedPtr local_costmap_message;
    {
      std::lock_guard<std::mutex> lock(mutex_);
      map_message = map_message_;
      costmap_message = costmap_message_;
      local_costmap_message = local_costmap_message_;
    }
    if (!map_message || !costmap_message) {
      RCLCPP_WARN_THROTTLE(
        get_logger(), *get_clock(), 5000, "waiting for map and global OccupancyGrid costmap");
      return;
    }
    const auto pose = current_pose();
    if (!pose) {
      return;
    }

    try {
      const AdaptedMap<ValidatedOccupancyGrid> adapted = adapt_occupancy_map(*map_message);
      if (adapted.metadata.frame_id != global_frame_) {
        throw std::runtime_error("map frame differs from configured global frame");
      }
      std::optional<frontier_exploration_ros2::OccupancyGrid2d> local_costmap;
      if (local_costmap_message) {
        local_costmap.emplace(*local_costmap_message);
      }
      const auto snapshot = frontier_exploration_ros2::debug::analyze_frontier_debug_snapshot(
        *pose,
        frontier_exploration_ros2::OccupancyGrid2d(*map_message),
        frontier_exploration_ros2::OccupancyGrid2d(*costmap_message),
        local_costmap,
        analyzer_config_,
        decision_map_workspace_);

      const std::int64_t now_ns = get_clock()->now().nanoseconds();
      FrozenRobotPoseInput robot;
      robot.position = {pose->position.x, pose->position.y};
      robot.yaw = yaw(pose->orientation);
      robot.frame_id = global_frame_;
      robot.timestamp_ns = now_ns;
      robot.pose_source = "TF:" + global_frame_ + "<-" + robot_base_frame_;

      const std::uint64_t observation_id = observations_ + 1U;
      const ObserverBatchDiagnostic diagnostic = diagnose_observer_candidates(
        snapshot.optimized_frontiers, adapted.grid->geometry(), global_frame_, robot,
        unified_cost_, analyzer_config_.dp_solver_candidate_limit, observation_id,
        1U, now_ns);
      const ObserverBatchDiagnostic repeat = diagnose_observer_candidates(
        snapshot.optimized_frontiers, adapted.grid->geometry(), global_frame_, robot,
        unified_cost_, analyzer_config_.dp_solver_candidate_limit, observation_id,
        1U, now_ns);
      const bool repeat_consistent = same_batch(diagnostic, repeat);
      if (!repeat_consistent) {
        throw std::logic_error("same frozen observer input produced different diagnostics");
      }
      save_observation(
        observation_id, now_ns, *map_message, *costmap_message, *pose, snapshot, diagnostic,
        repeat_consistent, adapted.grid->geometry());
      ++observations_;
      all_repeat_consistent_ = all_repeat_consistent_ && repeat_consistent;
      if (observations_ >= observation_limit_) {
        finish();
      }
    } catch (const std::exception & error) {
      fail(error.what());
    }
  }

  void save_observation(
    std::uint64_t observation_id,
    std::int64_t now_ns,
    const nav_msgs::msg::OccupancyGrid & map_message,
    const nav_msgs::msg::OccupancyGrid & costmap_message,
    const geometry_msgs::msg::Pose & robot,
    const frontier_exploration_ros2::debug::FrontierDebugSnapshot & snapshot,
    const ObserverBatchDiagnostic & batch,
    bool repeat_consistent,
    const GridGeometry & geometry)
  {
    ++formal_suppression_refusals_;
    raw_total_ += snapshot.raw_frontiers.size();
    optimized_total_ += snapshot.optimized_frontiers.size();
    robot_min_x_ = std::min(robot_min_x_, robot.position.x);
    robot_max_x_ = std::max(robot_max_x_, robot.position.x);
    robot_min_y_ = std::min(robot_min_y_, robot.position.y);
    robot_max_y_ = std::max(robot_max_y_, robot.position.y);

    for (const ObserverCandidateDiagnostic & candidate : batch.candidates) {
      const auto & source = snapshot.optimized_frontiers[candidate.source_index];
      ++candidate_rows_;
      goal_present_ += source.goal_point.has_value();
      goal_missing_ += !source.goal_point.has_value();
      goal_selected_ += candidate.position_source == RepresentativePositionSource::GOAL_POINT;
      center_fallback_ +=
        candidate.position_source == RepresentativePositionSource::CENTER_FALLBACK;
      invalid_position_ +=
        candidate.position_source == RepresentativePositionSource::INVALID_POSITION;
      frame_rejected_ += candidate.goal_validation == PositionValidationStatus::FRAME_MISMATCH ||
        candidate.center_validation == PositionValidationStatus::FRAME_MISMATCH;
      nonfinite_rejected_ += candidate.goal_validation == PositionValidationStatus::NON_FINITE ||
        candidate.center_validation == PositionValidationStatus::NON_FINITE;
      outside_rejected_ += candidate.goal_validation == PositionValidationStatus::OUTSIDE_MAP ||
        candidate.center_validation == PositionValidationStatus::OUTSIDE_MAP;

      csv_ << "REAL_ROS_VERIFIED,bookstore_static_real_observation," << observation_id
           << ',' << now_ns << ',' << stamp_ns(map_message.header.stamp) << ','
           << stamp_ns(costmap_message.header.stamp) << ','
           << geometry.width << ',' << geometry.height << ',' << geometry.resolution << ','
           << geometry.origin.x << ',' << geometry.origin.y << ',' << geometry.yaw << ','
           << robot.position.x << ',' << robot.position.y << ',' << yaw(robot.orientation) << ','
           << snapshot.raw_frontiers.size() << ',' << snapshot.optimized_frontiers.size() << ','
           << candidate.source_index << ",," << source.centroid.first << ','
           << source.centroid.second << ',' << source.center_point.first << ','
           << source.center_point.second << ',' << std::boolalpha
           << source.goal_point.has_value() << ',';
      if (source.goal_point) {
        csv_ << source.goal_point->first << ',' << source.goal_point->second;
      } else {
        csv_ << ',';
      }
      csv_ << ',' << source.start_world_point.first << ',' << source.start_world_point.second << ','
           << source.size << ',' << source.center_cell.first << ',' << source.center_cell.second << ','
           << source.start_cell.first << ',' << source.start_cell.second << ',' << std::boolalpha
           << source.robot_center_distance_m.has_value() << ',';
      if (source.robot_center_distance_m) {
        csv_ << *source.robot_center_distance_m;
      }
      csv_ << ',' << source.visible_reveal_bounds.has_value() << ',';
      if (source.visible_reveal_bounds) {
        csv_ << source.visible_reveal_bounds->min_x << ','
             << source.visible_reveal_bounds->min_y << ','
             << source.visible_reveal_bounds->max_x << ','
             << source.visible_reveal_bounds->max_y;
      } else {
        csv_ << ",,,";
      }
      csv_ << ','
           << std::quoted(global_frame_) << ",DEBUG_OBSERVER,NOT_VERIFIED,,"
           << to_string(candidate.goal_validation) << ','
           << to_string(candidate.center_validation) << ','
           << position_source(candidate.position_source) << ',';
      if (candidate.representative_position) {
        csv_ << candidate.representative_position->x << ','
             << candidate.representative_position->y;
      } else {
        csv_ << ',';
      }
      csv_ << ',' << navigation_status(candidate.navigation_status) << ',';
      if (candidate.observer_only_unified_cost) {
        csv_ << *candidate.observer_only_unified_cost;
      }
      csv_ << ',' << to_string(batch.formal_pool_status) << ',' << repeat_consistent << ','
           << std::quoted(snapshot.active_selection_mode) << ','
           << snapshot.decision_map_geometry_changed << ','
           << snapshot.decision_map_config_changed << ','
           << snapshot.decision_map_output_changed << '\n';
    }
    csv_.flush();
    RCLCPP_INFO(
      get_logger(),
      "observation=%lu raw=%lu optimized=%lu formal_pool=%s repeat=%s",
      static_cast<unsigned long>(observation_id),
      static_cast<unsigned long>(snapshot.raw_frontiers.size()),
      static_cast<unsigned long>(snapshot.optimized_frontiers.size()),
      to_string(batch.formal_pool_status), repeat_consistent ? "true" : "false");
  }

  void finish()
  {
    passed_ = observations_ == observation_limit_ && candidate_rows_ > 0U &&
      formal_suppression_refusals_ == observation_limit_ && all_repeat_consistent_;
    write_summary("completed");
    finished_ = true;
    RCLCPP_INFO(
      get_logger(), "real-frontier probe completed: passed=%s observations=%lu candidates=%lu",
      passed_ ? "true" : "false", static_cast<unsigned long>(observations_),
      static_cast<unsigned long>(candidate_rows_));
    rclcpp::shutdown();
  }

  void fail(const std::string & reason)
  {
    failure_reason_ = reason;
    passed_ = false;
    write_summary("failed");
    finished_ = true;
    RCLCPP_ERROR(get_logger(), "real-frontier probe failed: %s", reason.c_str());
    rclcpp::shutdown();
  }

  void write_summary(const char * state)
  {
    std::ofstream summary(output_directory_ + "/TAG_CH2_B2_2_2_REAL_SUMMARY.json");
    if (!summary) {
      throw std::runtime_error("cannot write real candidate summary");
    }
    const double robot_xy_span = observations_ == 0U ? 0.0 :
      std::hypot(robot_max_x_ - robot_min_x_, robot_max_y_ - robot_min_y_);
    summary << std::boolalpha
            << "{\n"
            << "  \"evidence\": \"REAL_ROS_VERIFIED\",\n"
            << "  \"scene\": \"bookstore\",\n"
            << "  \"state\": \"" << state << "\",\n"
            << "  \"passed\": " << passed_ << ",\n"
            << "  \"observer_only\": true,\n"
            << "  \"navigation_action_clients_created\": 0,\n"
            << "  \"observations\": " << observations_ << ",\n"
            << "  \"raw_frontiers_total\": " << raw_total_ << ",\n"
            << "  \"optimized_frontiers_total\": " << optimized_total_ << ",\n"
            << "  \"candidate_rows\": " << candidate_rows_ << ",\n"
            << "  \"goal_present\": " << goal_present_ << ",\n"
            << "  \"goal_missing\": " << goal_missing_ << ",\n"
            << "  \"goal_point_selected\": " << goal_selected_ << ",\n"
            << "  \"center_fallback\": " << center_fallback_ << ",\n"
            << "  \"invalid_position\": " << invalid_position_ << ",\n"
            << "  \"frame_rejected\": " << frame_rejected_ << ",\n"
            << "  \"nonfinite_rejected\": " << nonfinite_rejected_ << ",\n"
            << "  \"outside_map_rejected\": " << outside_rejected_ << ",\n"
            << "  \"formal_suppression_refusals\": " << formal_suppression_refusals_ << ",\n"
            << "  \"formal_pool_status\": \"SUPPRESSION_NOT_VERIFIED\",\n"
            << "  \"source_id\": \"MISSING_NOT_FABRICATED\",\n"
            << "  \"source_generation\": \"NOT_AVAILABLE\",\n"
            << "  \"map_candidate_binding\": \"NOT_VERIFIED\",\n"
            << "  \"same_frozen_input_repeat_consistent\": "
            << all_repeat_consistent_ << ",\n"
            << "  \"robot_xy_span_m\": " << robot_xy_span << ",\n"
            << "  \"failure_reason\": " << std::quoted(failure_reason_) << "\n"
            << "}\n";
  }

  std::string map_topic_;
  std::string costmap_topic_;
  std::string local_costmap_topic_;
  std::string global_frame_;
  std::string robot_base_frame_;
  std::string output_directory_;
  frontier_exploration_ros2::debug::DebugAnalyzerConfig analyzer_config_;
  frontier_exploration_ros2::TopicQosProfiles qos_profiles_;
  frontier_exploration_ros2::DecisionMapWorkspace decision_map_workspace_;
  UnifiedCostConfig unified_cost_;
  std::size_t observation_limit_{};
  double update_rate_hz_{};
  double timeout_s_{};
  std::shared_ptr<tf2_ros::Buffer> tf_buffer_;
  std::shared_ptr<tf2_ros::TransformListener> tf_listener_;
  std::mutex mutex_;
  nav_msgs::msg::OccupancyGrid::ConstSharedPtr map_message_;
  nav_msgs::msg::OccupancyGrid::ConstSharedPtr costmap_message_;
  nav_msgs::msg::OccupancyGrid::ConstSharedPtr local_costmap_message_;
  rclcpp::Subscription<nav_msgs::msg::OccupancyGrid>::SharedPtr map_subscription_;
  rclcpp::Subscription<nav_msgs::msg::OccupancyGrid>::SharedPtr costmap_subscription_;
  rclcpp::Subscription<nav_msgs::msg::OccupancyGrid>::SharedPtr local_costmap_subscription_;
  rclcpp::TimerBase::SharedPtr timer_;
  std::chrono::steady_clock::time_point started_;
  std::ofstream csv_;
  bool passed_{false};
  bool finished_{false};
  bool all_repeat_consistent_{true};
  std::string failure_reason_;
  std::uint64_t observations_{};
  std::uint64_t raw_total_{};
  std::uint64_t optimized_total_{};
  std::uint64_t candidate_rows_{};
  std::uint64_t goal_present_{};
  std::uint64_t goal_missing_{};
  std::uint64_t goal_selected_{};
  std::uint64_t center_fallback_{};
  std::uint64_t invalid_position_{};
  std::uint64_t frame_rejected_{};
  std::uint64_t nonfinite_rejected_{};
  std::uint64_t outside_rejected_{};
  std::uint64_t formal_suppression_refusals_{};
  double robot_min_x_{std::numeric_limits<double>::infinity()};
  double robot_max_x_{-std::numeric_limits<double>::infinity()};
  double robot_min_y_{std::numeric_limits<double>::infinity()};
  double robot_max_y_{-std::numeric_limits<double>::infinity()};
};

}  // namespace tag_ch2::ros_adapter

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  try {
    auto node = std::make_shared<tag_ch2::ros_adapter::RealFrontierProbe>();
    rclcpp::spin(node);
    const bool passed = node->passed();
    if (rclcpp::ok()) {
      rclcpp::shutdown();
    }
    return passed ? 0 : 2;
  } catch (const std::exception & error) {
    std::cerr << "tag_ch2_real_frontier_probe: " << error.what() << '\n';
    if (rclcpp::ok()) {
      rclcpp::shutdown();
    }
    return 1;
  }
}
