#include "tag_ch2_ros_adapter/tag_ch2_frontier_batch_adapter.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_joint_snapshot.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_map_snapshot.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_nav2_planner_adapter.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_query_configuration.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_query_lifecycle.hpp"

#include <rclcpp/rclcpp.hpp>
#include <rclcpp_action/rclcpp_action.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace tag_ch2::ros_adapter
{
using ComputePath = nav2_msgs::action::ComputePathToPose;
using GoalHandle = rclcpp_action::ClientGoalHandle<ComputePath>;
using SteadyClock = std::chrono::steady_clock;

namespace
{
std::string csv_string(const std::string & value)
{
  std::string output{"\""};
  for (const char character : value) {
    output += character == '\"' ? "\"\"" : std::string(1U, character);
  }
  return output + "\"";
}

std::string json_string(const std::string & value)
{
  std::ostringstream output;
  output << '\"';
  for (const char character : value) {
    switch (character) {
      case '\\': output << "\\\\"; break;
      case '\"': output << "\\\""; break;
      case '\n': output << "\\n"; break;
      case '\r': output << "\\r"; break;
      case '\t': output << "\\t"; break;
      default: output << character; break;
    }
  }
  output << '\"';
  return output.str();
}

template<typename Value>
void optional_csv(std::ostream & output, const std::optional<Value> & value)
{
  if (value) {output << *value;}
}

Nav2ActionTerminal terminal_from_result(rclcpp_action::ResultCode code)
{
  if (code == rclcpp_action::ResultCode::SUCCEEDED) {
    return Nav2ActionTerminal::SUCCEEDED;
  }
  if (code == rclcpp_action::ResultCode::CANCELED) {
    return Nav2ActionTerminal::CANCELED;
  }
  return Nav2ActionTerminal::ABORTED;
}
}  // namespace

struct QueryRecord
{
  std::uint64_t query_id{};
  std::shared_ptr<const PlannerQueryRequest> request;
  bool submitted{};
  std::size_t submitted_count{};
  std::size_t remaining_budget{};
  PlannerQueryStatus status{PlannerQueryStatus::INVALID_REQUEST};
  std::string action_terminal{"NOT_SENT"};
  std::int32_t nav2_error_code{-1};
  std::string planner_message;
  std::string reason;
  JointSnapshotCurrencyStatus pre_currency{JointSnapshotCurrencyStatus::CURRENT};
  JointSnapshotCurrencyStatus post_currency{JointSnapshotCurrencyStatus::CURRENT};
  std::string pre_currency_reason;
  std::string post_currency_reason;
  CleanupStatus cleanup{CleanupStatus::NOT_REQUIRED};
  bool cancel_requested{};
  bool cancel_response_received{};
  bool cancel_response_accepted{};
  std::optional<Point2d> path_start;
  std::optional<Point2d> path_goal;
  std::optional<double> path_length;
  std::optional<double> start_deviation;
  std::optional<double> goal_deviation;
  std::optional<double> heuristic_cost;
  std::optional<double> diagnostic_refined_cost;
  std::optional<double> current_refined_cost;
  std::optional<double> client_seconds;
  std::optional<double> nav2_planning_seconds;
};

class BoundedEdgeQuery final : public rclcpp::Node
{
public:
  BoundedEdgeQuery() : Node("tag_ch2_single_edge_query")
  {
    if (!get_parameter("use_sim_time").as_bool()) {
      throw std::invalid_argument("use_sim_time=true required");
    }
    revision_ = declare_parameter<std::string>("required_source_revision", "");
    if (revision_.size() != 40U) {
      throw std::invalid_argument("required_source_revision must be a full SHA");
    }
    algorithm_source_revision_ = declare_parameter<std::string>(
      "algorithm_source_revision", "");
    if (algorithm_source_revision_.size() != 40U) {
      throw std::invalid_argument("algorithm_source_revision must be a full SHA");
    }
    relation_mode_ = declare_parameter<std::string>("relation_mode", "robot_to_frontier");
    if (relation_mode_ != "robot_to_frontier" &&
      relation_mode_ != "frontier_to_frontier" && relation_mode_ != "deterministic")
    {
      throw std::invalid_argument(
              "relation_mode must be robot_to_frontier, frontier_to_frontier, or deterministic");
    }
    output_directory_ = declare_parameter<std::string>(
      "output_directory", "/tmp/tag_ch2_b3_3_evidence");
    std::filesystem::create_directories(output_directory_);
    server_wait_timeout_s_ = declare_parameter("server_wait_timeout_s", 5.0);
    query_deadline_s_ = declare_parameter("query_deadline_s", 10.0);
    cleanup_timeout_s_ = declare_parameter("cleanup_timeout_s", 5.0);
    preparation_timeout_s_ = declare_parameter("preparation_timeout_s", 30.0);
    total_deadline_s_ = declare_parameter("total_deadline_s", 60.0);
    const auto maximum = declare_parameter<std::int64_t>("max_queries", 1);
    if (maximum <= 0 || maximum > 100 || !positive(server_wait_timeout_s_) ||
      !positive(query_deadline_s_) || !positive(cleanup_timeout_s_) ||
      !positive(preparation_timeout_s_) || !positive(total_deadline_s_))
    {
      throw std::invalid_argument("query budgets and deadlines must be finite and positive");
    }
    budget_.maximum = static_cast<std::size_t>(maximum);

    QueryConfigurationValues configuration_values;
    configuration_values.distance_weight = declare_parameter("distance_weight", 1.0);
    configuration_values.sensor_range_m = declare_parameter("sensor_range_m", 0.0);
    configuration_values.gain_exponent = declare_parameter("gain_exponent", 0.0);
    configuration_values.endpoint_policy = declare_parameter<std::string>(
      "endpoint_policy", "REQUEST_ENDPOINT_ADJUSTED");
    configuration_values.start_tolerance_m = declare_parameter("start_tolerance_m", 0.0);
    configuration_values.goal_tolerance_m = declare_parameter("goal_tolerance_m", 0.0);
    configuration_values.cost_epsilon = declare_parameter("cost_epsilon", 1.0e-9);
    configuration_values.corridor_half_width_m = declare_parameter(
      "corridor_half_width_m", 0.5);
    configuration_values.occupied_threshold = declare_parameter("occupied_threshold", 65);
    configuration_values.risk_weight_occupied = declare_parameter(
      "risk_weight_occupied", 0.4);
    configuration_values.risk_weight_unknown = declare_parameter("risk_weight_unknown", 0.2);
    configuration_values.risk_weight_navigation_cost = declare_parameter(
      "risk_weight_navigation_cost", 0.4);
    const auto max_candidates = declare_parameter<std::int64_t>("max_candidates", 12);
    if (max_candidates <= 0) {
      throw std::invalid_argument("max_candidates must be positive");
    }
    configuration_values.max_candidates = static_cast<std::size_t>(max_candidates);
    configuration_values.max_candidate_map_time_delta_ns = declare_parameter<std::int64_t>(
      "max_candidate_map_time_delta_ns", 2000000000LL);
    configuration_ = make_frozen_query_configuration(configuration_values);
    FreshnessPolicy policy;
    maps_ = std::make_unique<MapSnapshotStore>(policy);
    FrontierBatchAdapterConfig config;
    config.accepted_source_revisions = {revision_};
    batches_ = std::make_unique<FrontierBatchStore>(config);
    action_ = rclcpp_action::create_client<ComputePath>(this, "/compute_path_to_pose");
    const auto map_topic = declare_parameter<std::string>("occupancy_topic", "/map");
    const auto cost_topic = declare_parameter<std::string>(
      "raw_cost_topic", "/global_costmap/costmap_raw");
    const auto batch_topic = declare_parameter<std::string>(
      "candidate_topic", "/explore/tag_ch2/frontier_batch");
    map_sub_ = create_subscription<nav_msgs::msg::OccupancyGrid>(map_topic,
      rclcpp::QoS(10).reliable().transient_local(),
      [this](nav_msgs::msg::OccupancyGrid::ConstSharedPtr message) {receive_map(*message);});
    cost_sub_ = create_subscription<nav2_msgs::msg::Costmap>(cost_topic,
      rclcpp::QoS(10).reliable().durability_volatile(),
      [this](nav2_msgs::msg::Costmap::ConstSharedPtr message) {receive_cost(*message);});
    batch_sub_ = create_subscription<frontier_exploration_ros2::msg::TagCh2FrontierBatch>(
      batch_topic, rclcpp::QoS(10).reliable().durability_volatile(),
      [this](frontier_exploration_ros2::msg::TagCh2FrontierBatch::ConstSharedPtr message) {
        const auto result = batches_->receive(*message);
        if (!result.batch) {last_preparation_reason_ = result.reason;}
      });
    started_ = SteadyClock::now();
    timer_ = create_wall_timer(std::chrono::milliseconds(50), [this]() {tick();});
  }

private:
  static bool positive(double value)
  {
    return std::isfinite(value) && value > 0.0;
  }

  void receive_map(const nav_msgs::msg::OccupancyGrid & message)
  {
    try {
      maps_->receive_occupancy(message, get_clock()->now().nanoseconds());
    } catch (const std::exception & error) {
      last_preparation_reason_ = error.what();
    }
  }

  void receive_cost(const nav2_msgs::msg::Costmap & message)
  {
    try {
      maps_->receive_cost(message, get_clock()->now().nanoseconds());
    } catch (const std::exception & error) {
      last_preparation_reason_ = error.what();
    }
  }

  double elapsed_since(SteadyClock::time_point point) const
  {
    return std::chrono::duration<double>(SteadyClock::now() - point).count();
  }

  void tick()
  {
    if (finished_) {return;}
    const auto now = SteadyClock::now();
    if (!snapshot_) {
      if (elapsed_since(started_) >= preparation_timeout_s_) {
        finish_batch("PREPARATION_TIMEOUT: " + last_preparation_reason_);
        return;
      }
      prepare_snapshot();
      return;
    }
    if (elapsed_since(started_) >= total_deadline_s_) {
      stop_after_current_ = true;
      stop_reason_ = "TOTAL_DEADLINE";
      if (!lifecycle_) {
        finish_batch(stop_reason_);
        return;
      }
      if (lifecycle_->phase() == QueryPhase::WAITING_FOR_SERVER) {
        finalize_without_action(PlannerQueryStatus::TIMEOUT,
          "batch total deadline expired before goal submission", true);
        return;
      }
      handle_lifecycle_event(lifecycle_->request_timeout(now));
    }
    if (!lifecycle_) {
      begin_next_query(now);
      return;
    }
    if (lifecycle_->phase() == QueryPhase::WAITING_FOR_SERVER) {
      const auto event = lifecycle_->observe_server(action_->action_server_is_ready(), now);
      if (event.command == LifecycleCommand::SEND_GOAL) {
        submit_goal(now);
      } else if (event.status == PlannerQueryStatus::SERVER_UNAVAILABLE) {
        finalize_without_action(PlannerQueryStatus::SERVER_UNAVAILABLE,
          "action server wait deadline exceeded", true);
      }
      return;
    }
    handle_lifecycle_event(lifecycle_->observe_deadlines(now));
  }

  void prepare_snapshot()
  {
    const auto batch = batches_->latest();
    if (!batch) {
      last_preparation_reason_ = "waiting for a valid formal candidate batch";
      return;
    }
    const auto capture = maps_->capture(get_clock()->now().nanoseconds());
    if (!capture.snapshot) {
      last_preparation_reason_ = capture.reason;
      return;
    }
    JointSnapshotBuildRequest request;
    request.joint_snapshot_id = 1U;
    request.candidate_pool_snapshot_id = 1U;
    request.maps = capture.snapshot;
    request.batch = batch;
    request.required_source_revision = revision_;
    request.max_candidates = configuration_.values.max_candidates;
    request.unified_cost = configuration_.unified_cost;
    request.local_parameter_version = configuration_.local_parameter_version;
    request.risk_configuration = configuration_.risk_configuration;
    request.max_candidate_map_time_delta_ns =
      configuration_.values.max_candidate_map_time_delta_ns;
    request.map_evidence.claimed_status = SourceAssociationStatus::NOT_VERIFIED;
    const auto built = build_joint_decision_snapshot(request, workspace_);
    if (!built.snapshot ||
      (built.status != JointSnapshotBuildStatus::VALID_MAP_ASSOCIATION_NOT_VERIFIED &&
      built.status != JointSnapshotBuildStatus::VALID))
    {
      last_preparation_reason_ = built.reason;
      return;
    }
    snapshot_ = built.snapshot;
    relations_ = snapshot_->candidate_pool()->relations();
    std::stable_sort(relations_.begin(), relations_.end(),
      [](const DirectedAccessRelation & left, const DirectedAccessRelation & right) {
        return std::make_tuple(left.source_node_id == 0U ? 0 : 1,
                 left.source_node_id, left.target_node_id) <
               std::make_tuple(right.source_node_id == 0U ? 0 : 1,
                 right.source_node_id, right.target_node_id);
      });
    relations_.erase(std::remove_if(relations_.begin(), relations_.end(),
      [this](const DirectedAccessRelation & relation) {
        if (relation_mode_ == "robot_to_frontier") {return relation.source_node_id != 0U;}
        if (relation_mode_ == "frontier_to_frontier") {return relation.source_node_id == 0U;}
        return false;
      }), relations_.end());
    if (relations_.empty()) {
      finish_batch("requested frozen relation set is empty");
      return;
    }
    RCLCPP_INFO(get_logger(), "froze joint snapshot %lu with %zu ordered relations",
      snapshot_->snapshot_id(), relations_.size());
    begin_next_query(SteadyClock::now());
    if (lifecycle_ && lifecycle_->phase() == QueryPhase::WAITING_FOR_SERVER &&
      action_->action_server_is_ready())
    {
      submit_goal(SteadyClock::now());
    }
  }

  void begin_next_query(SteadyClock::time_point now)
  {
    if (stop_after_current_) {
      finish_batch(stop_reason_);
      return;
    }
    if (!budget_.can_submit() || relation_index_ >= relations_.size()) {
      finish_batch(!budget_.can_submit() ? "QUERY_BUDGET_EXHAUSTED" : "RELATIONS_EXHAUSTED");
      return;
    }
    const auto & relation = relations_[relation_index_];
    const auto built = build_planner_query_request(
      snapshot_, relation.source_node_id, relation.target_node_id);
    if (!built.request) {
      ++relation_index_;
      QueryRecord record;
      record.query_id = next_query_id_++;
      record.status = built.status;
      record.reason = built.reason;
      record.submitted_count = budget_.submitted;
      record.remaining_budget = budget_.remaining();
      records_.push_back(std::move(record));
      return;
    }
    request_ = std::make_shared<const PlannerQueryRequest>(*built.request);
    current_ = QueryRecord{};
    current_->query_id = next_query_id_++;
    current_->request = request_;
    current_->heuristic_cost = request_->heuristic_cost;
    current_->submitted_count = budget_.submitted;
    current_->remaining_budget = budget_.remaining();
    lifecycle_ = std::make_unique<QueryLifecycle>(
      server_wait_timeout_s_, query_deadline_s_, cleanup_timeout_s_);
    lifecycle_->begin_waiting(now);
  }

  JointSnapshotCurrencyResult currency() const
  {
    const auto latest = batches_->latest();
    if (!latest) {
      return {JointSnapshotCurrencyStatus::CANDIDATE_BATCH_CHANGED,
        "latest formal candidate batch unavailable"};
    }
    return check_joint_snapshot_currency(
      *snapshot_, *maps_, latest->metadata, configuration_.local_parameter_version);
  }

  void submit_goal(SteadyClock::time_point now)
  {
    const auto pre = currency();
    current_->pre_currency = pre.status;
    current_->pre_currency_reason = pre.reason;
    if (pre.status != JointSnapshotCurrencyStatus::CURRENT) {
      current_->post_currency = pre.status;
      current_->post_currency_reason = pre.reason;
      finalize_without_action(PlannerQueryStatus::STALE,
        "pre-query frozen snapshot currency check failed: " + pre.reason, true);
      return;
    }
    if (!budget_.record_submission()) {
      finish_batch("QUERY_BUDGET_EXHAUSTED");
      return;
    }
    current_->submitted = true;
    current_->submitted_count = budget_.submitted;
    current_->remaining_budget = budget_.remaining();
    submitted_at_ = now;
    lifecycle_->goal_submitted(current_->query_id, now);
    const auto ros_now = get_clock()->now();
    const auto goal = make_compute_path_goal(*request_, static_cast<std::int32_t>(ros_now.seconds()),
      static_cast<std::uint32_t>(ros_now.nanoseconds() % 1000000000LL));
    const std::uint64_t query_id = current_->query_id;
    rclcpp_action::Client<ComputePath>::SendGoalOptions options;
    options.goal_response_callback = [this, query_id](GoalHandle::SharedPtr handle) {
      if (!is_current(query_id)) {return;}
      handle_ = handle;
      const auto event = lifecycle_->goal_response(static_cast<bool>(handle), SteadyClock::now());
      if (!handle) {
        if (lifecycle_->locked_status() == PlannerQueryStatus::TIMEOUT) {
          finalize_timeout("late goal response rejected after client timeout");
        } else {
          PlannerExecutionResult execution;
          execution.status = PlannerExecutionStatus::PLANNER_FAILURE;
          execution.planner_message = "action goal rejected";
          execution.elapsed_seconds = elapsed_since(submitted_at_);
          finalize_result(adapt_planner_execution_result(*request_, execution));
        }
      } else if (event.command == LifecycleCommand::CANCEL_GOAL) {
        request_cancel(query_id);
      }
    };
    options.result_callback = [this, query_id](const GoalHandle::WrappedResult & wrapped) {
      if (!is_current(query_id)) {return;}
      handle_result(wrapped);
    };
    action_->async_send_goal(goal, options);
  }

  bool is_current(std::uint64_t query_id) const
  {
    return current_ && lifecycle_ && lifecycle_->query_id() == query_id;
  }

  void request_cancel(std::uint64_t query_id)
  {
    if (!is_current(query_id) || !handle_ || current_->cancel_requested) {return;}
    current_->cancel_requested = true;
    action_->async_cancel_goal(handle_, [this, query_id](auto response) {
      if (!is_current(query_id)) {return;}
      current_->cancel_response_received = true;
      current_->cancel_response_accepted = response && response->return_code == 0;
      lifecycle_->cancel_response(current_->cancel_response_accepted);
    });
  }

  void handle_lifecycle_event(const LifecycleEvent & event)
  {
    if (!current_ || !lifecycle_) {return;}
    if (event.result_locked && event.status == PlannerQueryStatus::TIMEOUT) {
      current_->action_terminal = "CLIENT_TIMEOUT_NO_TERMINAL";
    }
    if (event.command == LifecycleCommand::CANCEL_GOAL) {
      request_cancel(current_->query_id);
    } else if (event.command == LifecycleCommand::STOP_BATCH &&
      lifecycle_->cleanup() == CleanupStatus::UNCONFIRMED)
    {
      finalize_timeout("action cleanup remained unconfirmed at its deadline");
      stop_after_current_ = true;
      stop_reason_ = "UNCONFIRMED_ACTION_CLEANUP";
    }
  }

  void handle_result(const GoalHandle::WrappedResult & wrapped)
  {
    const auto terminal = terminal_from_result(wrapped.code);
    current_->action_terminal = terminal == Nav2ActionTerminal::SUCCEEDED ? "SUCCEEDED" :
      (terminal == Nav2ActionTerminal::CANCELED ? "CANCELED" : "ABORTED");
    std::optional<nav_msgs::msg::Path> path;
    std::optional<std::uint16_t> code;
    std::optional<double> planning;
    if (wrapped.result) {
      path = wrapped.result->path;
      code = wrapped.result->error_code;
      planning = wrapped.result->planning_time.sec +
        wrapped.result->planning_time.nanosec * 1.0e-9;
    }
    auto execution = adapt_nav2_action_result(
      terminal, code, path, "Nav2 action terminal", planning);
    execution.elapsed_seconds = elapsed_since(submitted_at_);
    auto result = adapt_planner_execution_result(*request_, execution);
    const bool timed_out = lifecycle_->locked_status() == PlannerQueryStatus::TIMEOUT &&
      lifecycle_->phase() == QueryPhase::CLEANUP;
    lifecycle_->result(result.status);
    if (timed_out) {
      finalize_timeout("late action terminal observed after client timeout");
      return;
    }
    finalize_result(std::move(result));
  }

  void finalize_timeout(const std::string & reason)
  {
    PlannerExecutionResult execution;
    execution.status = PlannerExecutionStatus::TIMEOUT;
    execution.planner_message = reason;
    execution.elapsed_seconds = elapsed_since(submitted_at_);
    auto result = adapt_planner_execution_result(*request_, execution);
    result.status = PlannerQueryStatus::TIMEOUT;
    result.refined_cost.reset();
    finalize_result(std::move(result));
  }

  void finalize_without_action(PlannerQueryStatus status, const std::string & reason,
    bool stop_batch)
  {
    if (current_) {
      current_->status = status;
      current_->reason = reason;
      current_->cleanup = lifecycle_ ? lifecycle_->cleanup() : CleanupStatus::NOT_REQUIRED;
      records_.push_back(std::move(*current_));
    }
    reset_current();
    ++relation_index_;
    if (stop_batch) {
      stop_after_current_ = true;
      stop_reason_ = reason;
    }
  }

  void finalize_result(PlannerQueryResult result)
  {
    const auto post = currency();
    current_->post_currency = post.status;
    current_->post_currency_reason = post.reason;
    const auto gated = gate_planner_result_by_currency(
      std::move(result), current_->pre_currency, post.status);
    current_->status = gated.result.status;
    current_->nav2_error_code = gated.result.planner_error_code;
    current_->planner_message = gated.result.planner_message;
    current_->reason = gated.result.reason;
    current_->path_start = gated.result.path_start;
    current_->path_goal = gated.result.path_goal;
    current_->path_length = gated.result.path_polyline_length;
    current_->heuristic_cost = gated.result.heuristic_cost;
    current_->diagnostic_refined_cost = gated.diagnostic_refined_cost;
    current_->current_refined_cost = gated.current_refined_cost;
    current_->client_seconds = gated.result.elapsed_seconds;
    current_->nav2_planning_seconds = gated.result.nav2_planning_seconds;
    current_->cleanup = lifecycle_->cleanup();
    if (current_->path_start) {
      current_->start_deviation = euclidean_distance(
        request_->start.position, *current_->path_start);
    }
    if (current_->path_goal) {
      current_->goal_deviation = euclidean_distance(
        request_->goal.position, *current_->path_goal);
    }
    const bool stale = post.status != JointSnapshotCurrencyStatus::CURRENT;
    const bool cleanup_failed = current_->cleanup == CleanupStatus::UNCONFIRMED;
    records_.push_back(std::move(*current_));
    reset_current();
    ++relation_index_;
    if (stale) {
      stop_after_current_ = true;
      stop_reason_ = "POST_QUERY_SNAPSHOT_STALE";
    } else if (cleanup_failed) {
      stop_after_current_ = true;
      stop_reason_ = "UNCONFIRMED_ACTION_CLEANUP";
    } else if (budget_.can_submit() && relation_index_ < relations_.size()) {
      begin_next_query(SteadyClock::now());
      if (lifecycle_ && lifecycle_->phase() == QueryPhase::WAITING_FOR_SERVER &&
        action_->action_server_is_ready())
      {
        submit_goal(SteadyClock::now());
      }
    }
  }

  void reset_current()
  {
    handle_.reset();
    lifecycle_.reset();
    request_.reset();
    current_.reset();
  }

  void finish_batch(const std::string & reason)
  {
    if (finished_) {return;}
    finished_ = true;
    stop_reason_ = reason;
    write_evidence();
    RCLCPP_INFO(get_logger(), "B3.3 batch finished: %s, submitted=%zu, records=%zu",
      stop_reason_.c_str(), budget_.submitted, records_.size());
    rclcpp::shutdown();
  }

  void write_evidence() const
  {
    const auto csv_path = std::filesystem::path(output_directory_) /
      "TAG_CH2_B3_3_MULTI_EDGE.csv";
    std::ofstream csv(csv_path);
    csv << "query_id,source_node,target_node,joint_snapshot_id,candidate_pool_snapshot_id,"
      "map_snapshot_id,map_epoch,occupancy_content_version,cost_content_version,session_id,"
      "batch_id,source_revision,parameter_fingerprint,local_parameter_version,start_x,start_y,"
      "start_yaw,goal_x,goal_y,goal_yaw,frame,planner_id,submitted,submitted_count,remaining_budget,"
      "status,action_terminal,nav2_error_code,pre_currency,post_currency,path_start_x,path_start_y,"
      "path_goal_x,path_goal_y,path_length,start_deviation,goal_deviation,heuristic_cost,"
      "diagnostic_refined_cost,current_refined_cost,client_seconds,nav2_planning_seconds,cleanup,"
      "cancel_requested,cancel_response_received,cancel_response_accepted,pre_currency_reason,"
      "post_currency_reason,reason,planner_message\n";
    csv << std::setprecision(17);
    for (const auto & record : records_) {
      const auto & request = record.request;
      csv << record.query_id << ',';
      if (request) {
        const auto & identity = request->identity;
        csv << identity.source_node_id << ',' << identity.target_node_id << ','
            << identity.joint_snapshot_id << ',' << identity.candidate_pool_snapshot_id << ','
            << identity.map_snapshot_id << ',' << identity.map_epoch << ','
            << identity.occupancy_content_version << ',' << identity.cost_content_version << ','
            << csv_string(identity.candidate_session_id) << ',' << identity.candidate_batch_id << ','
            << csv_string(identity.source_revision) << ',' << identity.parameter_fingerprint << ','
            << identity.local_parameter_version << ',' << request->start.position.x << ','
            << request->start.position.y << ',' << request->start.yaw << ','
            << request->goal.position.x << ',' << request->goal.position.y << ','
            << request->goal.yaw << ',' << csv_string(request->start.frame_id) << ','
            << csv_string(request->planner_id) << ',';
      } else {
        csv << "0,0,0,0,0,0,0,0,\"\",0,\"\",0,0,,,,,,,\"\",\"\",";
      }
      csv << (record.submitted ? 1 : 0) << ',' << record.submitted_count << ','
          << record.remaining_budget << ',' << to_string(record.status) << ','
          << record.action_terminal << ',' << record.nav2_error_code << ','
          << to_string(record.pre_currency) << ',' << to_string(record.post_currency) << ',';
      if (record.path_start) {csv << record.path_start->x;} csv << ',';
      if (record.path_start) {csv << record.path_start->y;} csv << ',';
      if (record.path_goal) {csv << record.path_goal->x;} csv << ',';
      if (record.path_goal) {csv << record.path_goal->y;} csv << ',';
      optional_csv(csv, record.path_length); csv << ',';
      optional_csv(csv, record.start_deviation); csv << ',';
      optional_csv(csv, record.goal_deviation); csv << ',';
      optional_csv(csv, record.heuristic_cost); csv << ',';
      optional_csv(csv, record.diagnostic_refined_cost); csv << ',';
      optional_csv(csv, record.current_refined_cost); csv << ',';
      optional_csv(csv, record.client_seconds); csv << ',';
      optional_csv(csv, record.nav2_planning_seconds); csv << ',';
      csv << to_string(record.cleanup) << ',' << (record.cancel_requested ? 1 : 0) << ','
          << (record.cancel_response_received ? 1 : 0) << ','
          << (record.cancel_response_accepted ? 1 : 0) << ','
          << csv_string(record.pre_currency_reason) << ','
          << csv_string(record.post_currency_reason) << ',' << csv_string(record.reason) << ','
          << csv_string(record.planner_message) << '\n';
    }
    const auto summary_path = std::filesystem::path(output_directory_) /
      "TAG_CH2_B3_3_SUMMARY.json";
    std::ofstream summary(summary_path);
    summary << std::setprecision(17);
    std::size_t attempted = 0U;
    std::size_t refined = 0U;
    std::size_t stale = 0U;
    for (const auto & record : records_) {
      attempted += record.submitted ? 1U : 0U;
      refined += record.current_refined_cost ? 1U : 0U;
      stale += record.status == PlannerQueryStatus::STALE ? 1U : 0U;
    }
    summary << "{\n  \"evidence_class\": \"REAL_ROS_VERIFIED\",\n"
      << "  \"algorithm_source_revision\": " << json_string(algorithm_source_revision_) << ",\n"
      << "  \"source_revision\": " << json_string(revision_) << ",\n"
      << "  \"relation_mode\": " << json_string(relation_mode_) << ",\n"
      << "  \"stop_reason\": " << json_string(stop_reason_) << ",\n"
      << "  \"max_queries\": " << budget_.maximum << ",\n"
      << "  \"submitted\": " << budget_.submitted << ",\n"
      << "  \"attempted\": " << attempted << ",\n"
      << "  \"refined_current\": " << refined << ",\n"
      << "  \"stale\": " << stale << ",\n"
      << "  \"records\": " << records_.size() << ",\n"
      << "  \"configuration\": {\n"
      << "    \"canonical\": " << json_string(configuration_.canonical) << ",\n"
      << "    \"local_parameter_version\": " << configuration_.local_parameter_version << ",\n"
      << "    \"distance_weight\": " << configuration_.values.distance_weight << ",\n"
      << "    \"sensor_range_m\": " << configuration_.values.sensor_range_m << ",\n"
      << "    \"gain_exponent\": " << configuration_.values.gain_exponent << ",\n"
      << "    \"endpoint_policy\": " << json_string(configuration_.values.endpoint_policy) << ",\n"
      << "    \"start_tolerance_m\": " << configuration_.values.start_tolerance_m << ",\n"
      << "    \"goal_tolerance_m\": " << configuration_.values.goal_tolerance_m << ",\n"
      << "    \"cost_epsilon\": " << configuration_.values.cost_epsilon << ",\n"
      << "    \"corridor_half_width_m\": " << configuration_.values.corridor_half_width_m << ",\n"
      << "    \"occupied_threshold\": " << configuration_.values.occupied_threshold << ",\n"
      << "    \"risk_weight_occupied\": " << configuration_.values.risk_weight_occupied << ",\n"
      << "    \"risk_weight_unknown\": " << configuration_.values.risk_weight_unknown << ",\n"
      << "    \"risk_weight_navigation_cost\": "
      << configuration_.values.risk_weight_navigation_cost << ",\n"
      << "    \"max_candidates\": " << configuration_.values.max_candidates << ",\n"
      << "    \"max_candidate_map_time_delta_ns\": "
      << configuration_.values.max_candidate_map_time_delta_ns << "\n  },\n"
      << "  \"strict_map_association\": \"NOT_VERIFIED\",\n"
      << "  \"nav2_internal_costmap_frozen\": \"NOT_VERIFIED\"\n}\n";
  }

  std::unique_ptr<MapSnapshotStore> maps_;
  std::unique_ptr<FrontierBatchStore> batches_;
  FastCorridorWorkspace workspace_;
  rclcpp_action::Client<ComputePath>::SharedPtr action_;
  rclcpp::Subscription<nav_msgs::msg::OccupancyGrid>::SharedPtr map_sub_;
  rclcpp::Subscription<nav2_msgs::msg::Costmap>::SharedPtr cost_sub_;
  rclcpp::Subscription<frontier_exploration_ros2::msg::TagCh2FrontierBatch>::SharedPtr batch_sub_;
  rclcpp::TimerBase::SharedPtr timer_;
  std::shared_ptr<const JointDecisionSnapshot> snapshot_;
  std::vector<DirectedAccessRelation> relations_;
  std::size_t relation_index_{};
  std::shared_ptr<const PlannerQueryRequest> request_;
  GoalHandle::SharedPtr handle_;
  std::unique_ptr<QueryLifecycle> lifecycle_;
  std::optional<QueryRecord> current_;
  std::vector<QueryRecord> records_;
  QueryBudget budget_;
  FrozenQueryConfiguration configuration_;
  SteadyClock::time_point started_{};
  SteadyClock::time_point submitted_at_{};
  std::uint64_t next_query_id_{1U};
  std::string revision_;
  std::string algorithm_source_revision_;
  std::string relation_mode_;
  std::string output_directory_;
  std::string last_preparation_reason_{"no messages received"};
  std::string stop_reason_;
  double server_wait_timeout_s_{};
  double query_deadline_s_{};
  double cleanup_timeout_s_{};
  double preparation_timeout_s_{};
  double total_deadline_s_{};
  bool stop_after_current_{};
  bool finished_{};
};
}  // namespace tag_ch2::ros_adapter

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  try {
    rclcpp::spin(std::make_shared<tag_ch2::ros_adapter::BoundedEdgeQuery>());
  } catch (const std::exception & error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
  return 0;
}
