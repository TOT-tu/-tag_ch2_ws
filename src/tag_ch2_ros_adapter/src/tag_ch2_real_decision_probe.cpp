#include "tag_ch2_ros_adapter/tag_ch2_decision_ros_bridge.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_query_configuration.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_real_decision_oracle.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_real_decision_probe_support.hpp"

#include <rclcpp/rclcpp.hpp>
#include <rclcpp/executors/single_threaded_executor.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace tag_ch2::ros_adapter
{
namespace
{
std::int64_t seconds_to_ns(double seconds)
{
  if (!std::isfinite(seconds) || seconds < 0.0 || seconds > 1.0e6) {
    throw std::invalid_argument("duration must be finite and nonnegative");
  }
  return static_cast<std::int64_t>(seconds * 1.0e9);
}

SteadyDuration seconds_to_steady(double seconds)
{
  return std::chrono::duration_cast<SteadyDuration>(std::chrono::duration<double>(seconds));
}

void json_string(std::ostream & out, const std::string & value)
{
  out << '"';
  for (const unsigned char ch : value) {
    if (ch == '\\' || ch == '"') {out << '\\' << static_cast<char>(ch);}
    else if (ch == '\n') {out << "\\n";}
    else if (ch >= 0x20U) {out << static_cast<char>(ch);}
  }
  out << '"';
}

void json_u64(std::ostream & out, std::uint64_t value)
{
  // Preserve identity precision for JSON readers whose numeric type is double.
  json_string(out, std::to_string(value));
}

template<typename Duration>
std::int64_t duration_ns(Duration value)
{
  return std::chrono::duration_cast<std::chrono::nanoseconds>(value).count();
}
}  // namespace

// D-Fix-3.2-C's only active node.  All executor operations remain on this
// node's single ROS-executor thread; the worker owns only run_decision_cycle.
class RealDecisionProbe final : public rclcpp::Node
{
public:
  RealDecisionProbe()
  : Node("tag_ch2_real_decision_probe"), started_(std::chrono::steady_clock::now())
  {
    if (!get_parameter("use_sim_time").as_bool()) {
      throw std::invalid_argument("real decision probe requires use_sim_time=true");
    }
    enable_real_query_ = declare_parameter("enable_real_query", false);
    occupancy_topic_ = declare_parameter<std::string>("occupancy_topic", "/map");
    raw_cost_topic_ = declare_parameter<std::string>(
      "raw_cost_topic", "/global_costmap/costmap_raw");
    candidate_topic_ = declare_parameter<std::string>(
      "candidate_topic", "/explore/tag_ch2/frontier_batch");
    required_source_revision_ = declare_parameter<std::string>("required_source_revision", "");
    output_directory_ = declare_parameter<std::string>(
      "output_directory", "/tmp/tag_ch2_d_fix_3_2_c_evidence");
    run_id_ = positive_u64("run_id", 1U);
    if (occupancy_topic_.empty() || raw_cost_topic_.empty() || candidate_topic_.empty() ||
      raw_cost_topic_ == "/global_costmap/costmap" || required_source_revision_.empty()) {
      throw std::invalid_argument("formal candidates, /map, raw Costmap, and source revision are required");
    }
    const auto query_budget = positive_u64("query_budget", 1U);
    const auto max_refreezes = declare_parameter<std::int64_t>("max_refreezes", 0);
    if (query_budget > 3U || positive_u64("dp_budget", 32U) != 32U ||
      max_refreezes < 0 || max_refreezes > 1) {
      throw std::invalid_argument("query_budget must be in [1,3], dp_budget=32, max_refreezes in [0,1]");
    }

    FreshnessPolicy freshness;
    freshness.max_occupancy_age_ns = seconds_to_ns(declare_parameter("max_occupancy_age_s", 5.0));
    freshness.max_cost_age_ns = seconds_to_ns(declare_parameter("max_cost_age_s", 5.0));
    freshness.max_timestamp_delta_ns = seconds_to_ns(declare_parameter("max_map_time_delta_s", 2.0));
    freshness.future_tolerance_ns = seconds_to_ns(declare_parameter("future_tolerance_s", 0.25));
    maps_ = std::make_shared<MapSnapshotStore>(freshness);
    FrontierBatchAdapterConfig adapter;
    adapter.accepted_source_revisions = {required_source_revision_};
    candidates_ = std::make_shared<FrontierBatchStore>(adapter);

    QueryConfigurationValues values;
    values.distance_weight = declare_parameter("distance_weight", 1.0);
    values.sensor_range_m = declare_parameter("sensor_range_m", 0.0);
    values.gain_exponent = declare_parameter("gain_exponent", 0.0);
    values.start_tolerance_m = declare_parameter("start_tolerance_m", 0.0);
    values.goal_tolerance_m = declare_parameter("goal_tolerance_m", 0.0);
    values.cost_epsilon = declare_parameter("cost_epsilon", 1.0e-9);
    values.corridor_half_width_m = declare_parameter("corridor_half_width_m", 0.5);
    values.occupied_threshold = declare_parameter("occupied_threshold", 65);
    values.risk_weight_occupied = declare_parameter("risk_weight_occupied", 0.4);
    values.risk_weight_unknown = declare_parameter("risk_weight_unknown", 0.2);
    values.risk_weight_navigation_cost = declare_parameter("risk_weight_navigation_cost", 0.4);
    values.max_candidates = static_cast<std::size_t>(std::max<std::int64_t>(1,
      declare_parameter<std::int64_t>("max_candidates", 12)));
    values.max_candidate_map_time_delta_ns = seconds_to_ns(
      declare_parameter("max_candidate_map_time_delta_s", 2.0));
    configuration_ = make_frozen_query_configuration(values);
    planning_horizon_ = static_cast<std::size_t>(std::max<std::int64_t>(1,
      declare_parameter<std::int64_t>("planning_horizon", 3)));
    prepare_timeout_ = seconds_to_steady(declare_parameter("prepare_timeout_s", 30.0));
    tick_period_ = std::chrono::milliseconds(std::max<std::int64_t>(20,
      declare_parameter<std::int64_t>("ros_tick_period_ms", 25)));
    planner_ = {declare_parameter<std::string>("planner_action_name", "/compute_path_to_pose"),
      declare_parameter<std::string>("planner_id", "GridBased"),
      declare_parameter("planner_use_start", true), configuration_.canonical,
      declare_parameter<std::string>("planner_configuration_source", "controlled_node_parameters"),
      positive_u64("planner_configuration_version", 1U)};
    if (planner_.action_name.empty() || planner_.planner_id.empty()) {
      throw std::invalid_argument("planner action and planner_id must be nonempty");
    }

    decision_config_.query_budget = static_cast<std::size_t>(query_budget);
    decision_config_.dp_budget = 32U;
    decision_config_.phase1_alpha = declare_parameter("phase1_alpha", 0.4);
    if (!std::isfinite(decision_config_.phase1_alpha) ||
      decision_config_.phase1_alpha < 0.0 || decision_config_.phase1_alpha > 1.0) {
      throw std::invalid_argument("phase1_alpha must be finite and within [0,1]");
    }
    decision_config_.horizon = planning_horizon_;
    decision_config_.max_refreezes = static_cast<std::size_t>(max_refreezes);
    decision_config_.prepare_duration = prepare_timeout_;
    decision_config_.cycle_duration = seconds_to_steady(
      declare_parameter("decision_cycle_duration_s", 24.0));
    decision_config_.cost_max_age = seconds_to_steady(declare_parameter("cost_max_age_s", 0.5));
    risk_max_age_ = seconds_to_steady(declare_parameter("risk_max_age_s", 0.5));
    executor_config_.server_wait_seconds = declare_parameter("server_wait_timeout_s", 5.0);
    executor_config_.query_seconds = declare_parameter("query_deadline_s", 10.0);
    executor_config_.cleanup_seconds = declare_parameter("cleanup_timeout_s", 5.0);
    oracle_query_wait_ = seconds_to_steady(declare_parameter("oracle_query_wait_timeout_s", 16.0));
    oracle_cleanup_wait_ = seconds_to_steady(declare_parameter("oracle_cleanup_wait_timeout_s", 6.0));
    if (decision_config_.cycle_duration <= SteadyDuration::zero() ||
      decision_config_.cost_max_age < SteadyDuration::zero() || risk_max_age_ < SteadyDuration::zero()) {
      throw std::invalid_argument("decision durations must be valid");
    }

    std::filesystem::create_directories(output_directory_);
    rcl_jump_threshold_t threshold{};
    threshold.on_clock_change = false;
    threshold.min_backward.nanoseconds = -1;
    jump_handler_ = get_clock()->create_jump_callback(nullptr,
      [this](const rcl_time_jump_t &) {handle_time_reset();}, threshold);
    occupancy_subscription_ = create_subscription<nav_msgs::msg::OccupancyGrid>(occupancy_topic_,
      rclcpp::QoS(10).reliable().transient_local(),
      [this](nav_msgs::msg::OccupancyGrid::ConstSharedPtr message) {receive_occupancy(*message);});
    cost_subscription_ = create_subscription<nav2_msgs::msg::Costmap>(raw_cost_topic_,
      rclcpp::QoS(10).reliable().durability_volatile(),
      [this](nav2_msgs::msg::Costmap::ConstSharedPtr message) {receive_cost(*message);});
    candidate_subscription_ = create_subscription<frontier_exploration_ros2::msg::TagCh2FrontierBatch>(
      candidate_topic_, rclcpp::QoS(10).reliable().durability_volatile(),
      [this](frontier_exploration_ros2::msg::TagCh2FrontierBatch::ConstSharedPtr message) {
        receive_candidates(*message);
      });
    timer_ = create_wall_timer(tick_period_, [this]() {tick();});
    RCLCPP_INFO(get_logger(), "D-Fix-3.2-C probe ready; enable_real_query=%s", enable_real_query_ ? "true" : "false");
  }

  ~RealDecisionProbe() override
  {
    if (oracle_) {oracle_->ros_shutdown();}
    if (decision_thread_.joinable()) {decision_thread_.join();}
  }

private:
  enum class State {WAITING_FOR_INPUT, PREPARING_FREEZE, FROZEN_READY, DECISION_RUNNING,
    ACTION_DRAINING, EVIDENCE_FINALIZED, EXIT};

  std::uint64_t positive_u64(const std::string & name, std::uint64_t default_value)
  {
    const auto value = declare_parameter<std::int64_t>(name, static_cast<std::int64_t>(default_value));
    if (value <= 0) {throw std::invalid_argument(name + " must be positive");}
    return static_cast<std::uint64_t>(value);
  }

  void receive_occupancy(const nav_msgs::msg::OccupancyGrid & message)
  {
    try {
      if (oracle_) {
        oracle_->ros_receive_occupancy(message, get_clock()->now().nanoseconds(), std::chrono::steady_clock::now());
      } else {
        maps_->receive_occupancy(message, get_clock()->now().nanoseconds());
      }
      ++occupancy_received_;
    } catch (const std::exception & error) {last_error_ = error.what(); ++map_rejected_;}
  }

  void receive_cost(const nav2_msgs::msg::Costmap & message)
  {
    try {
      if (oracle_) {
        oracle_->ros_receive_cost(message, get_clock()->now().nanoseconds(), std::chrono::steady_clock::now());
      } else {
        maps_->receive_cost(message, get_clock()->now().nanoseconds());
      }
      ++cost_received_;
    } catch (const std::exception & error) {last_error_ = error.what(); ++map_rejected_;}
  }

  void receive_candidates(const frontier_exploration_ros2::msg::TagCh2FrontierBatch & message)
  {
    const auto result = oracle_ ? (oracle_->ros_receive_candidates(message), FrontierBatchAdaptResult{}) :
      candidates_->receive(message);
    ++candidate_received_;
    if (!oracle_ && !result.batch) {last_error_ = result.reason; ++candidate_rejected_;}
  }

  void handle_time_reset()
  {
    ++time_resets_;
    if (oracle_) {oracle_->ros_notify_time_reset();}
    else {maps_->notify_time_reset();}
  }

  void tick()
  {
    try {
      if (oracle_) {oracle_->ros_observe_simulation_time(get_clock()->now().nanoseconds());}
      else {maps_->observe_simulation_time(get_clock()->now().nanoseconds());}
      if (state_ == State::WAITING_FOR_INPUT || state_ == State::PREPARING_FREEZE) {prepare_freeze();}
      if (oracle_) {oracle_->ros_tick(std::chrono::steady_clock::now());}
      if (decision_done_.load()) {
        state_ = State::ACTION_DRAINING;
        if (oracle_) {oracle_->ros_request_stop();}
        if (oracle_ && oracle_->ros_idle()) {finalize_after_worker();}
      }
    } catch (const std::exception & error) {
      last_error_ = error.what();
      if (oracle_) {
        oracle_->ros_request_stop();
        state_ = State::ACTION_DRAINING;
      } else {
        finish();
      }
    }
  }

  void prepare_freeze()
  {
    state_ = State::PREPARING_FREEZE;
    if (std::chrono::steady_clock::now() - started_ > prepare_timeout_) {
      last_error_ = "preparation timeout before a legal joint freeze";
      finish(); return;
    }
    const auto batch = candidates_->latest();
    const auto captured = maps_->capture(get_clock()->now().nanoseconds());
    if (!batch || !captured.snapshot) {return;}
    JointSnapshotBuildRequest joint;
    joint.joint_snapshot_id = ++joint_snapshot_sequence_;
    joint.candidate_pool_snapshot_id = ++pool_snapshot_sequence_;
    joint.maps = captured.snapshot;
    joint.batch = batch;
    joint.required_source_revision = required_source_revision_;
    joint.max_candidates = configuration_.values.max_candidates;
    joint.unified_cost = configuration_.unified_cost;
    joint.local_parameter_version = configuration_.local_parameter_version;
    joint.risk_configuration = configuration_.risk_configuration;
    joint.max_candidate_map_time_delta_ns = configuration_.values.max_candidate_map_time_delta_ns;
    joint.map_evidence.claimed_status = SourceAssociationStatus::NOT_VERIFIED;
    const auto built = build_joint_decision_snapshot(joint, workspace_);
    if (!built.snapshot) {last_error_ = built.reason; ++joint_rejected_; return;}
    const auto frozen_at = std::chrono::steady_clock::now();
    const auto bundle = build_ros_frozen_decision_bundle({built.snapshot, run_id_, 1U, 1U,
      planning_horizon_, planner_, frozen_at});
    if (!bundle.bundle) {last_error_ = bundle.reason; ++freeze_rejected_; return;}
    const auto currency = observe_ros_decision_currency(*bundle.bundle, *maps_, *candidates_,
      configuration_.local_parameter_version, planner_);
    if (currency.full.status != FullCurrencyStatus::CURRENT) {
      last_error_ = "initial full currency is not CURRENT"; ++freeze_rejected_; return;
    }
    frozen_bundle_ = *bundle.bundle;
    decision_config_ = with_effective_horizon(decision_config_, *frozen_bundle_);
    freeze_completed_ = frozen_at;
    state_ = State::FROZEN_READY;
    if (!enable_real_query_) {
      last_error_ = "REAL_QUERY_DISABLED: legal freeze built; no ComputePathToPose submission";
      finish(); return;
    }
    start_decision();
  }

  void start_decision()
  {
    RealRosDecisionOracleConfig config;
    config.maps = maps_; config.candidates = candidates_; config.initial_bundle = *frozen_bundle_;
    config.current_planner = planner_;
    config.current_local_parameter_version = configuration_.local_parameter_version;
    config.transport_action_name = planner_.action_name;
    config.transport = make_rclcpp_planner_action_transport(this, planner_.action_name);
    config.executor_config = executor_config_;
    config.cost_admission.max_age = decision_config_.cost_max_age;
    config.cost_admission.decision_deadline = std::chrono::steady_clock::now() + decision_config_.cycle_duration;
    config.risk_admission.max_age = risk_max_age_;
    config.required_source_revision = required_source_revision_;
    config.max_candidates = configuration_.values.max_candidates;
    config.max_candidate_map_time_delta_ns =
      configuration_.values.max_candidate_map_time_delta_ns;
    config.query_wait_timeout = oracle_query_wait_;
    config.cleanup_wait_timeout = oracle_cleanup_wait_;
    oracle_ = std::make_shared<RealRosDecisionOracle>(std::move(config));
    decision_started_ = std::chrono::steady_clock::now();
    state_ = State::DECISION_RUNNING;
    decision_thread_ = std::thread([this]() {
      const auto outcome = run_real_probe_worker([this]() {
          return run_decision_cycle(*oracle_, decision_config_, 1U);
        });
      {
        std::lock_guard<std::mutex> lock(result_mutex_);
        decision_result_ = outcome.result;
        decision_exception_ = outcome.exception_reason;
      }
      decision_done_.store(true);
    });
  }

  void finalize_after_worker()
  {
    if (decision_thread_.joinable()) {decision_thread_.join();}
    decision_finished_ = std::chrono::steady_clock::now();
    finish();
  }

  void write_audit()
  {
    if (audit_written_) {return;}
    audit_written_ = true;
    std::ofstream out(std::filesystem::path(output_directory_) / "TAG_CH2_D_FIX_3_2_C_AUDIT.json");
    if (!out) {return;}
    out << std::setprecision(17) << "{\n  \"evidence_scope\": \""
      << (enable_real_query_ ? "REAL_ROS attempt; inspect action evidence below" : "precheck; REAL_ACTION_NOT_REQUESTED")
      << "\",\n  \"strict_map_association\": \"NOT_VERIFIED\",\n  \"enable_real_query\": "
      << (enable_real_query_ ? "true" : "false") << ",\n  \"state\": ";
    json_string(out, state_text());
    out << ",\n  \"received\": {\"occupancy\":" << occupancy_received_ << ",\"raw_cost\":"
      << cost_received_ << ",\"candidate\":" << candidate_received_ << "},\n  \"rejected\": {\"map\":"
      << map_rejected_ << ",\"candidate\":" << candidate_rejected_ << ",\"joint\":" << joint_rejected_
      << ",\"freeze\":" << freeze_rejected_ << "},\n  \"time_resets\": " << time_resets_;
    if (frozen_bundle_) {
      const auto & id = frozen_bundle_->source_identity;
      out << ",\n  \"freeze_identity\": {\"run_id\":"; json_u64(out, id.run_id);
      out << ",\"decision_id\":"; json_u64(out, id.decision_id);
      out << ",\"freeze_id\":"; json_u64(out, id.freeze_id);
      out << ",\"joint_snapshot_id\":"; json_u64(out, id.joint_snapshot_id);
      out << ",\"map_snapshot_id\":"; json_u64(out, id.map_snapshot_id);
      out << ",\"candidate_pool_snapshot_id\":"; json_u64(out, id.candidate_pool_snapshot_id);
      out << ",\"session_id\":"; json_string(out, id.candidate_session_id);
      out << ",\"batch_id\":"; json_u64(out, id.candidate_batch_id);
      out << ",\"map_epoch\":"; json_u64(out, id.map_epoch);
      out << ",\"occupancy_content_version\":"; json_u64(out, id.occupancy_content_version);
      out << ",\"cost_content_version\":"; json_u64(out, id.cost_content_version);
      out << ",\"planner_id\":"; json_string(out, planner_.planner_id);
      out << ",\"action_name\":"; json_string(out, planner_.action_name);
      out << ",\"use_start\":" << (planner_.use_start ? "true" : "false") << '}';
      out << ",\n  \"configured_horizon\": " << frozen_bundle_->configured_horizon
        << ",\n  \"effective_horizon\": " << frozen_bundle_->effective_horizon
        << ",\n  \"candidate_count\": " << frozen_bundle_->candidate_count;
      out << ",\n  \"prepare_duration_ns\": " << duration_ns(freeze_completed_ - started_);
      out << ",\n  \"freeze_identity_role\": \"INITIAL\""
        << ",\n  \"initial_freeze_id\": " << id.freeze_id;
    }
    std::optional<DecisionResult> result;
    {std::lock_guard<std::mutex> lock(result_mutex_); result = decision_result_;}
    if (result) {
      out << ",\n  \"decision\": {\"submitted_q\":" << result->submitted_q
        << ",\"phase1_used\":" << result->phase1_used << ",\"dp_solver_count\":" << result->dp_solver_count
        << ",\"baseline_dp_count\":" << result->baseline_dp_count << ",\"matrix_revision\":"
        << (result->cost_update_trace.empty() ? 0U : result->cost_update_trace.back().matrix_revision)
        << ",\"final_matrix_revision\":";
      if (result->final_matrix_revision) {out << *result->final_matrix_revision;} else {out << "null";}
      out << ",\"last_cost_update_freeze_id\":";
      if (result->cost_update_trace.empty()) {out << "null";} else {out << result->cost_update_trace.back().freeze_id;}
      out << ",\"last_cost_update_matrix_revision\":";
      if (result->cost_update_trace.empty()) {out << "null";} else {out << result->cost_update_trace.back().matrix_revision;}
      out
        << ",\"dp_compute_duration_ns\":" << duration_ns(result->dp_compute_duration)
        << ",\"decision_total_duration_ns\":" << duration_ns(decision_finished_ - decision_started_)
        << ",\"final_dp_executed\":" << (result->final_dp_executed ? "true" : "false")
        << ",\"final_dp_input_matrix_revision\":";
      if (result->final_dp_input_matrix_revision) {out << *result->final_dp_input_matrix_revision;} else {out << "null";}
      out << ",\"final_dp_input_matrix_digest\":";
      if (result->final_dp_input_matrix_digest) {json_string(out, *result->final_dp_input_matrix_digest);}
      else {out << "null";}
      out << ",\"final_dp_result_reused\":" << (result->final_dp_result_reused ? "true" : "false")
        << ",\"final_dp_attempted\":" << (result->final_dp_attempted ? "true" : "false")
        << ",\"final_dp_execution_status\":"; json_string(out, result->final_dp_execution_status);
      out << ",\"final_adopted_dp_source\":"; json_string(out, result->final_adopted_dp_source);
      out << ",\"final_adopted_dp_matrix_kind\":"; json_string(out, result->final_adopted_dp_matrix_kind);
      out << ",\"final_adopted_dp_matrix_revision\":";
      if (result->final_adopted_dp_matrix_revision) {out << *result->final_adopted_dp_matrix_revision;} else {out << "null";}
      out << ",\"final_adopted_dp_matrix_digest\":";
      if (result->final_adopted_dp_matrix_digest) {json_string(out, *result->final_adopted_dp_matrix_digest);} else {out << "null";}
      out << ",\"final_adopted_dp_candidate_mapping_digest\":";
      if (result->final_adopted_dp_candidate_mapping_digest) {
        json_string(out, *result->final_adopted_dp_candidate_mapping_digest);
      } else {out << "null";}
      out << ",\"final_adopted_dp_planning_horizon\":" << result->final_adopted_dp_planning_horizon
        << ",\"selection_status\":"; json_string(out, to_string(result->selection_status));
      out << ",\"stop_reason\":"; json_string(out, to_string(result->stop_reason));
      out << ",\"decision_terminal_stage\":"; json_string(out, to_string(result->terminal_stage));
      out << ",\"decision_reason\":"; json_string(out, result->reason);
      out << ",\"decision_mode\":"; json_string(out, to_string(result->decision_mode));
      out << ",\"evidence_level\":"; json_string(out, to_string(result->evidence_level));
      out << ",\"verification_scope\":";
      json_string(out, to_string(result->verification_scope));
      const auto & final_id = result->source_identity;
      out << ",\"final_freeze_identity\":{\"run_id\":"; json_u64(out, final_id.run_id);
      out << ",\"decision_id\":"; json_u64(out, final_id.decision_id);
      out << ",\"freeze_id\":"; json_u64(out, final_id.freeze_id);
      out << ",\"joint_snapshot_id\":"; json_u64(out, final_id.joint_snapshot_id);
      out << ",\"candidate_pool_snapshot_id\":";
      json_u64(out, final_id.candidate_pool_snapshot_id);
      out << ",\"map_snapshot_id\":"; json_u64(out, final_id.map_snapshot_id);
      out << ",\"session_id\":"; json_string(out, final_id.candidate_session_id);
      out << ",\"batch_id\":"; json_u64(out, final_id.candidate_batch_id); out << '}';
      out << ",\"selected_first\":";
      if (result->selected_first) {out << *result->selected_first;} else {out << "null";}
      out << ",\"selected_sequence\":[";
      for (std::size_t i = 0; i < result->selected_sequence.size(); ++i) {
        if (i) {out << ',';} out << result->selected_sequence[i];
      }
      out << "],";
      write_query_trace_json(out, result->query_trace, decision_started_);
      out << ',';
      write_cost_update_trace_json(out, result->cost_update_trace);
      out << ',';
      write_revocation_trace_json(out, result->revocation_trace);
      out << ',';
      write_selection_trace_json(out, result->selection_trace);
      out << ',';
      write_refreeze_trace_json(out, result->refreeze_trace);
      out << '}';
    }
    const auto diagnostics = oracle_ ? oracle_->query_diagnostics() :
      std::vector<RealRosQueryDiagnostic>{};
    const auto currency_diagnostics = oracle_ ? oracle_->currency_diagnostics() :
      std::vector<RealRosCurrencyDiagnostic>{};
    out << ",\n  ";
    write_currency_diagnostics_json(out, currency_diagnostics,
      oracle_ && oracle_->currency_diagnostics_truncated(),
      oracle_ ? oracle_->dropped_currency_observation_count() : 0U);
    out << ",\n  \"currency_diagnostics_canonical\":"
      << serialize_currency_diagnostics_json(currency_diagnostics,
      oracle_ && oracle_->currency_diagnostics_truncated(),
      oracle_ ? oracle_->dropped_currency_observation_count() : 0U);
    if (oracle_) {write_action_diagnostics(out, diagnostics);}
    const auto evidence = classify_real_probe_evidence(enable_real_query_ && oracle_ != nullptr,
      result, diagnostics);
    out << ",\n  \"runtime_source\":"; json_string(out, evidence.runtime_source);
    out << ",\"real_action_attempted\":" << (evidence.real_action_attempted ? "true" : "false")
      << ",\"real_action_completed\":" << (evidence.real_action_completed ? "true" : "false")
      << ",\"real_admission_accepted\":" << (evidence.real_admission_accepted ? "true" : "false")
      << ",\"real_cost_applied\":" << (evidence.real_cost_applied ? "true" : "false")
      << ",\"final_dp_completed\":" << (evidence.final_dp_completed ? "true" : "false")
      << ",\"achieved_verification_level\":";
    json_string(out, to_string(evidence.achieved));
    out << ",\n  \"decision_worker_exception\":"; json_string(out, decision_exception_);
    out << ",\n  \"last_error\":"; json_string(out, last_error_); out << "\n}\n";
  }

  void write_action_diagnostics(std::ostream & out, const std::vector<RealRosQueryDiagnostic> & diagnostics)
  {
    out << ",\n  \"action_diagnostics\":[";
    for (std::size_t i = 0; i < diagnostics.size(); ++i) {
      const auto & d = diagnostics[i]; if (i) {out << ',';}
      out << '{';
      write_action_identity_fields(out, d);
      out << ",\"submission\":"; json_string(out, to_string(d.execution.submission));
      out << ",\"goal_sent\":" << (d.execution.goal_sent ? "true" : "false")
        << ",\"goal_accepted\":";
      if (d.execution.goal_accepted) {out << (*d.execution.goal_accepted ? "true" : "false");}
      else {out << "null";}
      out
        << ",\"terminal_confirmed\":" << (d.execution.action_terminal_confirmed ? "true" : "false")
        << ",\"cleanup\":"; json_string(out, to_string(d.execution.cleanup));
      out << ",\"status\":"; json_string(out, to_string(d.execution.status));
      out << ",\"error_code\":" << d.execution.execution.planner_error_code
        << ",\"path_points\":" << d.execution.execution.path.size()
        << ",\"planning_time_s\":";
      if (d.execution.execution.nav2_planning_seconds) {out << *d.execution.execution.nav2_planning_seconds;} else {out << "null";}
      out << ",\"action_elapsed_s\":";
      if (d.execution.execution.elapsed_seconds) {out << *d.execution.execution.elapsed_seconds;} else {out << "null";}
      out << ",\"admission_duration_ns\":" << duration_ns(d.admission_duration);
      out << ",\"at_submit\":";
      json_string(out, d.at_submit ? full_currency_status_string(d.at_submit->status) : "MISSING");
      out << ",\"at_complete\":";
      json_string(out, d.at_complete ? full_currency_status_string(d.at_complete->status) : "MISSING");
      out << ",\"at_use\":";
      json_string(out, d.at_use ? full_currency_status_string(d.at_use->status) : "MISSING");
      out << ",\"submitted_at_offset_ns\":";
      if (d.execution.submitted_at) {out << duration_ns(*d.execution.submitted_at - decision_started_);}
      else {out << "null";}
      out << ",\"completed_at_offset_ns\":";
      if (d.execution.terminal_at) {out << duration_ns(*d.execution.terminal_at - decision_started_);}
      else {out << "null";}
      if (d.execution.request) {
        out << ",\"start\":[" << d.execution.request->start.position.x << ',' << d.execution.request->start.position.y
          << "],\"goal\":[" << d.execution.request->goal.position.x << ',' << d.execution.request->goal.position.y
          << "],\"planner_id\":"; json_string(out, d.execution.request->planner_id);
        out << ",\"action_name\":"; json_string(out, d.execution.request->action_name);
        out << ",\"use_start\":" << (d.execution.request->use_start ? "true" : "false");
      }
      if (d.admission) {out << ",\"admission\":"; json_string(out, cost_admission_string(d.admission->admission));}
      if (d.execution.query_result) {
        out << ",\"diagnostic_refined_cost\":";
        if (d.execution.query_result->refined_cost) {out << *d.execution.query_result->refined_cost;}
        else {out << "null";}
      }
      if (d.admission) {
        out << ",\"online_usable_cost\":";
        if (d.admission->online_usable_cost) {out << *d.admission->online_usable_cost;}
        else {out << "null";}
      }
      out << '}';
    }
    out << ']';
  }

  std::string state_text() const
  {
    switch (state_) {
      case State::WAITING_FOR_INPUT: return "WAITING_FOR_INPUT";
      case State::PREPARING_FREEZE: return "PREPARING_FREEZE";
      case State::FROZEN_READY: return "FROZEN_READY";
      case State::DECISION_RUNNING: return "DECISION_RUNNING";
      case State::ACTION_DRAINING: return "ACTION_DRAINING";
      case State::EVIDENCE_FINALIZED: return "EVIDENCE_FINALIZED";
      case State::EXIT: return "EXIT";
    }
    return "UNKNOWN";
  }

  void finish()
  {
    if (state_ == State::EXIT) {return;}
    state_ = State::EVIDENCE_FINALIZED;
    write_audit();
    RCLCPP_INFO(get_logger(), "D-Fix-3.2-C probe finalized: %s", last_error_.c_str());
    state_ = State::EXIT;
    rclcpp::shutdown();
  }

  std::shared_ptr<MapSnapshotStore> maps_;
  std::shared_ptr<FrontierBatchStore> candidates_;
  std::shared_ptr<RealRosDecisionOracle> oracle_;
  rclcpp::JumpHandler::SharedPtr jump_handler_;
  rclcpp::Subscription<nav_msgs::msg::OccupancyGrid>::SharedPtr occupancy_subscription_;
  rclcpp::Subscription<nav2_msgs::msg::Costmap>::SharedPtr cost_subscription_;
  rclcpp::Subscription<frontier_exploration_ros2::msg::TagCh2FrontierBatch>::SharedPtr candidate_subscription_;
  rclcpp::TimerBase::SharedPtr timer_;
  FastCorridorWorkspace workspace_;
  FrozenQueryConfiguration configuration_;
  PlannerConfigurationIdentity planner_;
  PlannerActionExecutorConfig executor_config_;
  DecisionCycleConfig decision_config_;
  std::optional<RosFrozenDecisionBundle> frozen_bundle_;
  std::thread decision_thread_;
  std::mutex result_mutex_;
  std::optional<DecisionResult> decision_result_;
  std::string decision_exception_;
  std::atomic<bool> decision_done_{false};
  std::chrono::steady_clock::time_point started_, freeze_completed_{}, decision_started_{}, decision_finished_{};
  SteadyDuration prepare_timeout_{}, risk_max_age_{}, oracle_query_wait_{}, oracle_cleanup_wait_{};
  std::chrono::milliseconds tick_period_{25};
  std::string occupancy_topic_, raw_cost_topic_, candidate_topic_, required_source_revision_, output_directory_, last_error_;
  std::uint64_t run_id_{}, joint_snapshot_sequence_{}, pool_snapshot_sequence_{};
  std::uint64_t occupancy_received_{}, cost_received_{}, candidate_received_{}, map_rejected_{}, candidate_rejected_{};
  std::uint64_t joint_rejected_{}, freeze_rejected_{}, time_resets_{};
  std::size_t planning_horizon_{};
  bool enable_real_query_{}, audit_written_{};
  State state_{State::WAITING_FOR_INPUT};
};
}  // namespace tag_ch2::ros_adapter

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  try {
    const auto node = std::make_shared<tag_ch2::ros_adapter::RealDecisionProbe>();
    rclcpp::executors::SingleThreadedExecutor executor;
    executor.add_node(node);
    executor.spin();
    executor.remove_node(node);
    if (rclcpp::ok()) {rclcpp::shutdown();}
    return 0;
  } catch (const std::exception & error) {
    std::cerr << "real decision probe startup failure: " << error.what() << '\n';
    rclcpp::shutdown();
    return 1;
  }
}
