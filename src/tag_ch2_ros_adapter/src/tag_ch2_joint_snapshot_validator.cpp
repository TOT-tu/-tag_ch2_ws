#include "tag_ch2_ros_adapter/tag_ch2_frontier_batch_adapter.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_joint_snapshot.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_map_snapshot.hpp"

#include <rclcpp/rclcpp.hpp>

#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>

namespace tag_ch2::ros_adapter
{
namespace
{
constexpr std::uint64_t kFnvOffset = 14695981039346656037ULL;
constexpr std::uint64_t kFnvPrime = 1099511628211ULL;

std::int64_t seconds_to_ns(double seconds)
{
  if (!std::isfinite(seconds) || seconds < 0.0 || seconds > 1.0e6) {
    throw std::invalid_argument("duration must be finite and in [0, 1e6] seconds");
  }
  return static_cast<std::int64_t>(seconds * 1.0e9);
}

template<typename Values>
std::uint64_t payload_hash(const Values & values)
{
  std::uint64_t hash = kFnvOffset;
  for (const auto value : values) {
    hash ^= static_cast<std::uint8_t>(value);
    hash *= kFnvPrime;
  }
  return hash;
}

const char * relation_status_name(JointRelationRiskStatus status)
{
  return to_string(status);
}

const char * feature_status_name(RiskFeatureStatus status)
{
  switch (status) {
    case RiskFeatureStatus::VALID: return "VALID";
    case RiskFeatureStatus::TRUNCATED: return "TRUNCATED";
    case RiskFeatureStatus::EMPTY_CORRIDOR: return "EMPTY_CORRIDOR";
    case RiskFeatureStatus::NO_VALID_COST: return "NO_VALID_COST";
  }
  return "UNKNOWN";
}

void json_string(std::ostream & out, const std::string & value)
{
  out << '"';
  for (const unsigned char ch : value) {
    switch (ch) {
      case '\\': out << "\\\\"; break;
      case '"': out << "\\\""; break;
      case '\n': out << "\\n"; break;
      case '\r': out << "\\r"; break;
      case '\t': out << "\\t"; break;
      default:
        if (ch < 0x20U) {out << "\\u00" << std::hex << std::setw(2) << std::setfill('0')
                            << static_cast<unsigned>(ch) << std::dec << std::setfill(' ');}
        else {out << static_cast<char>(ch);}
    }
  }
  out << '"';
}
}  // namespace

// Read-only B2-CLOSEOUT-2 observer.  It never creates a publisher, service
// client, action client, or explorer-control interface.
class JointSnapshotValidator final : public rclcpp::Node
{
public:
  JointSnapshotValidator()
  : Node("tag_ch2_joint_snapshot_validator")
  {
    if (!get_parameter("use_sim_time").as_bool()) {
      throw std::invalid_argument("joint validation requires use_sim_time=true");
    }
    const std::string occupancy_topic = declare_parameter<std::string>("occupancy_topic", "/map");
    const std::string raw_cost_topic = declare_parameter<std::string>(
      "raw_cost_topic", "/global_costmap/costmap_raw");
    const std::string candidate_topic = declare_parameter<std::string>(
      "candidate_topic", "/explore/tag_ch2/frontier_batch");
    if (occupancy_topic.empty() || raw_cost_topic.empty() || candidate_topic.empty() ||
      raw_cost_topic == "/global_costmap/costmap")
    {
      throw std::invalid_argument("use distinct occupancy, complete raw Costmap, and candidate topics");
    }
    FreshnessPolicy policy;
    policy.max_occupancy_age_ns = seconds_to_ns(declare_parameter("max_occupancy_age_s", 5.0));
    policy.max_cost_age_ns = seconds_to_ns(declare_parameter("max_cost_age_s", 5.0));
    policy.max_timestamp_delta_ns = seconds_to_ns(declare_parameter("max_map_time_delta_s", 2.0));
    policy.future_tolerance_ns = seconds_to_ns(declare_parameter("future_tolerance_s", 0.25));
    maps_ = std::make_unique<MapSnapshotStore>(policy);

    FrontierBatchAdapterConfig adapter;
    const auto revision = declare_parameter<std::string>("required_source_revision", "");
    if (revision.empty()) {throw std::invalid_argument("required_source_revision must be a full SHA-1");}
    adapter.accepted_source_revisions = {revision};
    batches_ = std::make_unique<FrontierBatchStore>(adapter);
    required_source_revision_ = revision;
    max_candidates_ = static_cast<std::size_t>(std::max<std::int64_t>(
      1, declare_parameter<std::int64_t>("max_candidates", 12)));
    max_candidate_map_delta_ns_ = seconds_to_ns(
      declare_parameter("max_candidate_map_time_delta_s", 2.0));
    duration_s_ = declare_parameter("duration_s", 45.0);
    if (!std::isfinite(duration_s_) || duration_s_ <= 0.0) {
      throw std::invalid_argument("duration_s must be finite and positive");
    }
    risk_.corridor_half_width = declare_parameter("corridor_half_width", 0.5);
    risk_.occupied_threshold = declare_parameter("occupied_threshold", 65);
    risk_.weights = {declare_parameter("alpha_occupied", 0.4),
      declare_parameter("alpha_unknown", 0.2), declare_parameter("alpha_navigation_cost", 0.4)};
    validate_risk_weights(risk_.weights);
    if (!std::isfinite(risk_.corridor_half_width) || risk_.corridor_half_width < 0.0 ||
      risk_.occupied_threshold < 0 || risk_.occupied_threshold > 100)
    {
      throw std::invalid_argument("invalid risk parameters");
    }
    unified_.distance_weight = declare_parameter("unified_distance_weight", 1.0);
    unified_.sensor_range = declare_parameter("unified_sensor_range", 0.0);
    unified_.gain_exponent = declare_parameter("unified_gain_exponent", 0.0);
    unified_.endpoint_policy = EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED;
    unified_.epsilon = declare_parameter("unified_epsilon", 1.0e-9);
    local_parameter_version_ = static_cast<std::uint64_t>(std::max<std::int64_t>(
      1, declare_parameter<std::int64_t>("local_parameter_version", 1)));
    output_directory_ = declare_parameter<std::string>(
      "output_directory", "/tmp/tag_ch2_b2_closeout_2_evidence");
    std::filesystem::create_directories(output_directory_);
    relations_.open(std::filesystem::path(output_directory_) / "TAG_CH2_B2_CLOSEOUT_2_RELATIONS.csv");
    if (!relations_) {throw std::runtime_error("cannot open relation evidence CSV");}
    relations_ << std::setprecision(17)
      << "joint_snapshot_id,batch_id,source_node,target_node,candidates,relations,"
         "map_epoch,occupancy_content,cost_content,map_association,relation_status,"
         "risk_feature_status,decision_risk_present,decision_risk,raw_risk,"
         "valid_cost_samples,cost_coverage\n";

    rcl_jump_threshold_t threshold{};
    threshold.on_clock_change = false;
    threshold.min_backward.nanoseconds = -1;
    jump_handler_ = get_clock()->create_jump_callback(nullptr,
      [this](const rcl_time_jump_t &) {maps_->notify_time_reset();}, threshold);

    // Map publisher is normally transient-local. A volatile raw-cost subscriber
    // remains compatible with either volatile or transient-local raw publishers.
    occupancy_subscription_ = create_subscription<nav_msgs::msg::OccupancyGrid>(occupancy_topic,
      rclcpp::QoS(10).reliable().transient_local(),
      [this](nav_msgs::msg::OccupancyGrid::ConstSharedPtr message) {receive_occupancy(*message);});
    cost_subscription_ = create_subscription<nav2_msgs::msg::Costmap>(raw_cost_topic,
      rclcpp::QoS(10).reliable().durability_volatile(),
      [this](nav2_msgs::msg::Costmap::ConstSharedPtr message) {receive_cost(*message);});
    candidate_subscription_ = create_subscription<frontier_exploration_ros2::msg::TagCh2FrontierBatch>(
      candidate_topic, rclcpp::QoS(10).reliable().durability_volatile(),
      [this](frontier_exploration_ros2::msg::TagCh2FrontierBatch::ConstSharedPtr message) {
        receive_candidate(*message);
      });
    started_ = std::chrono::steady_clock::now();
    timer_ = create_wall_timer(std::chrono::milliseconds(200), [this]() {tick();});
    RCLCPP_INFO(get_logger(), "read-only joint validator: map='%s' raw_cost='%s' candidates='%s'",
      occupancy_topic.c_str(), raw_cost_topic.c_str(), candidate_topic.c_str());
  }

  bool passed() const noexcept {return accepted_joint_snapshots_ > 0U;}

private:
  void receive_occupancy(const nav_msgs::msg::OccupancyGrid & message)
  {
    ++occupancy_received_;
    try {
      maps_->receive_occupancy(message, get_clock()->now().nanoseconds());
      occupancy_payload_hash_ = payload_hash(message.data);
    } catch (const std::exception & error) {
      ++map_rejected_; last_map_rejection_ = error.what();
      RCLCPP_WARN(get_logger(), "occupancy rejected: %s", error.what());
    }
  }

  void receive_cost(const nav2_msgs::msg::Costmap & message)
  {
    ++cost_received_;
    try {
      maps_->receive_cost(message, get_clock()->now().nanoseconds());
      cost_payload_hash_ = payload_hash(message.data);
    } catch (const std::exception & error) {
      ++map_rejected_; last_map_rejection_ = error.what();
      RCLCPP_WARN(get_logger(), "raw Costmap rejected: %s", error.what());
    }
  }

  void receive_candidate(const frontier_exploration_ros2::msg::TagCh2FrontierBatch & message)
  {
    ++candidate_received_;
    const auto result = batches_->receive(message);
    if (!result.batch) {
      ++candidate_rejected_[to_string(result.status)];
      last_candidate_rejection_ = result.reason;
      RCLCPP_WARN(get_logger(), "candidate batch rejected (%s): %s", to_string(result.status),
        result.reason.c_str());
      return;
    }
    ++candidate_accepted_;
  }

  void tick()
  {
    try {
      maps_->observe_simulation_time(get_clock()->now().nanoseconds());
      const auto batch = batches_->latest();
      if (batch) {attempt_joint_snapshot(batch);}
      check_frozen_currency(batch);
      if (std::chrono::duration<double>(std::chrono::steady_clock::now() - started_).count() >= duration_s_) {
        finish();
        rclcpp::shutdown();
      }
    } catch (const std::exception & error) {
      terminal_error_ = error.what();
      RCLCPP_ERROR(get_logger(), "joint validation failed: %s", error.what());
      finish();
      rclcpp::shutdown();
    }
  }

  void attempt_joint_snapshot(const std::shared_ptr<const AdaptedFrontierBatch> & batch)
  {
    const auto captured = maps_->capture(get_clock()->now().nanoseconds());
    if (!captured.snapshot) {
      ++capture_rejected_[to_string(captured.status)];
      last_capture_rejection_ = captured.reason;
      return;
    }
    const auto & map = *captured.snapshot;
    const std::string key = batch->metadata.session_id + ":" + std::to_string(batch->metadata.batch_id) +
      ":" + std::to_string(map.epoch) + ":" + std::to_string(map.occupancy->content_version) +
      ":" + std::to_string(map.cost->content_version);
    if (key == last_joint_key_) {return;}
    last_joint_key_ = key;
    JointSnapshotBuildRequest request;
    request.joint_snapshot_id = ++joint_snapshot_sequence_;
    request.candidate_pool_snapshot_id = ++pool_snapshot_sequence_;
    request.maps = captured.snapshot;
    request.batch = batch;
    request.required_source_revision = required_source_revision_;
    request.max_candidates = max_candidates_;
    request.unified_cost = unified_;
    request.local_parameter_version = local_parameter_version_;
    request.risk_configuration = risk_;
    request.max_candidate_map_time_delta_ns = max_candidate_map_delta_ns_;
    // Do not populate a claimed VERIFIED association: no trusted verifier exists.
    request.map_evidence.claimed_status = SourceAssociationStatus::NOT_VERIFIED;
    const auto result = build_joint_decision_snapshot(request, workspace_);
    ++joint_build_status_[to_string(result.status)];
    if (!result.snapshot) {last_joint_rejection_ = result.reason; return;}
    frozen_ = result.snapshot;
    if (result.status == JointSnapshotBuildStatus::VALID_MAP_ASSOCIATION_NOT_VERIFIED &&
      !frozen_->candidate_pool()->candidates().empty())
    {
      ++accepted_joint_snapshots_;
    }
    write_relations(*frozen_, result.status);
  }

  void write_relations(const JointDecisionSnapshot & snapshot, JointSnapshotBuildStatus build_status)
  {
    const auto & maps = *snapshot.maps();
    const auto & pool = *snapshot.candidate_pool();
    for (const auto & risk : snapshot.relation_risks()) {
      relations_ << snapshot.snapshot_id() << ',' << snapshot.batch()->metadata.batch_id << ','
        << risk.relation.source_node_id << ',' << risk.relation.target_node_id << ','
        << pool.candidates().size() << ',' << pool.relations().size() << ',' << maps.epoch << ','
        << maps.occupancy->content_version << ',' << maps.cost->content_version << ','
        << to_string(build_status) << ',' << relation_status_name(risk.status) << ','
        << feature_status_name(risk.features.status) << ',' << std::boolalpha
        << risk.decision_risk_score.has_value() << ',';
      if (risk.decision_risk_score) {relations_ << *risk.decision_risk_score;}
      relations_ << ',';
      if (risk.features.risk_score) {relations_ << *risk.features.risk_score;}
      relations_ << ',' << risk.features.valid_cost_sample_count << ',';
      if (risk.features.cost_sample_coverage) {relations_ << *risk.features.cost_sample_coverage;}
      relations_ << '\n';
      ++relation_statuses_[relation_status_name(risk.status)];
      ++feature_statuses_[feature_status_name(risk.features.status)];
    }
    relations_.flush();
  }

  void check_frozen_currency(const std::shared_ptr<const AdaptedFrontierBatch> & batch)
  {
    if (!frozen_ || !batch) {return;}
    const auto result = check_joint_snapshot_currency(*frozen_, *maps_, batch->metadata,
      local_parameter_version_);
    const std::string status = to_string(result.status);
    if (status != last_currency_status_) {
      ++currency_statuses_[status];
      last_currency_status_ = status;
      last_currency_reason_ = result.reason;
    }
  }

  static void json_counts(std::ostream & out, const std::map<std::string, std::uint64_t> & values)
  {
    out << '{'; bool first = true;
    for (const auto & [key, value] : values) {
      if (!first) {out << ',';} first = false;
      json_string(out, key); out << ':' << value;
    }
    out << '}';
  }

  void finish()
  {
    if (finished_) {return;}
    finished_ = true;
    const auto counters = maps_->counters();
    std::ofstream out(std::filesystem::path(output_directory_) / "TAG_CH2_B2_CLOSEOUT_2_SUMMARY.json");
    if (!out) {throw std::runtime_error("cannot write joint validation summary");}
    out << std::boolalpha << "{\n  \"evidence_classification\": \"REAL_ROS_VERIFIED only when this file is produced by a live run\",\n"
      << "  \"read_only\": true,\n  \"required_source_revision\": ";
    json_string(out, required_source_revision_);
    out << ",\n  \"received\": {\"occupancy\":" << occupancy_received_ << ",\"raw_cost\":"
      << cost_received_ << ",\"candidate\":" << candidate_received_ << "},\n"
      << "  \"accepted_candidate_batches\": " << candidate_accepted_ << ",\n"
      << "  \"nonempty_valid_not_verified_joint_snapshots\": " << accepted_joint_snapshots_ << ",\n"
      << "  \"map_versions\": {\"epoch\":" << counters.epoch << ",\"occupancy_content\":"
      << counters.occupancy_content << ",\"cost_content\":" << counters.cost_content << "},\n"
      << "  \"actual_payload_fnv1a64\": {\"occupancy\":" << occupancy_payload_hash_ << ",\"raw_cost\":"
      << cost_payload_hash_ << "},\n  \"joint_build_statuses\": "; json_counts(out, joint_build_status_);
    out << ",\n  \"relation_statuses\": "; json_counts(out, relation_statuses_);
    out << ",\n  \"risk_feature_statuses\": "; json_counts(out, feature_statuses_);
    out << ",\n  \"currency_statuses\": "; json_counts(out, currency_statuses_);
    out << ",\n  \"candidate_rejections\": "; json_counts(out, candidate_rejected_);
    out << ",\n  \"capture_rejections\": "; json_counts(out, capture_rejected_);
    out << ",\n  \"map_rejections\": " << map_rejected_ << ",\n  \"strict_map_association\": \"NOT_VERIFIED; no trusted cross-module content binding exists\",\n"
      << "  \"last_reasons\": {\"map\":"; json_string(out, last_map_rejection_);
    out << ",\"candidate\":"; json_string(out, last_candidate_rejection_);
    out << ",\"capture\":"; json_string(out, last_capture_rejection_);
    out << ",\"joint\":"; json_string(out, last_joint_rejection_);
    out << ",\"currency\":"; json_string(out, last_currency_reason_);
    out << ",\"terminal\":"; json_string(out, terminal_error_); out << "}\n}\n";
    relations_.flush();
  }

  std::unique_ptr<MapSnapshotStore> maps_;
  std::unique_ptr<FrontierBatchStore> batches_;
  rclcpp::JumpHandler::SharedPtr jump_handler_;
  rclcpp::Subscription<nav_msgs::msg::OccupancyGrid>::SharedPtr occupancy_subscription_;
  rclcpp::Subscription<nav2_msgs::msg::Costmap>::SharedPtr cost_subscription_;
  rclcpp::Subscription<frontier_exploration_ros2::msg::TagCh2FrontierBatch>::SharedPtr candidate_subscription_;
  rclcpp::TimerBase::SharedPtr timer_;
  FastCorridorWorkspace workspace_;
  UnifiedCostConfig unified_;
  JointRiskConfiguration risk_;
  std::string required_source_revision_, output_directory_, last_joint_key_, last_currency_status_;
  std::string last_map_rejection_, last_candidate_rejection_, last_capture_rejection_, last_joint_rejection_;
  std::string last_currency_reason_, terminal_error_;
  std::shared_ptr<const JointDecisionSnapshot> frozen_;
  std::ofstream relations_;
  std::chrono::steady_clock::time_point started_;
  double duration_s_{};
  std::size_t max_candidates_{};
  std::int64_t max_candidate_map_delta_ns_{};
  std::uint64_t local_parameter_version_{}, joint_snapshot_sequence_{}, pool_snapshot_sequence_{};
  std::uint64_t occupancy_received_{}, cost_received_{}, candidate_received_{}, candidate_accepted_{};
  std::uint64_t map_rejected_{}, accepted_joint_snapshots_{}, occupancy_payload_hash_{}, cost_payload_hash_{};
  std::map<std::string, std::uint64_t> candidate_rejected_, capture_rejected_, joint_build_status_;
  std::map<std::string, std::uint64_t> relation_statuses_, feature_statuses_, currency_statuses_;
  bool finished_{};
};
}  // namespace tag_ch2::ros_adapter

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  try {
    const auto node = std::make_shared<tag_ch2::ros_adapter::JointSnapshotValidator>();
    rclcpp::spin(node);
    const bool passed = node->passed();
    if (rclcpp::ok()) {rclcpp::shutdown();}
    return passed ? 0 : 1;
  } catch (const std::exception & error) {
    std::cerr << "joint snapshot validator startup failure: " << error.what() << '\n';
    rclcpp::shutdown();
    return 1;
  }
}
