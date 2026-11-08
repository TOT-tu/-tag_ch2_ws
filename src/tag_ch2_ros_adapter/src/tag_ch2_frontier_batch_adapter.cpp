#include "tag_ch2_ros_adapter/tag_ch2_frontier_batch_adapter.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <set>
#include <stdexcept>
#include <utility>

namespace tag_ch2::ros_adapter
{
namespace
{
using Message = frontier_exploration_ros2::msg::TagCh2FrontierBatch;

bool nonblank(const std::string & value)
{
  return !value.empty() && value.find_first_not_of(" \t\r\n") != std::string::npos;
}

bool finite_point(const geometry_msgs::msg::Point & point)
{
  return std::isfinite(point.x) && std::isfinite(point.y) && std::isfinite(point.z);
}

bool valid_revision_shape(const std::string & revision)
{
  return revision.size() == 40U && std::all_of(
    revision.begin(), revision.end(), [](unsigned char value) {
      return (value >= '0' && value <= '9') || (value >= 'a' && value <= 'f');
    });
}

std::optional<std::int64_t> stamp_ns(const builtin_interfaces::msg::Time & stamp)
{
  if (stamp.sec < 0 || stamp.nanosec >= 1000000000U) {
    return std::nullopt;
  }
  constexpr std::int64_t billion = 1000000000LL;
  if (stamp.sec > std::numeric_limits<std::int64_t>::max() / billion) {
    return std::nullopt;
  }
  return stamp.sec * billion + static_cast<std::int64_t>(stamp.nanosec);
}

std::optional<double> planar_yaw(const geometry_msgs::msg::Quaternion & quaternion)
{
  const double values[]{quaternion.x, quaternion.y, quaternion.z, quaternion.w};
  if (!std::all_of(std::begin(values), std::end(values), [](double value) {
      return std::isfinite(value);
    }))
  {
    return std::nullopt;
  }
  const double norm = std::sqrt(
    quaternion.x * quaternion.x + quaternion.y * quaternion.y +
    quaternion.z * quaternion.z + quaternion.w * quaternion.w);
  if (std::abs(norm - 1.0) > 1.0e-9 ||
    std::abs(quaternion.x) > 1.0e-9 || std::abs(quaternion.y) > 1.0e-9)
  {
    return std::nullopt;
  }
  return std::atan2(
    2.0 * (quaternion.w * quaternion.z + quaternion.x * quaternion.y),
    1.0 - 2.0 * (quaternion.y * quaternion.y + quaternion.z * quaternion.z));
}

FrontierBatchAdaptResult rejected(FrontierBatchAdaptStatus status, std::string reason)
{
  return {status, nullptr, std::move(reason)};
}

bool is_normal_event(std::uint8_t event)
{
  return event == Message::EVENT_NORMAL_SELECTION ||
         event == Message::EVENT_PREEMPTION_RESELECTION ||
         event == Message::EVENT_SUPPRESSION_CLEARED_RESELECTION;
}

bool valid_outcome(std::uint8_t outcome)
{
  return outcome == Message::OUTCOME_CANDIDATES_AVAILABLE ||
         outcome == Message::OUTCOME_NO_CANDIDATES ||
         outcome == Message::OUTCOME_ALL_SUPPRESSED;
}

std::optional<std::uint64_t> generation(std::int64_t value)
{
  return value < 0 ? std::nullopt : std::optional<std::uint64_t>{
    static_cast<std::uint64_t>(value)};
}

std::string canonical_parameters(
  const frontier_exploration_ros2::msg::TagCh2FrontierExportParameters & p)
{
  // Copied field-for-field from frontier_candidate_export.cpp in the audited
  // explorer revision; this adapter must not invent another serialization.
  std::ostringstream stream;
  stream.imbue(std::locale::classic());
  stream << std::boolalpha << std::setprecision(std::numeric_limits<double>::max_digits10)
         << p.schema_version << '|'
         << p.frontier_map_optimization_enabled << '|'
         << p.sigma_s << '|' << p.sigma_r << '|' << p.dilation_kernel_radius_cells << '|'
         << p.occ_threshold << '|' << p.min_frontier_size_cells << '|'
         << p.frontier_candidate_min_goal_distance_m << '|'
         << p.frontier_selection_min_distance << '|' << p.frontier_visit_tolerance << '|'
         << p.escape_enabled << '|' << p.sensor_effective_range_m << '|'
         << p.weight_distance_wd << '|' << p.weight_gain_ws << '|'
         << p.max_linear_speed_vmax << '|' << p.max_angular_speed_wmax << '|'
         << p.mrtsp_solver.size() << ':' << p.mrtsp_solver << '|'
         << p.dp_solver_candidate_limit << '|' << p.dp_planning_horizon << '|'
         << p.frontier_suppression_enabled << '|'
         << p.frontier_suppression_attempt_threshold << '|'
         << p.frontier_suppression_base_size_m << '|'
         << p.frontier_suppression_expansion_size_m << '|'
         << p.frontier_suppression_timeout_s << '|'
         << p.frontier_suppression_no_progress_timeout_s << '|'
         << p.frontier_suppression_progress_epsilon_m << '|'
         << p.frontier_suppression_startup_grace_period_s << '|'
         << p.frontier_suppression_max_attempt_records << '|'
         << p.frontier_suppression_max_regions << '|'
         << p.goal_preemption_enabled << '|' << p.goal_skip_on_blocked_goal << '|'
         << p.goal_preemption_min_interval_s << '|'
         << p.goal_preemption_lidar_range_m << '|'
         << p.goal_preemption_lidar_fov_deg << '|'
         << p.goal_preemption_lidar_ray_step_deg << '|'
         << p.goal_preemption_complete_if_within_m << '|'
         << p.goal_preemption_lidar_min_reveal_length_m << '|'
         << p.goal_preemption_lidar_yaw_offset_deg << '|'
         << p.global_frame.size() << ':' << p.global_frame << '|'
         << p.robot_base_frame.size() << ':' << p.robot_base_frame;
  return stream.str();
}
}  // namespace

std::uint64_t formal_candidate_parameter_fingerprint(
  const frontier_exploration_ros2::msg::TagCh2FrontierExportParameters & parameters)
{
  constexpr std::uint64_t offset_basis = 14695981039346656037ULL;
  constexpr std::uint64_t prime = 1099511628211ULL;
  std::uint64_t hash = offset_basis;
  for (const unsigned char value : canonical_parameters(parameters)) {
    hash ^= value;
    hash *= prime;
  }
  return hash;
}

FrontierBatchAdaptResult adapt_frontier_batch(
  const Message & message, const FrontierBatchAdapterConfig & config)
{
  if (config.expected_schema_version == 0U ||
    config.expected_parameter_schema_version == 0U ||
    !nonblank(config.required_source_kind) || config.accepted_source_revisions.empty())
  {
    return rejected(FrontierBatchAdaptStatus::INVALID_SCHEMA,
      "frontier batch adapter configuration is incomplete");
  }
  if (message.schema_version != config.expected_schema_version ||
    message.parameters.schema_version != config.expected_parameter_schema_version)
  {
    return rejected(FrontierBatchAdaptStatus::INVALID_SCHEMA,
      "batch or parameter schema version differs from the audited contract");
  }
  if (message.source_kind != config.required_source_kind) {
    return rejected(FrontierBatchAdaptStatus::INVALID_SOURCE,
      "source_kind is not the main explorer post-suppression stream");
  }
  if (!valid_revision_shape(message.source_revision) ||
    std::find(config.accepted_source_revisions.begin(), config.accepted_source_revisions.end(),
    message.source_revision) == config.accepted_source_revisions.end())
  {
    return rejected(FrontierBatchAdaptStatus::INVALID_REVISION,
      "source_revision is malformed or not in the audited revision allow-list");
  }
  if (!nonblank(message.session_id) || message.batch_id == 0U) {
    return rejected(FrontierBatchAdaptStatus::INVALID_IDENTITY,
      "session_id must be nonblank and batch_id must be non-zero");
  }
  if ((!is_normal_event(message.event_type) &&
    message.event_type != Message::EVENT_ESCAPE_SELECTION) || !valid_outcome(message.outcome))
  {
    return rejected(FrontierBatchAdaptStatus::INVALID_EVENT_OR_OUTCOME,
      "event_type or outcome is outside the schema-2 enumeration");
  }
  const bool has_candidates = !message.candidates.empty();
  if ((message.outcome == Message::OUTCOME_CANDIDATES_AVAILABLE) != has_candidates ||
    (message.outcome == Message::OUTCOME_ALL_SUPPRESSED &&
    (has_candidates || message.candidates_before_suppression == 0U)) ||
    (message.outcome == Message::OUTCOME_NO_CANDIDATES &&
    (has_candidates || message.candidates_before_suppression != 0U)))
  {
    return rejected(FrontierBatchAdaptStatus::INVALID_EVENT_OR_OUTCOME,
      "outcome is inconsistent with the exported candidate count");
  }
  if (message.candidates_after_suppression != message.candidates.size() ||
    message.candidates_before_suppression < message.candidates_after_suppression ||
    (is_normal_event(message.event_type) && !message.suppression_filter_executed))
  {
    return rejected(FrontierBatchAdaptStatus::INVALID_SUPPRESSION_EVIDENCE,
      "normal batch lacks consistent post-suppression count evidence");
  }
  const auto header_stamp = stamp_ns(message.header.stamp);
  const auto pose_stamp = stamp_ns(message.robot_pose_stamp);
  if (!nonblank(message.header.frame_id) || !header_stamp || !pose_stamp) {
    return rejected(FrontierBatchAdaptStatus::INVALID_FRAME_OR_TIME,
      "frame_id or batch/robot timestamp is invalid");
  }
  const auto yaw = planar_yaw(message.robot_pose.orientation);
  if (!finite_point(message.robot_pose.position) || !yaw ||
    !nonblank(message.robot_pose_source))
  {
    return rejected(FrontierBatchAdaptStatus::INVALID_ROBOT_POSE,
      "robot pose is non-finite, non-planar, unnormalized, or lacks a source");
  }
  const auto map_generation = generation(message.map_generation);
  const auto decision_generation = generation(message.decision_map_generation);
  const auto cost_generation = generation(message.costmap_generation);
  const auto local_cost_generation = generation(message.local_costmap_generation);
  if (!map_generation || !decision_generation || !cost_generation || !local_cost_generation) {
    return rejected(FrontierBatchAdaptStatus::INVALID_GENERATION,
      "source generation fields must be non-negative");
  }
  const std::uint64_t actual_parameter_fingerprint =
    formal_candidate_parameter_fingerprint(message.parameters);
  if (message.parameters.fingerprint_fnv1a64 == 0U ||
    message.parameters.fingerprint_fnv1a64 != actual_parameter_fingerprint)
  {
    return rejected(FrontierBatchAdaptStatus::INVALID_PARAMETER_FINGERPRINT,
      "explorer parameter fingerprint is zero or differs from the exported parameter content");
  }

  const CandidateProcessingMode mode = is_normal_event(message.event_type) ?
    CandidateProcessingMode::NORMAL : CandidateProcessingMode::ESCAPE;
  const SuppressionFilterStatus suppression =
    mode == CandidateProcessingMode::NORMAL && message.suppression_filter_executed ?
    SuppressionFilterStatus::CONFIRMED_FILTERED : SuppressionFilterStatus::NOT_VERIFIED;
  CandidateSourceVersionMetadata version{
    message.batch_id, *map_generation, *decision_generation, *cost_generation,
    *local_cost_generation, *header_stamp};

  std::set<std::size_t> pre_suppression_indices;
  std::vector<CandidateInput> candidates;
  candidates.reserve(message.candidates.size());
  for (std::size_t index = 0U; index < message.candidates.size(); ++index) {
    const auto & source = message.candidates[index];
    if (source.source_index != index ||
      source.pre_suppression_source_index >= message.candidates_before_suppression ||
      !pre_suppression_indices.insert(source.pre_suppression_source_index).second ||
      source.size <= 0 || !finite_point(source.centroid) ||
      !finite_point(source.center_point) || !finite_point(source.start_world_point) ||
      (source.has_goal_point && !finite_point(source.goal_point)))
    {
      return rejected(FrontierBatchAdaptStatus::INVALID_CANDIDATE_SEQUENCE,
        "candidate indices, geometry, or frontier size violate the schema-2 contract");
    }
    CandidateInput candidate;
    candidate.source_index = index;
    candidate.pre_suppression_source_index = source.pre_suppression_source_index;
    candidate.source_id = std::nullopt;
    candidate.centroid = {source.centroid.x, source.centroid.y};
    candidate.center_point = {source.center_point.x, source.center_point.y};
    if (source.has_goal_point) {
      candidate.goal_point = Point2d{source.goal_point.x, source.goal_point.y};
    }
    candidate.frontier_size = source.size;
    candidate.source_frame_id = message.header.frame_id;
    candidate.source_kind = CandidateSourceKind::FRONTIER_EXPLORER;
    candidate.processing_mode = mode;
    candidate.suppression_status = suppression;
    candidate.source_version = version;
    candidates.push_back(std::move(candidate));
  }

  CandidateBatchMetadata metadata;
  metadata.source_kind = CandidateSourceKind::FRONTIER_EXPLORER;
  metadata.source_label = "formal-main-explorer-schema-2";
  metadata.schema_version = message.schema_version;
  metadata.source_revision = message.source_revision;
  metadata.source_kind_label = message.source_kind;
  metadata.session_id = message.session_id;
  metadata.batch_id = message.batch_id;
  metadata.source_event_type = message.event_type;
  metadata.source_outcome = message.outcome;
  metadata.parameter_fingerprint = message.parameters.fingerprint_fnv1a64;
  metadata.processing_mode = mode;
  metadata.suppression_status = suppression;
  metadata.source_version = version;

  FrozenRobotPoseInput robot_pose{
    {message.robot_pose.position.x, message.robot_pose.position.y}, *yaw,
    message.header.frame_id, *pose_stamp, message.robot_pose_source, std::nullopt};
  auto source_copy = std::make_shared<const Message>(message);
  auto batch = std::make_shared<const AdaptedFrontierBatch>(AdaptedFrontierBatch{
      std::move(metadata), std::move(robot_pose), std::move(candidates),
      FormalCandidateSourceTrustStatus::VERIFIED_MAIN_EXPLORER, *header_stamp,
      message.candidates_before_suppression, message.candidates_after_suppression,
      std::move(source_copy)});
  return {FrontierBatchAdaptStatus::VALID, std::move(batch),
    "audited schema-2 main-explorer batch accepted"};
}

FrontierBatchStore::FrontierBatchStore(FrontierBatchAdapterConfig config)
: config_(std::move(config))
{
}

FrontierBatchAdaptResult FrontierBatchStore::receive(const Message & message)
{
  FrontierBatchAdaptResult result = adapt_frontier_batch(message, config_);
  std::lock_guard<std::mutex> lock(mutex_);
  if (receive_count_ == std::numeric_limits<std::uint64_t>::max()) {
    throw std::overflow_error("frontier batch receive counter exhausted");
  }
  ++receive_count_;
  if (result.status != FrontierBatchAdaptStatus::VALID) {
    return result;
  }
  if (latest_ && latest_->metadata.session_id == result.batch->metadata.session_id &&
    result.batch->metadata.batch_id <= latest_->metadata.batch_id)
  {
    return rejected(FrontierBatchAdaptStatus::INVALID_IDENTITY,
      "batch_id must increase strictly within one session");
  }
  latest_ = result.batch;
  return result;
}

std::shared_ptr<const AdaptedFrontierBatch> FrontierBatchStore::latest() const
{
  std::lock_guard<std::mutex> lock(mutex_);
  return latest_;
}

std::uint64_t FrontierBatchStore::receive_count() const
{
  std::lock_guard<std::mutex> lock(mutex_);
  return receive_count_;
}

FrontierBatchObservation FrontierBatchStore::observe() const
{
  std::lock_guard<std::mutex> lock(mutex_);
  return {latest_, receive_count_};
}

const char * to_string(FrontierBatchAdaptStatus status) noexcept
{
  switch (status) {
    case FrontierBatchAdaptStatus::VALID: return "VALID";
    case FrontierBatchAdaptStatus::INVALID_SCHEMA: return "INVALID_SCHEMA";
    case FrontierBatchAdaptStatus::INVALID_SOURCE: return "INVALID_SOURCE";
    case FrontierBatchAdaptStatus::INVALID_REVISION: return "INVALID_REVISION";
    case FrontierBatchAdaptStatus::INVALID_IDENTITY: return "INVALID_IDENTITY";
    case FrontierBatchAdaptStatus::INVALID_EVENT_OR_OUTCOME:
      return "INVALID_EVENT_OR_OUTCOME";
    case FrontierBatchAdaptStatus::INVALID_SUPPRESSION_EVIDENCE:
      return "INVALID_SUPPRESSION_EVIDENCE";
    case FrontierBatchAdaptStatus::INVALID_FRAME_OR_TIME: return "INVALID_FRAME_OR_TIME";
    case FrontierBatchAdaptStatus::INVALID_ROBOT_POSE: return "INVALID_ROBOT_POSE";
    case FrontierBatchAdaptStatus::INVALID_GENERATION: return "INVALID_GENERATION";
    case FrontierBatchAdaptStatus::INVALID_PARAMETER_FINGERPRINT:
      return "INVALID_PARAMETER_FINGERPRINT";
    case FrontierBatchAdaptStatus::INVALID_CANDIDATE_SEQUENCE:
      return "INVALID_CANDIDATE_SEQUENCE";
  }
  return "UNKNOWN";
}

}  // namespace tag_ch2::ros_adapter
