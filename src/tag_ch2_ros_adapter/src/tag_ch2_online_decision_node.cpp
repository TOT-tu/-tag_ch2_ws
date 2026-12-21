#include "tag_ch2_matrix_start.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_decision_ros_bridge.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_query_configuration.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_real_decision_oracle.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_raw_costmap_pair_observer.hpp"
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
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <system_error>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <utility>

namespace tag_ch2::ros_adapter
{

#ifdef TAG_CH2_ONLINE_DECISION_TEST_SEAM
// These symbols are supplied only by the deterministic integration test
// target.  The production target never sees this seam or its synchronization
// state.
std::function<void(std::size_t)> tag_ch2_test_before_currency_observation();
std::function<void()> tag_ch2_test_before_initial_freeze();
std::function<void(const std::shared_ptr<MapSnapshotStore> &)> tag_ch2_test_before_initial_currency_observation();
std::shared_ptr<rclcpp::Node> tag_ch2_test_make_online_decision_node(
  const rclcpp::NodeOptions & options);

namespace
{
std::function<std::shared_ptr<PlannerActionTransport>()> g_test_transport_factory;
std::function<bool(std::uint64_t)> g_test_before_finalize_publish;
}  // namespace

void tag_ch2_test_set_planner_transport_factory(
  std::function<std::shared_ptr<PlannerActionTransport>()> factory)
{
  g_test_transport_factory = std::move(factory);
}

void tag_ch2_test_set_before_finalize_publish(
  std::function<bool(std::uint64_t)> hook)
{
  g_test_before_finalize_publish = std::move(hook);
}
#endif

namespace
{
void write_atomic_text_file(const std::filesystem::path & path, const std::string & payload)
{
  const auto temporary = path.parent_path() /
    (path.filename().string() + ".tmp." +
    std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  {
    std::ofstream out(temporary, std::ios::out | std::ios::trunc);
    if (!out.is_open()) {throw std::runtime_error("unable to open temporary audit file");}
    out << payload;
    out.flush();
    if (!out.good()) {throw std::runtime_error("audit temporary write failed");}
    out.close();
    if (!out.good()) {throw std::runtime_error("audit temporary close failed");}
  }
  std::error_code error;
  std::filesystem::rename(temporary, path, error);
  if (error) {
    std::error_code cleanup_error;
    std::filesystem::remove(temporary, cleanup_error);
    throw std::system_error(error, "atomic audit replace failed");
  }
}

bool has_reason_token(const std::string & reason, const std::string & token)
{
  std::size_t offset = reason.find(token);
  while (offset != std::string::npos) {
    const bool left_boundary = offset == 0U || reason[offset - 1U] == ':' ||
      reason[offset - 1U] == '(' || reason[offset - 1U] == ' ';
    const std::size_t end = offset + token.size();
    const bool right_boundary = end == reason.size() || reason[end] == ':' ||
      reason[end] == ')' || reason[end] == ' ';
    if (left_boundary && right_boundary) {return true;}
    offset = reason.find(token, offset + 1U);
  }
  return false;
}

const char * representative_position_source_string(RepresentativePositionSource src) noexcept
{
  switch (src) {
    case RepresentativePositionSource::GOAL_POINT: return "GOAL_POINT";
    case RepresentativePositionSource::CENTER_FALLBACK: return "CENTER_FALLBACK";
    case RepresentativePositionSource::INVALID_POSITION: return "INVALID_POSITION";
  }
  return "UNKNOWN";
}

const char * suppression_status_string(SuppressionFilterStatus status) noexcept
{
  switch (status) {
    case SuppressionFilterStatus::CONFIRMED_FILTERED: return "CONFIRMED_FILTERED";
    case SuppressionFilterStatus::NOT_VERIFIED: return "NOT_VERIFIED";
  }
  return "UNKNOWN";
}

nlohmann::json finite_json_value(double value)
{
  return std::isfinite(value) ? nlohmann::json(value) : nlohmann::json(nullptr);
}

const char * finite_status_str(double value) noexcept
{
  return std::isfinite(value) ? "FINITE" : "NONFINITE";
}

nlohmann::json point2d_json(const Point2d & pt)
{
  return {
    {"x", finite_json_value(pt.x)},
    {"x_status", finite_status_str(pt.x)},
    {"y", finite_json_value(pt.y)},
    {"y_status", finite_status_str(pt.y)}
  };
}

nlohmann::json optional_point2d_json(const std::optional<Point2d> & pt)
{
  if (!pt.has_value()) {
    return {
      {"present", false},
      {"x", nullptr}, {"x_status", "MISSING"},
      {"y", nullptr}, {"y_status", "MISSING"}
    };
  }
  return {
    {"present", true},
    {"x", finite_json_value(pt->x)},
    {"x_status", finite_status_str(pt->x)},
    {"y", finite_json_value(pt->y)},
    {"y_status", finite_status_str(pt->y)}
  };
}

template<typename T>
nlohmann::json optional_json(const std::optional<T> & value)
{
  return value.has_value() ? nlohmann::json(*value) : nlohmann::json(nullptr);
}

nlohmann::json build_candidate_pool_pre_truncation_json(
  std::uint64_t run_id,
  const frontier_exploration_ros2::msg::TagCh2DecisionRequest & request,
  std::uint64_t final_freeze_id,
  std::size_t configured_max_candidates,
  const std::shared_ptr<const JointDecisionSnapshot> & joint_snapshot)
{
  nlohmann::json out = {
    {"schema", "tag_ch2_candidate_pool_pre_truncation_v1"},
    {"coverage_scope", "ALGORITHM_PRE_TRUNCATION_AFTER_EXPLORER_SUPPRESSION"},
    {"run_id", run_id},
    {"session_id", request.session_id},
    {"decision_id", request.decision_id},
    {"batch_id", request.batch_id},
    {"final_freeze_id", final_freeze_id},
    {"index_bases", {
      {"source_index_base", 0U},
      {"pre_sort_position_base", 0U},
      {"sorted_rank_base", 1U},
      {"prefilter_rank_base", 1U},
      {"pooled_candidate_id_base", 1U}
    }}
  };

  if (!joint_snapshot || !joint_snapshot->candidate_pool() ||
    joint_snapshot->candidate_pool()->batch_metadata().batch_id != request.batch_id)
  {
    out["snapshot_status"] = "SNAPSHOT_MISSING";
    out["joint_snapshot_id"] = nullptr;
    out["candidate_pool_snapshot_id"] = nullptr;
    out["map_frame_id"] = request.batch.header.frame_id;
    out["map_association_status"] = "NOT_VERIFIED";
    out["map_snapshot_id"] = nullptr;
    out["occupancy_content_version"] = nullptr;
    out["cost_content_version"] = nullptr;
    out["map_epoch"] = nullptr;
    out["source_kind_label"] = request.batch.source_kind;
    out["suppression_status"] = "NOT_VERIFIED";
    out["robot_position"] = point2d_json({request.robot_pose.position.x, request.robot_pose.position.y});
    out["received_count"] = request.candidates.size();
    out["rejected_count"] = nullptr;
    out["valid_count_before_truncation_n"] = nullptr;
    out["max_candidates_limit"] = configured_max_candidates;
    out["pooled_count_m"] = 0U;
    out["truncated_count"] = nullptr;
    out["truncation_applied"] = false;
    out["valid_candidates"] = nlohmann::json::array();
    out["rejected_candidates"] = nlohmann::json::array();
    return out;
  }

  const auto & pool = *joint_snapshot->candidate_pool();
  const auto & normalized = pool.normalized_candidates();
  const auto & rejected = pool.rejected_candidates();
  const auto & pooled = pool.candidates();
  const std::size_t valid_n = normalized.size();
  const std::size_t pooled_m = pooled.size();
  const std::size_t truncated_count = valid_n > pooled_m ? (valid_n - pooled_m) : 0U;
  const auto & map_assoc = pool.map_association();

  out["snapshot_status"] = pooled_m == 0U ? "EMPTY_POOL" : "AVAILABLE";
  out["joint_snapshot_id"] = joint_snapshot->snapshot_id();
  out["candidate_pool_snapshot_id"] = pool.snapshot_id();
  out["map_frame_id"] = pool.map_frame_id();
  out["map_association_status"] = to_string(map_assoc.status);
  out["map_snapshot_id"] = optional_json(map_assoc.map_snapshot_id);
  out["occupancy_content_version"] = optional_json(map_assoc.occupancy_content_version);
  out["cost_content_version"] = optional_json(map_assoc.cost_content_version);
  out["map_epoch"] = optional_json(map_assoc.epoch);
  out["source_kind_label"] = pool.batch_metadata().source_kind_label;
  out["suppression_status"] = suppression_status_string(pool.batch_metadata().suppression_status);
  out["robot_position"] = point2d_json(pool.robot_pose().position);
  out["received_count"] = valid_n + rejected.size();
  out["rejected_count"] = rejected.size();
  out["valid_count_before_truncation_n"] = valid_n;
  out["max_candidates_limit"] = pool.max_candidates();
  out["pooled_count_m"] = pooled_m;
  out["truncated_count"] = truncated_count;
  out["truncation_applied"] = valid_n > pooled_m;
  out["active_sorting_parameters"] = {
    {"distance_weight", finite_json_value(pool.unified_cost().distance_weight)},
    {"gain_exponent", finite_json_value(pool.unified_cost().gain_exponent)},
    {"sensor_range_m", finite_json_value(pool.unified_cost().sensor_range)},
    {"candidate_gain_exponent", finite_json_value(pool.candidate_gain_exponent())}
  };

  nlohmann::json valid_arr = nlohmann::json::array();
  for (std::size_t idx = 0U; idx < valid_n; ++idx) {
    const auto & nc = normalized[idx];
    const bool admitted = nc.admitted_to_pool;
    nlohmann::json item = {
      {"source_index", nc.source.source_index},
      {"pre_suppression_source_index", optional_json(nc.source.pre_suppression_source_index)},
      {"source_id", optional_json(nc.source.source_id)},
      {"pre_sort_position", nc.pre_sort_position},
      {"sorted_rank", nc.sorted_position + 1U},
      {"prefilter_rank", nc.prefilter_rank},
      {"frontier_size", nc.source.frontier_size},
      {"centroid", point2d_json(nc.source.centroid)},
      {"center_point", point2d_json(nc.source.center_point)},
      {"goal_point", optional_point2d_json(nc.source.goal_point)},
      {"representative_position", point2d_json(nc.representative_position)},
      {"representative_position_source", representative_position_source_string(nc.position_source)},
      {"euclidean_distance_m", finite_json_value(nc.robot_distance)},
      {"euclidean_distance_m_status", finite_status_str(nc.robot_distance)},
      {"sorting_cost", finite_json_value(nc.heuristic_start_cost)},
      {"sorting_cost_status", finite_status_str(nc.heuristic_start_cost)},
      {"prefilter_score", finite_json_value(nc.prefilter_score)},
      {"prefilter_score_status", finite_status_str(nc.prefilter_score)},
      {"admitted_to_pool", admitted},
      {"pooled_candidate_id", optional_json(nc.pooled_candidate_id)},
      {"exclusion_reason", admitted ? "NONE" : "TRUNCATED_BY_MAX_CANDIDATES"}
    };
    valid_arr.push_back(std::move(item));
  }
  out["valid_candidates"] = std::move(valid_arr);

  nlohmann::json rej_arr = nlohmann::json::array();
  for (const auto & rc : rejected) {
    nlohmann::json item = {
      {"source_index", rc.source.source_index},
      {"pre_suppression_source_index", optional_json(rc.source.pre_suppression_source_index)},
      {"source_id", optional_json(rc.source.source_id)},
      {"frontier_size", rc.source.frontier_size},
      {"centroid", point2d_json(rc.source.centroid)},
      {"center_point", point2d_json(rc.source.center_point)},
      {"goal_point", optional_point2d_json(rc.source.goal_point)},
      {"goal_validation", to_string(rc.goal_validation)},
      {"center_validation", to_string(rc.center_validation)},
      {"rejection_reason", to_string(rc.reason)},
      {"detail", rc.detail}
    };
    rej_arr.push_back(std::move(item));
  }
  out["rejected_candidates"] = std::move(rej_arr);
  return out;
}

bool refresh_reason(const std::string & reason)
{
  return has_reason_token(reason, "INPUT_REFRESH_REQUIRED") ||
    has_reason_token(reason, "RECOVERABLE_RAW_COST_CHANGE") ||
    has_reason_token(reason, "INITIAL_CURRENCY_INPUT_REFRESH_REQUIRED");
}

tag_ch2::QuerySelectionPolicy parse_selection_policy(const std::string & value)
{
  if (value == "FULL_PLANCOST_DP_V1") {return tag_ch2::QuerySelectionPolicy::FULL_PLANCOST_DP_V1;}
  if (value == "FULL_PLANCOST_DA_V1") {return tag_ch2::QuerySelectionPolicy::FULL_PLANCOST_DA_V1;}
  if (value == "FULL_PLANCOST_DIRECTION_V1") {return tag_ch2::QuerySelectionPolicy::FULL_PLANCOST_DIRECTION_V1;}
  if (value == "FULL_PLANCOST_DA_DIRECTION_V1") {
    return tag_ch2::QuerySelectionPolicy::FULL_PLANCOST_DA_DIRECTION_V1;
  }
  throw std::invalid_argument("unsupported tag_ch2_selection_strategy: " + value);
}

bool is_full_plancost_policy(tag_ch2::QuerySelectionPolicy policy)
{
  return policy == tag_ch2::QuerySelectionPolicy::FULL_PLANCOST_DP_V1 ||
    policy == tag_ch2::QuerySelectionPolicy::FULL_PLANCOST_DA_V1 ||
    policy == tag_ch2::QuerySelectionPolicy::FULL_PLANCOST_DIRECTION_V1 ||
    policy == tag_ch2::QuerySelectionPolicy::FULL_PLANCOST_DA_DIRECTION_V1;
}
}

#ifndef TAG_CH2_BUILD_SOURCE_REVISION
#define TAG_CH2_BUILD_SOURCE_REVISION "UNKNOWN"
#endif

class OnlineDecisionNode final : public rclcpp::Node
{
public:
  explicit OnlineDecisionNode(const rclcpp::NodeOptions & options = rclcpp::NodeOptions())
  : Node("tag_ch2_online_decision_node", options)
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
    // Read-only audit switch for deterministic A/B equivalence checks.  It
    // controls serialization only; Currency qualification and decision state
    // are always computed identically.
    currency_observability_enabled_ = declare_parameter<bool>(
      "currency_observability_enabled", true);
    lightweight_raw_cost_currency_enabled_ = declare_parameter<bool>(
      "lightweight_raw_cost_currency_enabled", false);
    raw_costmap_pair_observability_enabled_ = declare_parameter<bool>(
      "raw_costmap_pair_observability_enabled", false);
    QueryConfigurationValues values;
    values.max_candidates = static_cast<std::size_t>(declare_parameter<std::int64_t>("max_candidates", 12));
    values.sensor_range_m = declare_parameter("sensor_range_m", 1.5);
    values.gain_exponent = declare_parameter("gain_exponent", 1.0);
    values.candidate_gain_exponent = declare_parameter("candidate_gain_exponent", 0.0);
    values.distance_weight = declare_parameter("distance_weight", 1.0);
    values.cost_epsilon = declare_parameter("cost_epsilon", 1.0e-9);
    values.corridor_half_width_m = declare_parameter("corridor_half_width_m", 0.5);
    values.occupied_threshold = declare_parameter("occupied_threshold", 65);
    values.risk_weight_occupied = declare_parameter("risk_weight_occupied", 0.4);
    values.risk_weight_unknown = declare_parameter("risk_weight_unknown", 0.2);
    values.risk_weight_navigation_cost = declare_parameter("risk_weight_navigation_cost", 0.4);
    values.max_candidate_map_time_delta_ns = static_cast<std::int64_t>(
      declare_parameter("max_candidate_map_time_delta_s", 2.0) * 1.0e9);
    values.reserve_largest_frontier = declare_parameter("reserve_largest_frontier", false);
    values.da_direction_gate = declare_parameter("da_direction_gate", false);
    configuration_ = make_frozen_query_configuration(values);
    strategy_name_ = declare_parameter<std::string>(
      "tag_ch2_selection_strategy", "two_stage_ours");
    decision_config_.query_selection_policy = parse_selection_policy(strategy_name_);
    full_plancost_mode_ = is_full_plancost_policy(decision_config_.query_selection_policy);
    decision_config_.full_plancost_rolling_decision = full_plancost_mode_;
    if (full_plancost_mode_ &&
      (std::abs(values.distance_weight - 1.0) > 1.0e-12 ||
      std::abs(values.sensor_range_m) > 1.0e-12 ||
      std::abs(values.gain_exponent) > 1.0e-12)) {
      throw std::invalid_argument(
        "FULL_PLANCOST strategies require distance_weight=1, sensor_range_m=0, gain_exponent=0");
    }
    if (decision_config_.query_selection_policy !=
      tag_ch2::QuerySelectionPolicy::FULL_PLANCOST_DA_DIRECTION_V1 &&
      std::abs(values.candidate_gain_exponent) > 1.0e-12)
    {
      throw std::invalid_argument(
        "candidate_gain_exponent is only supported for FULL_PLANCOST_DA_DIRECTION_V1");
    }
    run_id_ = static_cast<std::uint64_t>(declare_parameter<std::int64_t>("run_id", 1));
    const auto declared_planning_horizon = declare_parameter<std::int64_t>(
      "planning_horizon", full_plancost_mode_ ? 3 : 4);
    if (declared_planning_horizon <= 0) {
      throw std::invalid_argument("planning_horizon must be strictly positive");
    }
    planning_horizon_ = static_cast<std::size_t>(declared_planning_horizon);
    decision_config_.query_budget = static_cast<std::size_t>(declare_parameter<std::int64_t>("query_budget", 3));
    episode_query_budget_ = static_cast<std::size_t>(declare_parameter<std::int64_t>("episode_query_budget", 45));
    const auto full_episode_budget = static_cast<std::size_t>(declare_parameter<std::int64_t>(
      "full_plancost_episode_query_budget", 0));
    const auto full_max_decisions = static_cast<std::size_t>(declare_parameter<std::int64_t>(
      "full_plancost_max_decision_requests", 15));
    if (full_plancost_mode_) {
      episode_query_budget_ = full_episode_budget != 0U ? full_episode_budget :
        values.max_candidates * values.max_candidates * std::max<std::size_t>(1U, full_max_decisions);
    }
    decision_config_.dp_budget = static_cast<std::size_t>(declare_parameter<std::int64_t>("dp_budget", 32));
    decision_config_.phase1_alpha = declare_parameter("phase1_alpha", 0.4);
    decision_config_.relative_cost_slack = declare_parameter("relative_cost_slack", 0.1);
    decision_config_.orientation_weight = declare_parameter("orientation_weight", 0.2);
    decision_config_.path_tangent = declare_parameter("path_tangent", false);
    decision_config_.reverse_guard = declare_parameter("reverse_guard", false);
    decision_config_.da_direction_gate = values.da_direction_gate;
    if (((values.da_direction_gate || values.reserve_largest_frontier) &&
      strategy_name_ != "FULL_PLANCOST_DA_DIRECTION_V1") ||
      (values.reserve_largest_frontier && values.candidate_gain_exponent != 0.0) ||
      (values.da_direction_gate && !decision_config_.path_tangent))
    {
      throw std::invalid_argument("incompatible V645 decision options");
    }
    decision_config_.horizon = planning_horizon_;
    // Observation of the pre-existing fixed budget; nonzero remains forbidden.
    rcl_interfaces::msg::ParameterDescriptor refreeze_descriptor;
    refreeze_descriptor.read_only = true;
    if (declare_parameter<std::int64_t>("max_refreezes", 0, refreeze_descriptor) != 0) {
      throw std::invalid_argument("online max_refreezes is fixed at zero");
    }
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
    candidate_adapter_config_.accepted_source_revisions = {source_revision_};
    candidates_ = std::make_shared<FrontierBatchStore>(candidate_adapter_config_);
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
        if (oracle_) {
          oracle_->ros_receive_candidates(*message);
        } else {
          candidates_->receive(*message);
        }
        latest_batch_ = *message;
      });
    occupancy_sub_ = create_subscription<nav_msgs::msg::OccupancyGrid>(
      "/map", rclcpp::QoS(10).reliable().transient_local(),
      [this](nav_msgs::msg::OccupancyGrid::ConstSharedPtr message) {
        const auto previous = full_plancost_mode_ ? maps_->observe().occupancy : nullptr;
        if (oracle_) {
          oracle_->ros_receive_occupancy(*message, get_clock()->now().nanoseconds(),
            std::chrono::steady_clock::now());
        } else {
          maps_->receive_occupancy(*message, get_clock()->now().nanoseconds());
        }
        if (previous) {
          const auto current = maps_->observe().occupancy;
          if (current && previous->epoch == current->epoch &&
            previous->metadata.frame_id == current->metadata.frame_id &&
            !grid_geometry_exactly_equal(previous->grid->geometry(), current->grid->geometry()))
          {
            matrix_start_.note_change(current->received_steady_time, current->epoch);
          }
        }
      });
    cost_sub_ = create_subscription<nav2_msgs::msg::Costmap>(
      "/global_costmap/costmap_raw", rclcpp::QoS(10).reliable(),
      [this](nav2_msgs::msg::Costmap::ConstSharedPtr message) {
        if (oracle_) {
          oracle_->ros_receive_cost(*message, get_clock()->now().nanoseconds(),
            std::chrono::steady_clock::now());
        } else {
          maps_->receive_cost(*message, get_clock()->now().nanoseconds());
        }
      });
    result_pub_ = create_publisher<frontier_exploration_ros2::msg::TagCh2DecisionResult>(
      "/explore/tag_ch2/decision_result", qos);
    rcl_jump_threshold_t jump_threshold{};
    jump_threshold.on_clock_change = false;
    jump_threshold.min_backward.nanoseconds = -1;
    jump_handler_ = get_clock()->create_jump_callback(nullptr,
      [this](const rcl_time_jump_t &) {
        if (oracle_) {oracle_->ros_notify_time_reset();} else {maps_->notify_time_reset();}
      }, jump_threshold);
    timer_ = create_wall_timer(std::chrono::milliseconds(25), [this]() {ros_timer_tick();});
    RCLCPP_INFO(get_logger(),
      "TAG_CH2 online decision node ready; query_budget=%zu build_source_revision=%s required_source_revision=%s",
      decision_config_.query_budget, TAG_CH2_BUILD_SOURCE_REVISION, source_revision_.c_str());
  }

  ~OnlineDecisionNode() override
  {
    if (oracle_) {
      active_cancelled_ = true;
      oracle_->ros_request_stop();
      const bool idle = oracle_->ros_idle();
      write_oracle_cleanup_status(idle ? "ORACLE_IDLE_CONFIRMED" : "ORACLE_CLEANUP_UNCONFIRMED");
      oracle_->ros_shutdown();
    } else {
      write_oracle_cleanup_status("ORACLE_IDLE_CONFIRMED");
    }
    if (worker_.joinable()) {worker_.join();}
  }

private:
  void handle_cancel(const frontier_exploration_ros2::msg::TagCh2DecisionCancel & cancel)
  {
    std::lock_guard<std::mutex> lock(mutex_);
    if (pending_request_ && cancel.session_id == pending_request_->session_id &&
      cancel.batch_id == pending_request_->batch_id && cancel.decision_id == pending_request_->decision_id) {
      const auto request = *pending_request_;
      pending_request_.reset();
      preparation_started_ = {};
      publish_terminal(request, frontier_exploration_ros2::msg::TagCh2DecisionResult::STATUS_NO_VALID_DECISION,
        "INITIAL_FREEZE_CANCELLED");
      return;
    }
    if (!active_request_ || cancel.session_id != active_request_->session_id ||
      cancel.batch_id != active_request_->batch_id || cancel.decision_id != active_request_->decision_id) {
      return;
    }
    if (oracle_) {
      active_cancelled_ = true;
      oracle_->ros_request_stop();
      RCLCPP_WARN(get_logger(), "TAG_CH2 online decision cancellation requested for decision %lu",
        static_cast<unsigned long>(cancel.decision_id));
    }
  }

  // Record requests in the subscription callback; preparation is advanced by
  // the timer so map/costmap callbacks remain responsive during the bounded
  // initial-freeze window.
  static long long timing_ns(SteadyTimePoint t)
  {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(t.time_since_epoch()).count();
  }

  void publish_timed(const frontier_exploration_ros2::msg::TagCh2DecisionResult & message)
  {
    const auto begin = std::chrono::steady_clock::now();
    result_pub_->publish(message);
    const auto end = std::chrono::steady_clock::now();
    using Result = frontier_exploration_ros2::msg::TagCh2DecisionResult;
    RCLCPP_INFO(get_logger(),
      "CH2_TIMING phase=result_tx session=%s decision=%llu ns=%lld end_ns=%lld rebuild=%d status=%u",
      message.session_id.c_str(), static_cast<unsigned long long>(message.decision_id),
      timing_ns(begin), timing_ns(end),
      int(message.full_plancost_status == Result::FULL_STATUS_MAP_REBUILD_REQUIRED),
      static_cast<unsigned>(message.status));
  }

  void handle_request(const frontier_exploration_ros2::msg::TagCh2DecisionRequest & request)
  {
    RCLCPP_INFO(get_logger(), "CH2_TIMING phase=request_rx session=%s decision=%llu ns=%lld",
      request.session_id.c_str(), static_cast<unsigned long long>(request.decision_id),
      timing_ns(std::chrono::steady_clock::now()));
    std::lock_guard<std::mutex> lock(mutex_);
    if (worker_.joinable() || active_request_ || pending_request_ || safety_blocked_ ||
      request.decision_id == 0U || request.batch_id != request.batch.batch_id ||
      request.session_id != request.batch.session_id || request.source_revision != source_revision_ ||
      request.batch.source_revision != source_revision_ ||
      request.parameter_fingerprint != request.batch.parameters.fingerprint_fnv1a64) {
      publish_terminal(request, frontier_exploration_ros2::msg::TagCh2DecisionResult::STATUS_NO_VALID_DECISION,
        safety_blocked_ ? "SAFETY_BLOCKED_AFTER_UNCONFIRMED_CLEANUP" :
        "REQUEST_IDENTITY_OR_SINGLE_INFLIGHT_GATE",
        (full_plancost_mode_ && safety_blocked_) ?
          std::optional<std::uint8_t>(
            frontier_exploration_ros2::msg::TagCh2DecisionResult::FULL_STATUS_SAFETY_BLOCKED) :
          std::nullopt);
      return;
    }
    {
      std::lock_guard<std::mutex> motion_lock(motion_mutex_);
      if (last_motion_pose_) {previous_motion_pose_ = last_motion_pose_;}
      last_motion_pose_ = std::make_pair(
        request.robot_pose.position.x, request.robot_pose.position.y);
      last_motion_pose_time_ = std::chrono::steady_clock::now();
    }
    pending_request_ = request;
    preparation_started_ = std::chrono::steady_clock::now();
    matrix_start_.begin(preparation_started_, decision_config_.prepare_duration);
    matrix_wait_started_.reset();
    preparation_attempts_ = 0U;
    preparation_failure_reason_ = "PREPARATION_TIMEOUT";
    preparation_failure_ros_status_ =
      frontier_exploration_ros2::msg::TagCh2DecisionResult::STATUS_NO_VALID_DECISION;
    preparation_failure_full_status_ = full_plancost_mode_ ?
      std::optional<std::uint8_t>(
        frontier_exploration_ros2::msg::TagCh2DecisionResult::FULL_STATUS_PLANNER_TEMPORARY_FAILURE) :
      std::nullopt;
    last_preparation_snapshot_.reset();
  }

  void process_request(const frontier_exploration_ros2::msg::TagCh2DecisionRequest & request)
  {
    std::lock_guard<std::mutex> lock(mutex_);
    if (preparation_started_ != SteadyTimePoint{} &&
      std::chrono::steady_clock::now() - preparation_started_ >= decision_config_.prepare_duration) {
      if (last_initial_currency_ && last_initial_identity_ &&
        last_initial_identity_->decision_id == request.decision_id) {
        record_initial_currency_observation(request, *last_initial_identity_, *last_initial_currency_,
          "TERMINAL_PREPARATION_TIMEOUT");
      }
      pending_request_.reset();
      publish_terminal(request, preparation_failure_ros_status_,
        preparation_failure_reason_.empty() ? "PREPARATION_TIMEOUT" : preparation_failure_reason_,
        preparation_failure_full_status_, last_preparation_snapshot_);
      return;
    }
    ++preparation_attempts_;
    preparation_failure_reason_ = "PREPARATION_TIMEOUT";
    preparation_failure_ros_status_ =
      frontier_exploration_ros2::msg::TagCh2DecisionResult::STATUS_NO_VALID_DECISION;
    preparation_failure_full_status_ = full_plancost_mode_ ?
      std::optional<std::uint8_t>(
        frontier_exploration_ros2::msg::TagCh2DecisionResult::FULL_STATUS_PLANNER_TEMPORARY_FAILURE) :
      std::nullopt;
    if (worker_.joinable() || active_request_ || safety_blocked_ || request.decision_id == 0U ||
      request.batch_id != request.batch.batch_id || request.session_id != request.batch.session_id ||
      request.source_revision != source_revision_ || request.batch.source_revision != source_revision_ ||
      request.parameter_fingerprint != request.batch.parameters.fingerprint_fnv1a64 ||
      (full_plancost_mode_ && request.request_mode ==
        frontier_exploration_ros2::msg::TagCh2DecisionRequest::REQUEST_MODE_BASELINE_FALLBACK))
    {
      pending_request_.reset();
      publish_terminal(request, frontier_exploration_ros2::msg::TagCh2DecisionResult::STATUS_NO_VALID_DECISION,
        (full_plancost_mode_ && request.request_mode ==
          frontier_exploration_ros2::msg::TagCh2DecisionRequest::REQUEST_MODE_BASELINE_FALLBACK) ?
          "BASELINE_FALLBACK_FORBIDDEN_IN_FULL_PLANCOST" :
          (safety_blocked_ ? "SAFETY_BLOCKED_AFTER_UNCONFIRMED_CLEANUP" :
          "REQUEST_IDENTITY_OR_SINGLE_INFLIGHT_GATE"),
        full_plancost_mode_ ?
          std::optional<std::uint8_t>(
            frontier_exploration_ros2::msg::TagCh2DecisionResult::FULL_STATUS_SAFETY_BLOCKED) :
          std::nullopt);
      return;
    }
    const auto received = candidates_->receive(request.batch);
    const auto captured = maps_->capture(get_clock()->now().nanoseconds());
    auto batch = candidates_->latest();
    if (!received.batch) {
      const auto requested = adapt_frontier_batch(request.batch, candidate_adapter_config_);
      if (received.status != FrontierBatchAdaptStatus::INVALID_IDENTITY ||
        !requested.batch || !batch || !same_batch_content(*requested.batch, *batch))
      {
        publish_terminal(request, frontier_exploration_ros2::msg::TagCh2DecisionResult::STATUS_NO_VALID_DECISION,
          "FORMAL_REQUEST_BATCH_REJECTED:" + received.reason);
        return;
      }
    } else {
      batch = received.batch;
    }
    if (!captured.snapshot || !batch) {
      if (std::chrono::steady_clock::now() - preparation_started_ < decision_config_.prepare_duration) {
        return;
      }
      pending_request_.reset();
      publish_terminal(request, frontier_exploration_ros2::msg::TagCh2DecisionResult::STATUS_NO_VALID_DECISION,
        "INITIAL_FREEZE_PREPARATION_TIMEOUT:MISSING_JOINT_SNAPSHOT");
      return;
    }
    // Yield the single-threaded executor before freezing or sending any query.
    // Each timer tick captures fresh records and validates the request again.
    const auto now = std::chrono::steady_clock::now();
    const auto & snapshot = *captured.snapshot;
    const auto action = matrix_start_.check(full_plancost_mode_, now, snapshot.epoch,
      snapshot.cost->received_steady_time, snapshot.occupancy->grid->geometry(),
      snapshot.cost->grid->geometry());
    using StartAction = MatrixStart::Action;
    if (action != StartAction::PROCEED) {
      if (!matrix_wait_started_ || action != StartAction::WAIT) {
        const char * state = action == StartAction::WAIT ? "WAIT" :
          action == StartAction::ALIGNED ? "ALIGNED" :
          action == StartAction::RESET ? "EPOCH_RESET" : "EXPIRED";
        RCLCPP_INFO(get_logger(),
          "MATRIX_START decision=%llu batch=%llu state=%s request_us=%lld wait_us=%lld occ=%llu cost=%llu",
          static_cast<unsigned long long>(request.decision_id),
          static_cast<unsigned long long>(request.batch_id), state,
          static_cast<long long>(std::chrono::duration_cast<std::chrono::microseconds>(
            now - preparation_started_).count()),
          static_cast<long long>(std::chrono::duration_cast<std::chrono::microseconds>(
            now - matrix_wait_started_.value_or(now)).count()),
          static_cast<unsigned long long>(snapshot.occupancy->receive_version),
          static_cast<unsigned long long>(snapshot.cost->receive_version));
      }
      if (action == StartAction::WAIT) {
        if (!matrix_wait_started_) {matrix_wait_started_ = now;}
        return;
      }
      if (action == StartAction::RESET) {
        publish_terminal(request,
          frontier_exploration_ros2::msg::TagCh2DecisionResult::STATUS_NO_VALID_DECISION,
          "INITIAL_FREEZE_MATRIX_EPOCH_RESET");
        return;
      }
    }
    const auto aligned_at = std::chrono::steady_clock::now();
    JointSnapshotBuildRequest joint;
    joint.joint_snapshot_id = ++snapshot_id_;
    joint.candidate_pool_snapshot_id = ++pool_id_;
    joint.maps = captured.snapshot; joint.batch = batch; joint.required_source_revision = source_revision_;
    joint.max_candidates = configuration_.values.max_candidates;
    joint.unified_cost = configuration_.unified_cost;
    joint.candidate_gain_exponent = configuration_.values.candidate_gain_exponent;
    joint.reserve_largest_frontier = configuration_.values.reserve_largest_frontier;
    joint.local_parameter_version = configuration_.local_parameter_version;
    joint.risk_configuration = configuration_.risk_configuration;
    joint.max_candidate_map_time_delta_ns = configuration_.values.max_candidate_map_time_delta_ns;
    joint.map_evidence.claimed_status = SourceAssociationStatus::NOT_VERIFIED;
    const auto built = build_joint_decision_snapshot(joint, workspace_);
    if (!built.snapshot) {
      if (built.reason == "MISSING_JOINT_SNAPSHOT" &&
        std::chrono::steady_clock::now() - preparation_started_ < decision_config_.prepare_duration) {
        return;
      }
      pending_request_.reset();
      publish_terminal(request, frontier_exploration_ros2::msg::TagCh2DecisionResult::STATUS_NO_VALID_DECISION, built.reason);
      return;
    }
    last_preparation_snapshot_ = built.snapshot;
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
      if (std::chrono::steady_clock::now() - preparation_started_ < decision_config_.prepare_duration) {
        return;
      }
      pending_request_.reset();
      publish_terminal(request, frontier_exploration_ros2::msg::TagCh2DecisionResult::STATUS_NO_VALID_DECISION,
        bundle.reason, std::nullopt, built.snapshot);
      return;
    }
    ensure_raw_costmap_pair_observer();
#ifdef TAG_CH2_ONLINE_DECISION_TEST_SEAM
    if (std::getenv("TAG_CH2_INITIAL_CURRENCY_TEST_SEAM") != nullptr &&
      std::string(std::getenv("TAG_CH2_INITIAL_CURRENCY_TEST_SEAM")) == "1") {
      tag_ch2_test_before_initial_currency_observation()(maps_);
    }
#endif
    const auto initial_currency = observe_ros_decision_currency(
      *bundle.bundle, *maps_, *candidates_, configuration_.local_parameter_version, planner_);
    const bool baseline_request = request.request_mode ==
      frontier_exploration_ros2::msg::TagCh2DecisionRequest::REQUEST_MODE_BASELINE_FALLBACK;
    const bool initial_eligible = baseline_request ?
      baseline_currency_eligible(initial_currency.full) :
      (initial_currency.full.status == FullCurrencyStatus::CURRENT ||
        (lightweight_raw_cost_currency_enabled_ && lightweight_raw_only_eligible(initial_currency.full)));
    const bool full_plancost_rolling_eligible = full_plancost_mode_ &&
      full_plancost_rolling_content_eligible(initial_currency.full);
    const bool effective_initial_eligible = initial_eligible || full_plancost_rolling_eligible;
    if (!effective_initial_eligible) {
      last_initial_currency_ = initial_currency.full;
      last_initial_identity_ = bundle.bundle->source_identity;
      record_initial_currency_observation(request, bundle.bundle->source_identity, initial_currency.full,
        (std::chrono::steady_clock::now() - preparation_started_ < decision_config_.prepare_duration) ?
        "PREPARATION_RETRY" : "TERMINAL_INITIAL_CURRENCY_FAILURE");
      const bool refreshable = !baseline_request &&
        fresh_input_reentry_eligible(initial_currency.full);
      preparation_failure_reason_ = refreshable ?
        "INITIAL_CURRENCY_INPUT_REFRESH_REQUIRED:FORMAL_MAP_OR_COST_CHANGE" :
        "NONRECOVERABLE_CURRENCY_INVALIDATION";
      preparation_failure_ros_status_ = refreshable ?
        frontier_exploration_ros2::msg::TagCh2DecisionResult::STATUS_RESTART_REQUIRED :
        frontier_exploration_ros2::msg::TagCh2DecisionResult::STATUS_NO_VALID_DECISION;
      preparation_failure_full_status_ = full_plancost_mode_ ?
        std::optional<std::uint8_t>(refreshable ?
          frontier_exploration_ros2::msg::TagCh2DecisionResult::FULL_STATUS_MAP_REBUILD_REQUIRED :
          frontier_exploration_ros2::msg::TagCh2DecisionResult::FULL_STATUS_SAFETY_BLOCKED) :
        std::nullopt;
      if (std::chrono::steady_clock::now() - preparation_started_ < decision_config_.prepare_duration) {
        return;
      }
      pending_request_.reset();
      publish_terminal(request, preparation_failure_ros_status_,
        preparation_failure_reason_, preparation_failure_full_status_);
      return;
    }
    const auto decision_now = std::chrono::steady_clock::now();
    const std::optional<SteadyTimePoint> unified_deadline =
      decision_config_.cycle_duration > SteadyDuration::zero() ?
      std::optional<SteadyTimePoint>(decision_now + decision_config_.cycle_duration) :
      std::nullopt;
    RealRosDecisionOracleConfig config;
    config.maps = maps_; config.candidates = candidates_; config.initial_bundle = *bundle.bundle;
    config.current_planner = planner_; config.current_local_parameter_version = configuration_.local_parameter_version;
    config.transport_action_name = planner_.action_name;
#ifdef TAG_CH2_ONLINE_DECISION_TEST_SEAM
    config.transport = g_test_transport_factory ?
      g_test_transport_factory() : make_rclcpp_planner_action_transport(this, planner_.action_name);
#else
    config.transport = make_rclcpp_planner_action_transport(this, planner_.action_name);
#endif
    config.executor_config.server_wait_seconds = server_wait_seconds_;
    config.executor_config.query_seconds = query_seconds_;
    config.executor_config.cleanup_seconds = cleanup_seconds_;
    config.executor_config.submission_counter = query_submission_counter_;
    config.executor_config.submission_limit = episode_query_budget_;
    config.decision_deadline = unified_deadline;
    config.cost_admission.max_age = decision_config_.cost_max_age;
    config.lightweight_raw_cost_currency_enabled = lightweight_raw_cost_currency_enabled_;
    config.rolling_planner_matrix_enabled = full_plancost_mode_;
    config.full_plancost_rolling_decision_enabled = full_plancost_mode_;
    config.full_plancost_independent_enabled = full_plancost_mode_;
    config.cost_admission.lightweight_raw_cost_currency_enabled = lightweight_raw_cost_currency_enabled_;
    config.cost_admission.rolling_planner_matrix_enabled = full_plancost_mode_;
    config.risk_admission.lightweight_raw_cost_currency_enabled = lightweight_raw_cost_currency_enabled_;
    config.cost_admission.decision_deadline = unified_deadline;
    config.risk_admission.max_age = risk_max_age_; config.required_source_revision = source_revision_;
    config.max_candidates = configuration_.values.max_candidates;
    config.max_candidate_map_time_delta_ns = configuration_.values.max_candidate_map_time_delta_ns;
    config.query_wait_timeout = std::chrono::duration_cast<std::chrono::seconds>(
      std::chrono::duration<double>(oracle_query_wait_seconds_));
    config.cleanup_wait_timeout = std::chrono::duration_cast<std::chrono::seconds>(
      std::chrono::duration<double>(oracle_cleanup_wait_seconds_));
    config.baseline_fallback = baseline_request;
    config.raw_costmap_pair_observer = raw_costmap_pair_observer_;
    config.motion_heading_provider = [this]() {return this->motion_heading_observation();};
#ifdef TAG_CH2_ONLINE_DECISION_TEST_SEAM
    config.before_currency_observation = tag_ch2_test_before_currency_observation();
    config.before_initial_freeze = tag_ch2_test_before_initial_freeze();
#endif
    oracle_ = std::make_shared<RealRosDecisionOracle>(std::move(config));
    active_bundle_ = *bundle.bundle;
    active_decision_deadline_ = unified_deadline;
    auto request_config = full_plancost_mode_ ? decision_config_ :
      with_effective_horizon(decision_config_, *bundle.bundle);
    request_config.decision_deadline = unified_deadline;
    if (request.request_mode ==
      frontier_exploration_ros2::msg::TagCh2DecisionRequest::REQUEST_MODE_BASELINE_FALLBACK) {
      request_config.query_budget = 0U;
      request_config.baseline_fallback = true;
    }
    const auto decision_id = request.decision_id;
    active_request_ = request;
    pending_request_.reset();
    preparation_started_ = {};
    active_batch_ = request.batch;
    decision_started_ = decision_now;
    RCLCPP_INFO(get_logger(),
      "CH2_TIMING phase=inputs session=%s decision=%llu ns=%lld aligned_ns=%lld attempts=%llu",
      request.session_id.c_str(), static_cast<unsigned long long>(request.decision_id),
      timing_ns(decision_started_), timing_ns(aligned_at),
      static_cast<unsigned long long>(preparation_attempts_));
    cleanup_requested_ = false;
    active_cancelled_ = false;
    worker_done_.store(false);
    worker_ = std::thread([this, decision_id, request_config, session = request.session_id]() {
      const auto begin = std::chrono::steady_clock::now();
      std::optional<DecisionResult> result;
      std::string error;
      auto oracle = oracle_;
      try {
        result = request_config.full_plancost_rolling_decision ?
          run_full_plancost_rolling_decision(*oracle, request_config, decision_id) :
          run_decision_cycle(*oracle, request_config, decision_id);
      }
      catch (const std::exception & exc) {error = exc.what();}
      const auto end = std::chrono::steady_clock::now();
      RCLCPP_INFO(get_logger(),
        "CH2_TIMING phase=matrix session=%s decision=%llu ns=%lld end_ns=%lld",
        session.c_str(), static_cast<unsigned long long>(decision_id), timing_ns(begin), timing_ns(end));
      std::lock_guard<std::mutex> lock(mutex_);
      worker_result_ = std::move(result);
      worker_error_ = std::move(error);
      worker_done_.store(true);
    });
  }

  MotionHeadingObservation motion_heading_observation() const
  {
    std::lock_guard<std::mutex> lock(motion_mutex_);
    if (!last_motion_pose_ || !previous_motion_pose_) {return {};}
    const double dx = last_motion_pose_->first - previous_motion_pose_->first;
    const double dy = last_motion_pose_->second - previous_motion_pose_->second;
    const double distance = std::hypot(dx, dy);
    if (distance <= 1.0e-3) {
      return {0.0, false, "REQUEST_ROBOT_POSE_HISTORY_ZERO_DISPLACEMENT", 0.0};
    }
    const double age = std::chrono::duration<double>(
      std::chrono::steady_clock::now() - last_motion_pose_time_).count();
    return {std::atan2(dy, dx), true, "REQUEST_ROBOT_POSE_HISTORY_MAP_FRAME", age};
  }

  void ensure_raw_costmap_pair_observer()
  {
    if (!raw_costmap_pair_observability_enabled_ || output_directory_.empty() || raw_costmap_pair_observer_) {
      return;
    }
    raw_costmap_pair_budget_ = std::make_shared<RawCostmapPairObserverEpisodeBudget>(2U * 1024U * 1024U);
    raw_costmap_pair_observer_ = std::make_shared<RawCostmapPairObserver>(
      std::filesystem::path(output_directory_) / "raw_costmap_pairs", 256U * 1024U,
      2U * 1024U * 1024U, 8U, raw_costmap_pair_budget_);
  }

  void record_initial_currency_observation(
    const frontier_exploration_ros2::msg::TagCh2DecisionRequest & request,
    const FrozenSourceIdentity & identity, const FullCurrencyObservation & full,
    const std::string & terminal_status)
  {
    if (!raw_costmap_pair_observer_ || (!full.source_missing && !full.raw_cost_changed &&
      !full.occupancy_changed && !full.geometry_incompatible && !full.epoch_changed &&
      !full.candidate_changed && !full.endpoints_changed && !full.explorer_params_changed &&
      !full.local_params_changed && !full.planner_config_changed && !full.fence_changed)) {
      return;
    }
    std::ostringstream key;
    key << identity.decision_id << ':' << identity.freeze_id << ':' << full.before_epoch << ':' <<
      full.before_cost_content << ':' << full.after_cost_content << ':' << terminal_status;
    const auto inserted = initial_currency_observation_keys_.insert(key.str()).second;
    if (!inserted) {return;}
    RawCostmapPairObserverRequest diagnostic;
    diagnostic.run_id = identity.run_id; diagnostic.session_id = identity.candidate_session_id;
    diagnostic.decision_id = request.decision_id; diagnostic.batch_id = request.batch_id;
    diagnostic.freeze_id = identity.freeze_id; diagnostic.map_epoch = full.after_epoch;
    diagnostic.frozen_content_version = identity.cost_content_version;
    diagnostic.current_content_version = full.after_cost_content;
    diagnostic.observation_stage = "INITIAL_CURRENCY_" + terminal_status;
    diagnostic.currency_status = full.status; diagnostic.raw_cost_changed = full.raw_cost_changed;
    diagnostic.occupancy_changed = full.occupancy_changed;
    diagnostic.geometry_incompatible = full.geometry_incompatible;
    diagnostic.freeze_steady_time = preparation_started_;
    diagnostic.invalidation_steady_time = std::chrono::steady_clock::now();
    diagnostic.check_attempt_sequence = preparation_attempts_;
    diagnostic.terminal_result_status = terminal_status;
    diagnostic.deduplication_reason = "UNIQUE_IDENTITY_VERSION_STAGE";
    diagnostic.frozen_cost = full.frozen_cost_record;
    diagnostic.current_cost = full.current_cost_record;
    raw_costmap_pair_observer_->enqueue(std::move(diagnostic));
  }

  void ros_timer_tick()
  {
    std::optional<frontier_exploration_ros2::msg::TagCh2DecisionRequest> pending;
    {
      std::lock_guard<std::mutex> lock(mutex_);
      if (pending_request_ && !active_request_ && !worker_.joinable()) {
        pending = *pending_request_;
      }
    }
    if (pending) {process_request(*pending);}
    auto oracle = oracle_;
    if (!oracle) {
      maps_->observe_simulation_time(get_clock()->now().nanoseconds());
      return;
    }
    oracle->ros_observe_simulation_time(get_clock()->now().nanoseconds());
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
#ifdef TAG_CH2_ONLINE_DECISION_TEST_SEAM
    if (g_test_before_finalize_publish) {
      std::uint64_t ready_decision_id = 0U;
      {
        std::lock_guard<std::mutex> lock(mutex_);
        if (active_request_ && worker_done_.load() && oracle_ && oracle_->ros_idle()) {
          ready_decision_id = active_request_->decision_id;
        }
      }
      if (ready_decision_id != 0U && !g_test_before_finalize_publish(ready_decision_id)) {
        return;
      }
    }
#endif
    std::lock_guard<std::mutex> lock(mutex_);
    if (!active_request_ || !worker_done_.load() || !oracle_ || !oracle_->ros_idle()) {return;}
    const auto request = *active_request_;
    auto result = worker_result_;
    const auto error = worker_error_;
    auto message = populate_tag_ch2_decision_result_message(
      request, result, error, active_bundle_, oracle_->ros_idle(), full_plancost_mode_);
    using ResultMsg = frontier_exploration_ros2::msg::TagCh2DecisionResult;
    const bool core_selected = full_plancost_mode_ &&
      (message.full_plancost_status == ResultMsg::FULL_STATUS_DECISION_SELECTED ||
       message.status == ResultMsg::STATUS_ONLINE_SELECTED);
    bool publish_stage_rejected = false;
    if (core_selected)
    {
      const auto clear_selected = [&message]() {
          message.selected_source_index = 0U;
          message.selected_sequence_index = 0U;
          message.selected_sequence.clear();
          message.selected_goal = geometry_msgs::msg::PoseStamped{};
        };
      if (active_cancelled_) {
        publish_stage_rejected = true;
        clear_selected();
        message.status = ResultMsg::STATUS_NO_VALID_DECISION;
        message.full_plancost_status = ResultMsg::FULL_STATUS_PLANNER_TEMPORARY_FAILURE;
        message.reason += ":CANCELLED_BEFORE_PUBLISH";
      } else if (active_decision_deadline_ &&
        std::chrono::steady_clock::now() >= *active_decision_deadline_)
      {
        publish_stage_rejected = true;
        clear_selected();
        message.status = ResultMsg::STATUS_NO_VALID_DECISION;
        message.full_plancost_status = ResultMsg::FULL_STATUS_PLANNER_TEMPORARY_FAILURE;
        message.reason += ":DECISION_DEADLINE_EXPIRED_BEFORE_PUBLISH";
      } else if (active_bundle_ && active_bundle_->joint_snapshot &&
        active_bundle_->joint_snapshot->candidate_pool())
      {
        const auto & pool = *active_bundle_->joint_snapshot->candidate_pool();
        const auto & g = pool.map_geometry();
        const RollingGeometry fallback{
          g.width, g.height, g.resolution, g.origin.x, g.origin.y, g.yaw, pool.map_frame_id()};
        const auto final_obs = oracle_->observe_currency(
          active_bundle_->source_identity, std::chrono::steady_clock::now());
        const auto detail = to_rolling_decision_validity(
          final_obs, fallback, active_bundle_->source_identity.cost_content_version).classify_detail();
        if (detail.classification == RollingMapChange::SOURCE_INVALID ||
          (detail.classification == RollingMapChange::FRAME_OR_EPOCH_INVALID &&
           (detail.frame_mismatch || detail.source_identity_mismatch)))
        {
          publish_stage_rejected = true;
          clear_selected();
          message.status = ResultMsg::STATUS_NO_VALID_DECISION;
          message.full_plancost_status = ResultMsg::FULL_STATUS_SAFETY_BLOCKED;
          message.reason += ":FINAL_PUBLISH_STRUCTURAL_SAFETY_BLOCKED";
        } else if (detail.classification == RollingMapChange::GEOMETRY_REBUILD_REQUIRED ||
          detail.classification == RollingMapChange::FRAME_OR_EPOCH_INVALID)
        {
          publish_stage_rejected = true;
          clear_selected();
          message.status = ResultMsg::STATUS_RESTART_REQUIRED;
          message.full_plancost_status = ResultMsg::FULL_STATUS_MAP_REBUILD_REQUIRED;
          message.decision_reason_code = ResultMsg::REASON_CURRENCY_INPUT_REFRESH;
          message.recoverable_raw_cost_change = true;
          message.reason += ":FINAL_PUBLISH_MAP_REBUILD_REQUIRED";
        }
      }
      const std::size_t core_selected_first_val = (result && result->selected_first) ? *result->selected_first : 0U;
      const int core_full_status_val =
        (result && result->full_plancost_status) ? static_cast<int>(*result->full_plancost_status) : -1;
      if (publish_stage_rejected && result) {
        result->discarded_query_count = std::max(result->discarded_query_count, result->submitted_q);
        result->selected_first.reset();
        result->selected_sequence.clear();
        result->effective_horizon = 0U;
        result->solved_horizon.reset();
        result->final_adopted_dp_planning_horizon = 0U;
      }
      if (!message.query_cleanup_confirmed) {safety_blocked_ = true;}
      write_trace_audit(request, result, oracle_, core_selected, publish_stage_rejected,
        message.full_plancost_status, core_selected_first_val, core_full_status_val);
      if (worker_.joinable()) {worker_.join();}
      oracle_->ros_shutdown();
      publish_timed(message);
      write_audit(request, message, message.reason, result, core_selected, publish_stage_rejected,
        core_selected_first_val, core_full_status_val);
    } else {
      const std::size_t core_selected_first_val = (result && result->selected_first) ? *result->selected_first : 0U;
      const int core_full_status_val =
        (result && result->full_plancost_status) ? static_cast<int>(*result->full_plancost_status) : -1;
      if (full_plancost_mode_ && result) {
        result->selected_first.reset();
        result->selected_sequence.clear();
        result->effective_horizon = 0U;
        result->solved_horizon.reset();
        result->final_adopted_dp_planning_horizon = 0U;
      }
      if (!message.query_cleanup_confirmed) {safety_blocked_ = true;}
      write_trace_audit(request, result, oracle_, core_selected, publish_stage_rejected,
        message.full_plancost_status, core_selected_first_val, core_full_status_val);
      if (worker_.joinable()) {worker_.join();}
      oracle_->ros_shutdown();
      publish_timed(message);
      write_audit(request, message, message.reason, result, core_selected, publish_stage_rejected,
        core_selected_first_val, core_full_status_val);
    }
    active_request_.reset(); active_batch_.reset(); active_bundle_.reset();
    active_decision_deadline_.reset(); worker_result_.reset(); worker_error_.clear();
    cleanup_requested_ = false; active_cancelled_ = false; oracle_.reset(); worker_done_.store(false);
    write_oracle_cleanup_status(message.query_cleanup_confirmed ?
      "ORACLE_IDLE_CONFIRMED" : "ORACLE_CLEANUP_UNCONFIRMED");
  }

  void publish_terminal(
    const frontier_exploration_ros2::msg::TagCh2DecisionRequest & request,
    std::uint8_t status, const std::string & reason,
    std::optional<std::uint8_t> explicit_full_plancost_status = std::nullopt,
    std::shared_ptr<const JointDecisionSnapshot> terminal_snapshot = nullptr)
  {
    using ResultMsg = frontier_exploration_ros2::msg::TagCh2DecisionResult;
    ResultMsg message;
    message.session_id = request.session_id; message.decision_id = request.decision_id; message.batch_id = request.batch_id;
    message.status = status; message.reason = reason; message.query_cleanup_confirmed = oracle_ ? oracle_->ros_idle() : true;
    message.baseline_fallback = request.request_mode ==
      frontier_exploration_ros2::msg::TagCh2DecisionRequest::REQUEST_MODE_BASELINE_FALLBACK;
    if (full_plancost_mode_) {
      if (explicit_full_plancost_status) {
        message.full_plancost_status = *explicit_full_plancost_status;
      } else if (safety_blocked_ || !message.query_cleanup_confirmed) {
        message.full_plancost_status = ResultMsg::FULL_STATUS_SAFETY_BLOCKED;
      } else if (status == ResultMsg::STATUS_RESTART_REQUIRED) {
        message.full_plancost_status = ResultMsg::FULL_STATUS_MAP_REBUILD_REQUIRED;
      } else if (status == ResultMsg::STATUS_NO_VALID_DECISION) {
        message.full_plancost_status = ResultMsg::FULL_STATUS_PLANNER_TEMPORARY_FAILURE;
      }
      if (message.full_plancost_status == ResultMsg::FULL_STATUS_MAP_REBUILD_REQUIRED) {
        message.decision_reason_code = ResultMsg::REASON_CURRENCY_INPUT_REFRESH;
      }
      message.recoverable_raw_cost_change =
        message.full_plancost_status == ResultMsg::FULL_STATUS_MAP_REBUILD_REQUIRED;
    } else {
      message.recoverable_raw_cost_change = refresh_reason(reason);
    }
    publish_timed(message);
    if (pending_request_ && pending_request_->decision_id == request.decision_id) {
      pending_request_.reset();
      preparation_started_ = {};
    }
    last_preparation_snapshot_.reset();
    write_audit(request, message, reason, std::nullopt, false, false, 0U, -1, terminal_snapshot);
  }

  void write_oracle_cleanup_status(const std::string & status) const
  {
    if (output_directory_.empty()) {return;}
    try {
      std::filesystem::create_directories(output_directory_);
      std::ofstream out(std::filesystem::path(output_directory_) / "oracle_cleanup_status.json");
      out << "{\"schema\":\"tag_ch2_oracle_cleanup_status_v1\",\"status\":\"" << status
          << "\",\"active_decision\":" <<
        ((status == "ORACLE_IDLE_CONFIRMED") ? "false" : (active_request_.has_value() ? "true" : "false")) << "}\n";
    } catch (const std::exception & error) {
      RCLCPP_WARN(get_logger(), "Failed to write Oracle cleanup status: %s", error.what());
    }
  }

  static bool same_batch_content(const AdaptedFrontierBatch & lhs, const AdaptedFrontierBatch & rhs)
  {
    if (lhs.metadata.session_id != rhs.metadata.session_id || lhs.metadata.batch_id != rhs.metadata.batch_id ||
      lhs.metadata.source_revision != rhs.metadata.source_revision ||
      lhs.metadata.parameter_fingerprint != rhs.metadata.parameter_fingerprint ||
      lhs.candidates.size() != rhs.candidates.size()) {return false;}
    for (std::size_t i = 0; i < lhs.candidates.size(); ++i) {
      const auto & a = lhs.candidates[i]; const auto & b = rhs.candidates[i];
      if (a.source_index != b.source_index || a.frontier_size != b.frontier_size ||
        a.goal_point.has_value() != b.goal_point.has_value() ||
        (a.goal_point && (a.goal_point->x != b.goal_point->x || a.goal_point->y != b.goal_point->y))) {
        return false;
      }
    }
    return true;
  }

  void write_audit(
    const frontier_exploration_ros2::msg::TagCh2DecisionRequest & request,
    const frontier_exploration_ros2::msg::TagCh2DecisionResult & result,
    const std::string & detail,
    const std::optional<DecisionResult> & decision_result,
    bool core_selected = false,
    bool publish_stage_rejected = false,
    std::size_t core_selected_first = 0U,
    int core_full_plancost_status = -1,
    const std::shared_ptr<const JointDecisionSnapshot> & explicit_snapshot = nullptr)
  {
    if (output_directory_.empty()) {return;}
    try {
      std::filesystem::create_directories(output_directory_);
      const auto path = std::filesystem::path(output_directory_) /
        ("decision_" + std::to_string(request.decision_id) + ".json");
      const std::size_t audit_candidate_count = decision_result && decision_result->candidate_count > 0U ?
        decision_result->candidate_count : request.batch.candidates.size();
      const std::size_t audit_configured_horizon = decision_result ?
        decision_result->configured_horizon : planning_horizon_;
      const std::size_t audit_batch_cap = decision_result && decision_result->batch_horizon_cap > 0U ?
        decision_result->batch_horizon_cap : std::min(audit_configured_horizon, audit_candidate_count);
      nlohmann::json audit = {
        {"session_id", request.session_id}, {"batch_id", request.batch_id},
        {"decision_id", request.decision_id}, {"status", result.status},
        {"request_mode", request.request_mode},
        {"baseline_fallback", request.request_mode ==
          frontier_exploration_ros2::msg::TagCh2DecisionRequest::REQUEST_MODE_BASELINE_FALLBACK},
        {"baseline_output_eligible", result.baseline_output_eligible},
        {"baseline_raw_cost_changed", result.baseline_raw_cost_changed},
        {"baseline_rejection_reason", result.baseline_rejection_reason},
        {"reason", detail}, {"selected_source_index", result.selected_source_index},
        {"selected_sequence_source_indices", result.selected_sequence},
        {"full_plancost_status", result.full_plancost_status},
        {"published_full_plancost_status", result.full_plancost_status},
        {"core_selected", core_selected},
        {"core_selected_first", core_selected_first},
        {"core_full_plancost_status", core_full_plancost_status},
        {"publish_stage_rejected", publish_stage_rejected},
        {"submitted_queries", result.submitted_queries}, {"matrix_revision", result.matrix_revision},
        {"attempted_query_count", decision_result ? decision_result->attempted_query_count : 0U},
        {"not_submitted_query_count", decision_result ? decision_result->not_submitted_query_count : 0U},
        {"submission_uncertain_query_count",
          decision_result ? decision_result->submission_uncertain_query_count : 0U},
        {"discarded_query_count", decision_result ? decision_result->discarded_query_count : 0U},
        {"episode_cumulative_query_count",
          decision_result ? decision_result->episode_cumulative_query_count :
          query_submission_counter_->load()},
        {"configured_horizon", audit_configured_horizon},
        {"effective_horizon", decision_result ? decision_result->effective_horizon : 0U},
        {"query_cleanup_confirmed", result.query_cleanup_confirmed},
        {"lightweight_raw_cost_currency_enabled", lightweight_raw_cost_currency_enabled_},
        {"lightweight_noncertified_estimate", result.lightweight_noncertified_estimate},
        {"recoverable_raw_cost_change", result.recoverable_raw_cost_change}};
      if (full_plancost_mode_) {
        audit["selection_strategy"] = strategy_name_;
        audit["horizon_policy"] = decision_result && !decision_result->horizon_policy.empty() ?
          decision_result->horizon_policy : std::string("MAX_FEASIBLE_EXACT_K_V1");
        audit["candidate_count"] = audit_candidate_count;
        audit["batch_horizon_cap"] = audit_batch_cap;
        if (decision_result && decision_result->solved_horizon.has_value()) {
          audit["solved_horizon"] = *decision_result->solved_horizon;
        } else {
          audit["solved_horizon"] = nullptr;
        }
        audit["horizon_clamped_by_candidate_count"] = decision_result ?
          decision_result->horizon_clamped_by_candidate_count :
          (audit_batch_cap < audit_configured_horizon);
        audit["horizon_shortened_by_infeasibility"] = decision_result ?
          decision_result->horizon_shortened_by_infeasibility : false;
        audit["horizon_shortening_reason"] = decision_result &&
          !decision_result->horizon_shortening_reason.empty() ?
          decision_result->horizon_shortening_reason : std::string("NOT_EVALUATED");
        audit["dp_solve_calls"] = decision_result ? decision_result->dp_solver_count : 0U;
        audit["dp_compute_time_ms"] = decision_result ? decision_result->dp_compute_time_ms : 0.0;
      }
      const auto audit_snapshot = explicit_snapshot ? explicit_snapshot :
        (active_bundle_ ? active_bundle_->joint_snapshot : nullptr);
      audit["candidate_pool_pre_truncation"] = build_candidate_pool_pre_truncation_json(
        run_id_, request, decision_result ? decision_result->final_freeze_id : 0U,
        configuration_.values.max_candidates, audit_snapshot);
      write_atomic_text_file(path, audit.dump(2) + "\n");
    } catch (const std::exception & error) {
      RCLCPP_ERROR(get_logger(), "Failed to write TAG_CH2 online audit: %s", error.what());
    }
  }

  void write_trace_audit(
    const frontier_exploration_ros2::msg::TagCh2DecisionRequest & request,
    const std::optional<DecisionResult> & result,
    const std::shared_ptr<RealRosDecisionOracle> & oracle,
    bool core_selected = false,
    bool publish_stage_rejected = false,
    std::uint8_t published_full_plancost_status = 0U,
    std::size_t core_selected_first = 0U,
    int core_full_plancost_status = -1)
  {
    if (output_directory_.empty() || !result) {return;}
    try {
      std::filesystem::create_directories(output_directory_);
      const auto path = std::filesystem::path(output_directory_) /
        ("decision_" + std::to_string(request.decision_id) + "_traces.json");
      std::ostringstream out;
      out << "{\"decision_id\":" << request.decision_id << ",\"submitted_q\":"
        << result->submitted_q
        << ",\"core_selected\":" << (core_selected ? "true" : "false")
        << ",\"core_selected_first\":" << core_selected_first
        << ",\"core_full_plancost_status\":" << core_full_plancost_status
        << ",\"publish_stage_rejected\":" << (publish_stage_rejected ? "true" : "false")
        << ",\"published_full_plancost_status\":" << static_cast<unsigned>(published_full_plancost_status)
        << ",\"attempted_query_count\":" << result->attempted_query_count
        << ",\"not_submitted_query_count\":" << result->not_submitted_query_count
        << ",\"submission_uncertain_query_count\":" << result->submission_uncertain_query_count
        << ",\"discarded_query_count\":" << result->discarded_query_count
        << ",\"episode_cumulative_query_count\":" << result->episode_cumulative_query_count
        << ",\"configured_horizon\":" << result->configured_horizon
        << ",\"effective_horizon\":" << result->effective_horizon;
      if (full_plancost_mode_ || !result->horizon_policy.empty()) {
        out << ",\"selection_strategy\":";
        write_currency_json_string(out, strategy_name_);
        out << ",\"horizon_policy\":";
        write_currency_json_string(out, result->horizon_policy.empty() ?
          std::string("MAX_FEASIBLE_EXACT_K_V1") : result->horizon_policy);
        out << ",\"candidate_count\":" << result->candidate_count
          << ",\"batch_horizon_cap\":" << result->batch_horizon_cap
          << ",\"solved_horizon\":";
        if (result->solved_horizon.has_value()) {
          out << *result->solved_horizon;
        } else {
          out << "null";
        }
        out << ",\"horizon_clamped_by_candidate_count\":"
          << (result->horizon_clamped_by_candidate_count ? "true" : "false")
          << ",\"horizon_shortened_by_infeasibility\":"
          << (result->horizon_shortened_by_infeasibility ? "true" : "false")
          << ",\"horizon_shortening_reason\":";
        write_currency_json_string(out, result->horizon_shortening_reason);
        out << ",\"dp_solve_calls\":" << result->dp_solver_count
          << ",\"dp_compute_time_ms\":";
        write_finite_json(out, result->dp_compute_time_ms);
        out << ",\"dp_compute_time_ms_status\":";
        write_currency_json_string(out, finite_json_status(result->dp_compute_time_ms));
        if (active_bundle_ && active_bundle_->joint_snapshot &&
          active_bundle_->joint_snapshot->candidate_pool())
        {
          const auto & pool = *active_bundle_->joint_snapshot->candidate_pool();
          const auto & robot_pos = pool.robot_pose().position;
          out << ",\"robot_position\":{\"x\":";
          write_finite_json(out, robot_pos.x);
          out << ",\"y\":";
          write_finite_json(out, robot_pos.y);
          out << "},\"frozen_candidates\":[";
          for (std::size_t i = 0; i < pool.candidates().size(); ++i) {
            if (i) {out << ',';}
            const auto & item = pool.candidates()[i];
            out << "{\"candidate_id\":" << item.candidate_id
              << ",\"source_index\":" << item.candidate.source.source_index
              << ",\"x\":";
            write_finite_json(out, item.candidate.representative_position.x);
            out << ",\"y\":";
            write_finite_json(out, item.candidate.representative_position.y);
            out << '}';
          }
          out << ']';
        }
        const auto trace_snapshot = active_bundle_ ? active_bundle_->joint_snapshot : nullptr;
        out << ",\"candidate_pool_pre_truncation\":"
          << build_candidate_pool_pre_truncation_json(
            run_id_, request, result->final_freeze_id,
            configuration_.values.max_candidates, trace_snapshot).dump();
        out << ",\"horizon_attempts\":[";
        for (std::size_t i = 0; i < result->horizon_attempts.size(); ++i) {
          if (i) {out << ',';}
          const auto & attempt = result->horizon_attempts[i];
          out << "{\"horizon\":" << attempt.horizon
            << ",\"feasible\":" << (attempt.feasible ? "true" : "false")
            << ",\"minimum_cost\":";
          write_finite_json(out, attempt.minimum_cost);
          out << ",\"minimum_cost_status\":";
          write_currency_json_string(out, finite_json_status(attempt.minimum_cost));
          out << ",\"dp_duration_ms\":";
          write_finite_json(out, attempt.dp_duration_ms);
          out << ",\"first_target_costs\":[";
          for (std::size_t j = 0; j < attempt.first_target_costs.size(); ++j) {
            if (j) {out << ',';}
            const double c = attempt.first_target_costs[j];
            out << "{\"first\":" << (j + 1U) << ",\"cost\":";
            write_finite_json(out, c);
            out << ",\"cost_status\":";
            write_currency_json_string(out, finite_json_status(c));
            out << '}';
          }
          out << "]}";
        }
        out << "],\"solved_layer_first_targets\":[";
        for (std::size_t i = 0; i < result->solved_layer_first_targets.size(); ++i) {
          if (i) {out << ',';}
          const auto & summary = result->solved_layer_first_targets[i];
          out << "{\"first\":" << summary.first
            << ",\"feasible_at_solved_horizon\":"
            << (summary.feasible_at_solved_horizon ? "true" : "false")
            << ",\"in_cost_band\":" << (summary.in_cost_band ? "true" : "false")
            << ",\"fixed_first_cost\":";
          write_finite_json(out, summary.fixed_first_cost);
          out << ",\"fixed_first_cost_status\":";
          write_currency_json_string(out, finite_json_status(summary.fixed_first_cost));
          out << ",\"direct_distance_m\":";
          write_finite_json(out, summary.direct_distance_m);
          out << ",\"direct_distance_m_status\":";
          write_currency_json_string(out, finite_json_status(summary.direct_distance_m));
          out << ",\"distance_advantage_m\":";
          write_finite_json(out, summary.distance_advantage_m);
          out << ",\"distance_advantage_m_status\":";
          write_currency_json_string(out, finite_json_status(summary.distance_advantage_m));
          out << ",\"direction_cos\":";
          write_finite_json(out, summary.direction_cos);
          out << ",\"direction_cos_status\":";
          write_currency_json_string(out, finite_json_status(summary.direction_cos));
          out << ",\"combined_score\":";
          write_finite_json(out, summary.combined_score);
          out << ",\"combined_score_status\":";
          write_currency_json_string(out, finite_json_status(summary.combined_score));
          out << '}';
        }
        out << ']';
      }
      out << ",\"selected_sequence\":[";
      for (std::size_t i = 0; i < result->selected_sequence.size(); ++i) {
        if (i) {out << ',';}
        out << result->selected_sequence[i];
      }
      out << "],\"lightweight_noncertified_output\":"
        << (result->lightweight_noncertified_output ? "true" : "false") << ',';
      out << "\"matrix_query_status\":";
      write_currency_json_string(out, result->matrix_query_status);
      out << ",\"matrix_semantics\":";
      write_currency_json_string(out, result->matrix_semantics);
      out << ",\"partial_matrix_unknown_edge_count\":" <<
        result->partial_matrix_unknown_edge_count
        << ",\"partial_matrix_usable\":" <<
        (result->partial_matrix_usable ? "true" : "false");
      out << ",\"expected_relation_count\":" << result->expected_relation_count
        << ",\"resolved_relation_count\":" << result->resolved_relation_count
        << ",\"physical_distance_source\":";
      write_currency_json_string(out, result->physical_distance_source);
      out << ",\"motion_heading_valid\":" <<
        (result->motion_heading.valid ? "true" : "false")
        << ",\"motion_heading_rad\":";
      write_finite_json(out, result->motion_heading.heading_rad);
      out << ",\"motion_heading_rad_status\":";
      write_currency_json_string(out, finite_json_status(result->motion_heading.heading_rad));
      out
        << ",\"motion_heading_source\":";
      write_currency_json_string(out, result->motion_heading.source);
      out << ",\"motion_heading_age_seconds\":";
      write_finite_json(out, result->motion_heading.age_seconds);
      out << ",\"motion_heading_age_seconds_status\":";
      write_currency_json_string(out, finite_json_status(result->motion_heading.age_seconds));
      out << ",\"first_goal_scores\":[";
      for (std::size_t i = 0; i < result->first_goal_scores.size(); ++i) {
        if (i) {out << ',';}
        const auto & score = result->first_goal_scores[i];
        out << "{\"first\":" << score.first << ",\"fixed_first_cost\":";
        write_finite_json(out, score.fixed_first_cost);
        out << ",\"fixed_first_cost_status\":";
        write_currency_json_string(out, finite_json_status(score.fixed_first_cost));
        out << ",\"distance_advantage_m\":";
        write_finite_json(out, score.distance_advantage_m);
        out << ",\"distance_advantage_m_status\":";
        write_currency_json_string(out, finite_json_status(score.distance_advantage_m));
        out << ",\"direction_cos\":";
        write_finite_json(out, score.direction_cos);
        out << ",\"tangent_used\":" << (score.tangent_used ? "true" : "false")
            << ",\"reverse_excluded\":" << (score.reverse_excluded ? "true" : "false");
        out << ",\"direction_cos_status\":";
        write_currency_json_string(out, finite_json_status(score.direction_cos));
        out << ",\"combined_score\":";
        write_finite_json(out, score.combined_score);
        out << ",\"combined_score_status\":";
        write_currency_json_string(out, finite_json_status(score.combined_score));
        out << ",\"in_cost_band\":" << (score.in_cost_band ? "true" : "false") << '}';
      }
      out << "],";
      write_query_trace_json(out, result->query_trace, decision_started_);
      out << ','; write_cost_update_trace_json(out, result->cost_update_trace);
      out << ','; write_selection_trace_json(out, result->selection_trace);
      out << ','; write_revocation_trace_json(out, result->revocation_trace);
      out << ','; write_refreeze_trace_json(out, result->refreeze_trace);
      out << ",\"final_dp_executed\":" << (result->final_dp_executed ? "true" : "false")
        << ",\"final_dp_input_matrix_revision\":";
      if (result->final_dp_input_matrix_revision) {out << *result->final_dp_input_matrix_revision;} else {out << "null";}
      out << ",\"final_dp_input_matrix_digest\":";
      if (result->final_dp_input_matrix_digest) {
        write_currency_json_string(out, *result->final_dp_input_matrix_digest);
      } else {out << "null";}
      out << ",\"final_dp_result_reused\":" << (result->final_dp_result_reused ? "true" : "false");
      out << ",\"final_dp_attempted\":" << (result->final_dp_attempted ? "true" : "false")
        << ",\"final_dp_execution_status\":";
      write_currency_json_string(out, result->final_dp_execution_status);
      out << ",\"final_adopted_dp_source\":";
      write_currency_json_string(out, result->final_adopted_dp_source);
      out << ",\"final_adopted_dp_matrix_kind\":";
      write_currency_json_string(out, result->final_adopted_dp_matrix_kind);
      out << ",\"final_adopted_dp_matrix_revision\":";
      if (result->final_adopted_dp_matrix_revision) {out << *result->final_adopted_dp_matrix_revision;} else {out << "null";}
      out << ",\"final_adopted_dp_matrix_digest\":";
      if (result->final_adopted_dp_matrix_digest) {
        write_currency_json_string(out, *result->final_adopted_dp_matrix_digest);
      } else {out << "null";}
      out << ",\"final_adopted_dp_candidate_mapping_digest\":";
      if (result->final_adopted_dp_candidate_mapping_digest) {
        write_currency_json_string(out, *result->final_adopted_dp_candidate_mapping_digest);
      } else {out << "null";}
      out << ",\"final_adopted_dp_planning_horizon\":" << result->final_adopted_dp_planning_horizon;
      out << ",\"query_diagnostics\":[";
      const auto diagnostics = oracle ? oracle->query_diagnostics() : std::vector<RealRosQueryDiagnostic>{};
      for (std::size_t i = 0; i < diagnostics.size(); ++i) {
        if (i) {out << ',';}
        const auto & diagnostic = diagnostics[i];
        out << "{\"query_id\":" << diagnostic.query_id << ",\"status\":"
          << static_cast<int>(diagnostic.execution.status)
          << ",\"status_name\":";
        write_currency_json_string(out, to_string(diagnostic.execution.status));
        out << ",\"action_status_name\":";
        write_currency_json_string(out, to_string(diagnostic.execution.execution.status));
        out << ",\"planner_error_code\":" << diagnostic.execution.execution.planner_error_code
          << ",\"planner_message\":";
        write_currency_json_string(out, diagnostic.execution.execution.planner_message);
        out << ",\"raw_action_terminal\":";
        write_currency_json_string(out, diagnostic.execution.execution.raw_action_terminal);
        out << ",\"action_terminal_confirmed\":"
          << (diagnostic.execution.action_terminal_confirmed ? "true" : "false")
          << ",\"cleanup\":";
        write_currency_json_string(out, to_string(diagnostic.execution.cleanup));
        out << ",\"reason\":";
        write_currency_json_string(out, diagnostic.execution.reason);
        out << ",\"admission\":";
        if (diagnostic.admission) {
          write_currency_json_string(out, cost_admission_string(diagnostic.admission->admission));
        } else {
          out << "null";
        }
        out << '}';
      }
      out << "],";
      const auto currency = currency_observability_enabled_ && oracle ?
        oracle->currency_diagnostics() : std::vector<RealRosCurrencyDiagnostic>{};
      const bool truncated = oracle && oracle->currency_diagnostics_truncated();
      const auto dropped = oracle ? oracle->dropped_currency_observation_count() : 0U;
      out << "\"currency_observability_enabled\":"
        << (currency_observability_enabled_ ? "true" : "false") << ',';
      write_currency_diagnostics_json(out, currency, truncated, dropped);
      const auto pair_stats = oracle ? oracle->raw_costmap_pair_observer_stats() :
        RawCostmapPairObserverStats{};
      out << ",\"raw_costmap_pair_observer\":{"
        << "\"accepted\":" << pair_stats.accepted
        << ",\"written\":" << pair_stats.written
        << ",\"dropped_queue_full\":" << pair_stats.dropped_queue_full
        << ",\"dropped_record_limit\":" << pair_stats.dropped_record_limit
        << ",\"dropped_episode_limit\":" << pair_stats.dropped_episode_limit
        << ",\"dropped_missing_pair\":" << pair_stats.dropped_missing_pair
        << ",\"dropped_write_failure\":" << pair_stats.dropped_write_failure
        << ",\"pair_write_failure\":" << pair_stats.pair_write_failure
        << ",\"event_write_failure\":" << pair_stats.event_write_failure
        << ",\"filename_conflicts\":" << pair_stats.filename_conflicts
        << ",\"queue_high_watermark\":" << pair_stats.queue_high_watermark
        << ",\"queued\":" << pair_stats.queued
        << ",\"reserved_bytes\":" << pair_stats.reserved_bytes
        << ",\"outstanding_bytes\":" << pair_stats.outstanding_bytes
        << ",\"written_bytes\":" << pair_stats.written_bytes
        << ",\"write_time_ns\":"
        << std::chrono::duration_cast<std::chrono::nanoseconds>(pair_stats.write_time).count() << '}';
      out << "}\n";
      write_atomic_text_file(path, out.str());
    } catch (const std::exception & error) {
      RCLCPP_ERROR(get_logger(), "Failed to write TAG_CH2 trace audit: %s", error.what());
    }
  }

  std::string source_revision_; std::string output_directory_; PlannerConfigurationIdentity planner_;
  std::string strategy_name_;
  bool currency_observability_enabled_{true};
  bool lightweight_raw_cost_currency_enabled_{false};
  bool raw_costmap_pair_observability_enabled_{false};
  bool full_plancost_mode_{false};
  FrontierBatchAdapterConfig candidate_adapter_config_;
  double server_wait_seconds_{5.0}, query_seconds_{10.0}, cleanup_seconds_{5.0};
  double oracle_query_wait_seconds_{16.0}, oracle_cleanup_wait_seconds_{6.0};
  std::size_t episode_query_budget_{45U};
  std::shared_ptr<std::atomic<std::size_t>> query_submission_counter_{
    std::make_shared<std::atomic<std::size_t>>(0U)};
  QueryConfigurationValues values_; FrozenQueryConfiguration configuration_;
  DecisionCycleConfig decision_config_; std::size_t planning_horizon_{4U};
  std::uint64_t run_id_{1U}, snapshot_id_{0U}, pool_id_{0U}, freeze_id_{0U};
  SteadyDuration risk_max_age_{}; FastCorridorWorkspace workspace_;
  std::shared_ptr<MapSnapshotStore> maps_; std::shared_ptr<FrontierBatchStore> candidates_;
  std::shared_ptr<RawCostmapPairObserverEpisodeBudget> raw_costmap_pair_budget_;
  std::shared_ptr<RawCostmapPairObserver> raw_costmap_pair_observer_;
  std::shared_ptr<RealRosDecisionOracle> oracle_; std::thread worker_; std::mutex mutex_;
  mutable std::mutex motion_mutex_;
  std::optional<std::pair<double, double>> previous_motion_pose_;
  std::optional<std::pair<double, double>> last_motion_pose_;
  std::chrono::steady_clock::time_point last_motion_pose_time_{};
  rclcpp::JumpHandler::SharedPtr jump_handler_;
  std::atomic<bool> worker_done_{false};
  bool cleanup_requested_{false};
  bool active_cancelled_{false};
  bool safety_blocked_{false};
  std::optional<frontier_exploration_ros2::msg::TagCh2DecisionRequest> active_request_;
  MatrixStart matrix_start_;
  std::optional<SteadyTimePoint> matrix_wait_started_;
  std::optional<frontier_exploration_ros2::msg::TagCh2DecisionRequest> pending_request_;
  SteadyTimePoint preparation_started_{};
  std::uint64_t preparation_attempts_{0U};
  std::string preparation_failure_reason_;
  std::uint8_t preparation_failure_ros_status_{
    frontier_exploration_ros2::msg::TagCh2DecisionResult::STATUS_NO_VALID_DECISION};
  std::optional<std::uint8_t> preparation_failure_full_status_;
  std::optional<FullCurrencyObservation> last_initial_currency_;
  std::optional<FrozenSourceIdentity> last_initial_identity_;
  std::set<std::string> initial_currency_observation_keys_;
  std::chrono::steady_clock::time_point decision_started_{};
  std::optional<frontier_exploration_ros2::msg::TagCh2FrontierBatch> active_batch_;
  std::optional<DecisionResult> worker_result_;
  std::string worker_error_;
  std::optional<RosFrozenDecisionBundle> active_bundle_;
  std::shared_ptr<const JointDecisionSnapshot> last_preparation_snapshot_;
  std::optional<SteadyTimePoint> active_decision_deadline_;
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

#ifdef TAG_CH2_ONLINE_DECISION_TEST_SEAM
std::shared_ptr<rclcpp::Node> tag_ch2::ros_adapter::tag_ch2_test_make_online_decision_node(
  const rclcpp::NodeOptions & options)
{
  return std::make_shared<tag_ch2::ros_adapter::OnlineDecisionNode>(options);
}
#endif

#ifndef TAG_CH2_ONLINE_DECISION_TEST_SEAM
int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  try {rclcpp::spin(std::make_shared<tag_ch2::ros_adapter::OnlineDecisionNode>());}
  catch (const std::exception & exc) {std::cerr << "tag_ch2_online_decision_node: " << exc.what() << std::endl; rclcpp::shutdown(); return 1;}
  rclcpp::shutdown(); return 0;
}
#endif
