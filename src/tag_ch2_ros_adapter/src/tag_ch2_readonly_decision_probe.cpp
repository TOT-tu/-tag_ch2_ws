#include "tag_ch2_ros_adapter/tag_ch2_decision_ros_bridge.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_query_configuration.hpp"

#include <rclcpp/rclcpp.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>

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

std::string sequence_text(const std::vector<std::size_t> & sequence)
{
  std::ostringstream out;
  out << '[';
  for (std::size_t index = 0U; index < sequence.size(); ++index) {
    if (index != 0U) {out << ',';}
    out << sequence[index];
  }
  out << ']';
  return out.str();
}

void json_string_array(std::ostream & out, const std::vector<std::string> & values)
{
  out << '[';
  for (std::size_t index = 0U; index < values.size(); ++index) {
    if (index != 0U) {out << ',';}
    json_string(out, values[index]);
  }
  out << ']';
}
}  // namespace

// D-Fix-3.1 passive observer: subscriptions and local files only. It creates
// no publisher, service client, action client, or explorer control endpoint.
class ReadonlyDecisionProbe final : public rclcpp::Node
{
public:
  ReadonlyDecisionProbe()
  : Node("tag_ch2_readonly_decision_probe")
  {
    if (!get_parameter("use_sim_time").as_bool()) {
      throw std::invalid_argument("read-only decision probe requires use_sim_time=true");
    }
    const auto occupancy_topic = declare_parameter<std::string>("occupancy_topic", "/map");
    const auto raw_cost_topic = declare_parameter<std::string>(
      "raw_cost_topic", "/global_costmap/costmap_raw");
    const auto candidate_topic = declare_parameter<std::string>(
      "candidate_topic", "/explore/tag_ch2/frontier_batch");
    required_source_revision_ = declare_parameter<std::string>("required_source_revision", "");
    if (occupancy_topic.empty() || raw_cost_topic.empty() || candidate_topic.empty() ||
      raw_cost_topic == "/global_costmap/costmap" || required_source_revision_.empty()) {
      throw std::invalid_argument("formal candidate, occupancy, and complete raw Costmap topics are required");
    }

    FreshnessPolicy freshness;
    freshness.max_occupancy_age_ns = seconds_to_ns(
      declare_parameter("max_occupancy_age_s", 5.0));
    freshness.max_cost_age_ns = seconds_to_ns(declare_parameter("max_cost_age_s", 5.0));
    freshness.max_timestamp_delta_ns = seconds_to_ns(
      declare_parameter("max_map_time_delta_s", 2.0));
    freshness.future_tolerance_ns = seconds_to_ns(
      declare_parameter("future_tolerance_s", 0.25));
    maps_ = std::make_unique<MapSnapshotStore>(freshness);
    FrontierBatchAdapterConfig adapter;
    adapter.accepted_source_revisions = {required_source_revision_};
    candidates_ = std::make_unique<FrontierBatchStore>(adapter);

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
    values.risk_weight_navigation_cost = declare_parameter(
      "risk_weight_navigation_cost", 0.4);
    values.max_candidates = static_cast<std::size_t>(std::max<std::int64_t>(1,
      declare_parameter<std::int64_t>("max_candidates", 12)));
    values.max_candidate_map_time_delta_ns = seconds_to_ns(
      declare_parameter("max_candidate_map_time_delta_s", 2.0));
    configuration_ = make_frozen_query_configuration(values);
    planning_horizon_ = static_cast<std::size_t>(std::max<std::int64_t>(1,
      declare_parameter<std::int64_t>("planning_horizon", 3)));
    risk_max_age_ = std::chrono::duration_cast<SteadyDuration>(
      std::chrono::duration<double>(declare_parameter("risk_max_age_s", 0.5)));
    prepare_duration_ = std::chrono::duration_cast<SteadyDuration>(
      std::chrono::duration<double>(declare_parameter("prepare_timeout_s", 30.0)));
    duration_s_ = declare_parameter("duration_s", 45.0);
    run_id_ = static_cast<std::uint64_t>(std::max<std::int64_t>(1,
      declare_parameter<std::int64_t>("run_id", 1)));
    planner_ = {declare_parameter<std::string>("planner_action_name", "/compute_path_to_pose"),
      declare_parameter<std::string>("planner_id", "GridBased"),
      declare_parameter("planner_use_start", true), configuration_.canonical,
      declare_parameter<std::string>("planner_configuration_source", "controlled_node_parameters"),
      static_cast<std::uint64_t>(std::max<std::int64_t>(1,
      declare_parameter<std::int64_t>("planner_configuration_version", 1)))};
    if (!std::isfinite(duration_s_) || duration_s_ <= 0.0 ||
      risk_max_age_ < SteadyDuration::zero() || prepare_duration_ < SteadyDuration::zero()) {
      throw std::invalid_argument("probe durations must be finite and nonnegative");
    }

    output_directory_ = declare_parameter<std::string>(
      "output_directory", "/tmp/tag_ch2_d_fix_3_1_evidence");
    std::filesystem::create_directories(output_directory_);
    records_.open(std::filesystem::path(output_directory_) / "TAG_CH2_D_FIX_3_1_PREVIEWS.jsonl");
    if (!records_) {throw std::runtime_error("cannot open D-Fix-3.1 preview evidence");}

    rcl_jump_threshold_t threshold{};
    threshold.on_clock_change = false;
    threshold.min_backward.nanoseconds = -1;
    jump_handler_ = get_clock()->create_jump_callback(nullptr,
      [this](const rcl_time_jump_t &) {maps_->notify_time_reset();}, threshold);
    occupancy_subscription_ = create_subscription<nav_msgs::msg::OccupancyGrid>(occupancy_topic,
      rclcpp::QoS(10).reliable().transient_local(),
      [this](nav_msgs::msg::OccupancyGrid::ConstSharedPtr message) {
        try {maps_->receive_occupancy(*message, get_clock()->now().nanoseconds()); ++occupancy_received_;}
        catch (const std::exception & error) {last_error_ = error.what(); ++map_rejected_;}
      });
    cost_subscription_ = create_subscription<nav2_msgs::msg::Costmap>(raw_cost_topic,
      rclcpp::QoS(10).reliable().durability_volatile(),
      [this](nav2_msgs::msg::Costmap::ConstSharedPtr message) {
        try {maps_->receive_cost(*message, get_clock()->now().nanoseconds()); ++cost_received_;}
        catch (const std::exception & error) {last_error_ = error.what(); ++map_rejected_;}
      });
    candidate_subscription_ = create_subscription<frontier_exploration_ros2::msg::TagCh2FrontierBatch>(
      candidate_topic, rclcpp::QoS(10).reliable().durability_volatile(),
      [this](frontier_exploration_ros2::msg::TagCh2FrontierBatch::ConstSharedPtr message) {
        const auto result = candidates_->receive(*message);
        ++candidate_received_;
        if (!result.batch) {last_error_ = result.reason; ++candidate_rejected_;}
      });
    started_ = std::chrono::steady_clock::now();
    timer_ = create_wall_timer(std::chrono::milliseconds(200), [this]() {tick();});
    RCLCPP_INFO(get_logger(),
      "BASELINE_PREVIEW_ONLY probe: map='%s' raw_cost='%s' candidates='%s'",
      occupancy_topic.c_str(), raw_cost_topic.c_str(), candidate_topic.c_str());
  }

  bool passed() const noexcept {return valid_previews_ > 0U;}

private:
  void tick()
  {
    try {
      maps_->observe_simulation_time(get_clock()->now().nanoseconds());
      observe_frozen();
      attempt_preview();
      if (std::chrono::duration<double>(std::chrono::steady_clock::now() - started_).count() >=
        duration_s_) {
        finish();
        rclcpp::shutdown();
      }
    } catch (const std::exception & error) {
      last_error_ = error.what();
      finish();
      RCLCPP_ERROR(get_logger(), "read-only preview failed: %s", error.what());
      rclcpp::shutdown();
    }
  }

  void attempt_preview()
  {
    const auto batch = candidates_->latest();
    if (!batch) {return;}
    const auto captured = maps_->capture(get_clock()->now().nanoseconds());
    if (!captured.snapshot) {last_capture_status_ = to_string(captured.status); return;}
    const auto & maps = *captured.snapshot;
    const std::string key = batch->metadata.session_id + ":" +
      std::to_string(batch->metadata.batch_id) + ":" + std::to_string(maps.epoch) + ":" +
      std::to_string(maps.occupancy->content_version) + ":" +
      std::to_string(maps.cost->content_version);
    if (key == last_preview_key_) {return;}
    last_preview_key_ = key;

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
    joint.max_candidate_map_time_delta_ns =
      configuration_.values.max_candidate_map_time_delta_ns;
    joint.map_evidence.claimed_status = SourceAssociationStatus::NOT_VERIFIED;
    const auto built = build_joint_decision_snapshot(joint, workspace_);
    if (!built.snapshot) {last_error_ = built.reason; ++joint_rejected_; return;}

    const auto frozen_at = std::chrono::steady_clock::now();
    const auto bundle_result = build_ros_frozen_decision_bundle(
      {built.snapshot, run_id_, ++decision_sequence_, ++freeze_sequence_,
        planning_horizon_, planner_, frozen_at});
    if (!bundle_result.bundle) {last_error_ = bundle_result.reason; ++freeze_rejected_; return;}
    const auto currency = observe_ros_decision_currency(*bundle_result.bundle, *maps_,
      *candidates_, configuration_.local_parameter_version, planner_);
    const auto risks = build_risk_eligibility(*bundle_result.bundle, currency.full,
      std::chrono::steady_clock::now(), {risk_max_age_});
    BaselinePreviewConfig preview_config;
    preview_config.dp_budget = 32U;
    preview_config.prepare_duration = prepare_duration_;
    preview_config.cycle_duration = std::chrono::seconds(5);
    const auto preview = solve_baseline_preview(
      *bundle_result.bundle, preview_config, frozen_at);
    write_record(*bundle_result.bundle, currency, risks, preview);
    frozen_bundle_ = *bundle_result.bundle;
    if (preview.status == RosDecisionBridgeStatus::VALID) {
      ++valid_previews_;
      RCLCPP_INFO(get_logger(),
        "BASELINE_PREVIEW_ONLY freeze=%lu M=%zu K_eff=%zu first=%zu objective=%.6f risks=%zu/%zu",
        static_cast<unsigned long>(frozen_bundle_->source_identity.freeze_id),
        frozen_bundle_->candidate_count, frozen_bundle_->effective_horizon,
        preview.competition->selected_first, *preview.objective, risks.valid_count,
        risks.unavailable_count);
    } else {
      ++preview_rejected_;
    }
  }

  void observe_frozen()
  {
    if (!frozen_bundle_) {return;}
    const auto currency = observe_ros_decision_currency(*frozen_bundle_, *maps_, *candidates_,
      configuration_.local_parameter_version, planner_);
    last_currency_status_ = full_currency_status_string(currency.full.status);
    if (currency.decision.hard_invalid()) {++hard_invalidation_observations_;}
  }

  void write_record(
    const RosFrozenDecisionBundle & bundle, const RosCurrencyBridgeResult & currency,
    const RosRiskEligibilityResult & risks, const BaselinePreviewResult & preview)
  {
    const auto & maps = *bundle.joint_snapshot->maps();
    records_ << std::setprecision(17) << '{' << "\"label\":\"BASELINE_PREVIEW_ONLY\","
      << "\"status\":"; json_string(records_, to_string(preview.status));
    records_ << ",\"run_id\":" << bundle.source_identity.run_id
      << ",\"decision_id\":" << bundle.source_identity.decision_id
      << ",\"freeze_id\":" << bundle.source_identity.freeze_id
      << ",\"session_id\":"; json_string(records_, bundle.source_identity.candidate_session_id);
    records_ << ",\"batch_id\":" << bundle.source_identity.candidate_batch_id
      << ",\"joint_snapshot_id\":" << bundle.source_identity.joint_snapshot_id
      << ",\"candidate_pool_snapshot_id\":" << bundle.source_identity.candidate_pool_snapshot_id
      << ",\"map_snapshot_id\":" << bundle.source_identity.map_snapshot_id
      << ",\"map_epoch\":" << bundle.source_identity.map_epoch
      << ",\"occupancy_content_version\":" << bundle.source_identity.occupancy_content_version
      << ",\"cost_content_version\":" << bundle.source_identity.cost_content_version
      << ",\"candidate_count\":" << bundle.candidate_count
      << ",\"configured_horizon\":" << bundle.configured_horizon
      << ",\"effective_horizon\":" << bundle.effective_horizon
      << ",\"strict_map_association\":\"NOT_VERIFIED\""
      << ",\"currency_status\":"; json_string(records_, full_currency_status_string(currency.full.status));
    records_ << ",\"currency_reasons\":";
    json_string_array(records_, currency.full.reasons);
    records_ << ",\"risk_valid\":" << risks.valid_count
      << ",\"risk_unavailable\":" << risks.unavailable_count
      << ",\"risk_unavailable_details\":[";
    bool first_unavailable = true;
    for (const auto & diagnostic : risks.diagnostics) {
      if (diagnostic.eligibility.status == RiskEligibilityStatus::VALID) {continue;}
      if (!first_unavailable) {records_ << ',';}
      first_unavailable = false;
      records_ << "{\"source\":" << diagnostic.edge.source
        << ",\"target\":" << diagnostic.edge.target << ",\"status\":";
      json_string(records_, to_string(diagnostic.eligibility.status));
      records_ << ",\"reasons\":";
      json_string_array(records_, diagnostic.reasons);
      records_ << '}';
    }
    records_ << ']'
      << ",\"finite_lower_edges\":" << preview.lower_summary.finite_edge_count
      << ",\"submitted_q\":" << preview.submitted_q
      << ",\"dp_solver_count\":" << preview.dp_solver_count
      << ",\"baseline_dp_count\":" << preview.baseline_dp_count
      << ",\"freeze_duration_ns\":" << preview.freeze_duration.count()
      << ",\"dp_duration_ns\":" << preview.dp_duration.count();
    if (std::isfinite(preview.lower_summary.minimum)) {
      records_ << ",\"lower_min\":" << preview.lower_summary.minimum
        << ",\"lower_max\":" << preview.lower_summary.maximum;
    } else {
      records_ << ",\"lower_min\":null,\"lower_max\":null";
    }
    if (preview.competition) {
      records_ << ",\"selected_first\":" << preview.competition->selected_first
        << ",\"selected_sequence\":" << sequence_text(preview.competition->selected_sequence);
    }
    if (preview.objective) {records_ << ",\"objective\":" << *preview.objective;}
    records_ << ",\"map_receive_steady_age_ns\":" <<
      std::chrono::duration_cast<std::chrono::nanoseconds>(
      std::chrono::steady_clock::now() - maps.occupancy->received_steady_time).count()
      << "}\n";
    records_.flush();
  }

  void finish()
  {
    if (finished_) {return;}
    finished_ = true;
    std::ofstream out(std::filesystem::path(output_directory_) /
      "TAG_CH2_D_FIX_3_1_SUMMARY.json");
    if (!out) {return;}
    out << "{\n  \"evidence_scope\": \"REAL_ROS_VERIFIED only for frozen input and baseline DP when valid_previews>0\",\n"
      << "  \"read_only\": true,\n  \"action_clients\": 0,\n  \"publishers\": 0,\n"
      << "  \"received\": {\"occupancy\":" << occupancy_received_
      << ",\"raw_cost\":" << cost_received_ << ",\"candidate\":" << candidate_received_ << "},\n"
      << "  \"valid_previews\": " << valid_previews_ << ",\n"
      << "  \"rejected\": {\"map\":" << map_rejected_ << ",\"candidate\":"
      << candidate_rejected_ << ",\"joint\":" << joint_rejected_ << ",\"freeze\":"
      << freeze_rejected_ << ",\"preview\":" << preview_rejected_ << "},\n"
      << "  \"hard_invalidation_observations\": " << hard_invalidation_observations_ << ",\n"
      << "  \"last_capture_status\":"; json_string(out, last_capture_status_);
    out << ",\n  \"last_currency_status\":"; json_string(out, last_currency_status_);
    out << ",\n  \"last_error\":"; json_string(out, last_error_); out << "\n}\n";
  }

  std::unique_ptr<MapSnapshotStore> maps_;
  std::unique_ptr<FrontierBatchStore> candidates_;
  rclcpp::JumpHandler::SharedPtr jump_handler_;
  rclcpp::Subscription<nav_msgs::msg::OccupancyGrid>::SharedPtr occupancy_subscription_;
  rclcpp::Subscription<nav2_msgs::msg::Costmap>::SharedPtr cost_subscription_;
  rclcpp::Subscription<frontier_exploration_ros2::msg::TagCh2FrontierBatch>::SharedPtr
    candidate_subscription_;
  rclcpp::TimerBase::SharedPtr timer_;
  FastCorridorWorkspace workspace_;
  FrozenQueryConfiguration configuration_;
  PlannerConfigurationIdentity planner_;
  std::optional<RosFrozenDecisionBundle> frozen_bundle_;
  SteadyDuration risk_max_age_{}, prepare_duration_{};
  std::ofstream records_;
  std::chrono::steady_clock::time_point started_;
  std::string required_source_revision_, output_directory_, last_preview_key_;
  std::string last_error_, last_capture_status_, last_currency_status_;
  double duration_s_{};
  std::size_t planning_horizon_{};
  std::uint64_t run_id_{}, decision_sequence_{}, freeze_sequence_{};
  std::uint64_t joint_snapshot_sequence_{}, pool_snapshot_sequence_{};
  std::uint64_t occupancy_received_{}, cost_received_{}, candidate_received_{};
  std::uint64_t map_rejected_{}, candidate_rejected_{}, joint_rejected_{};
  std::uint64_t freeze_rejected_{}, preview_rejected_{}, valid_previews_{};
  std::uint64_t hard_invalidation_observations_{};
  bool finished_{};
};
}  // namespace tag_ch2::ros_adapter

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  try {
    const auto node = std::make_shared<tag_ch2::ros_adapter::ReadonlyDecisionProbe>();
    rclcpp::spin(node);
    const bool passed = node->passed();
    if (rclcpp::ok()) {rclcpp::shutdown();}
    return passed ? 0 : 1;
  } catch (const std::exception & error) {
    std::cerr << "read-only decision probe startup failure: " << error.what() << '\n';
    rclcpp::shutdown();
    return 1;
  }
}
