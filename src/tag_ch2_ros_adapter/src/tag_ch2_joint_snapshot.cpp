#include "tag_ch2_ros_adapter/tag_ch2_joint_snapshot.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace tag_ch2::ros_adapter
{
namespace
{
bool nonblank(const std::string & value)
{
  return !value.empty() && value.find_first_not_of(" \t\r\n") != std::string::npos;
}

std::int64_t absolute_delta(std::int64_t lhs, std::int64_t rhs)
{
  return lhs >= rhs ? lhs - rhs : rhs - lhs;
}

bool version_equal(
  const CandidateSourceVersionMetadata & lhs,
  const CandidateSourceVersionMetadata & rhs)
{
  return lhs.candidate_set_version == rhs.candidate_set_version &&
         lhs.map_generation == rhs.map_generation &&
         lhs.decision_map_generation == rhs.decision_map_generation &&
         lhs.costmap_generation == rhs.costmap_generation &&
         lhs.local_costmap_generation == rhs.local_costmap_generation &&
         lhs.source_timestamp_ns == rhs.source_timestamp_ns;
}

std::optional<std::string> association_conflict(
  const StrictMapAssociationEvidence & evidence,
  const MapSnapshot & maps)
{
  if (evidence.claimed_status == SourceAssociationStatus::MISMATCH) {
    return nonblank(evidence.evidence) ? evidence.evidence :
           "caller declared a map association mismatch";
  }
  if (evidence.map_snapshot_id && *evidence.map_snapshot_id != maps.snapshot_id) {
    return "map snapshot id conflicts with the supplied content evidence";
  }
  if (evidence.epoch && *evidence.epoch != maps.epoch) {
    return "map epoch conflicts with the supplied content evidence";
  }
  if (evidence.occupancy_content_version &&
    *evidence.occupancy_content_version != maps.occupancy->content_version)
  {
    return "occupancy content version conflicts with the supplied evidence";
  }
  if (evidence.cost_content_version &&
    *evidence.cost_content_version != maps.cost->content_version)
  {
    return "cost content version conflicts with the supplied evidence";
  }
  return std::nullopt;
}

JointRelationRiskStatus relation_status(
  RiskFeatureStatus feature_status, SourceAssociationStatus association)
{
  switch (feature_status) {
    case RiskFeatureStatus::TRUNCATED: return JointRelationRiskStatus::TRUNCATED;
    case RiskFeatureStatus::EMPTY_CORRIDOR: return JointRelationRiskStatus::EMPTY_CORRIDOR;
    case RiskFeatureStatus::NO_VALID_COST: return JointRelationRiskStatus::NO_VALID_COST;
    case RiskFeatureStatus::VALID:
      return association == SourceAssociationStatus::VERIFIED ?
             JointRelationRiskStatus::VALID :
             JointRelationRiskStatus::MAP_ASSOCIATION_NOT_VERIFIED;
  }
  throw std::logic_error("unknown risk feature status");
}
}  // namespace

JointDecisionSnapshot::JointDecisionSnapshot(
  std::uint64_t snapshot_id,
  std::shared_ptr<const MapSnapshot> maps,
  std::shared_ptr<const AdaptedFrontierBatch> batch,
  std::shared_ptr<const CandidatePoolSnapshot> candidate_pool,
  MapSnapshotAssociation map_association,
  std::int64_t maximum_candidate_map_time_delta_ns,
  UnifiedCostConfig unified_cost,
  std::uint64_t local_parameter_version,
  JointRiskConfiguration risk_configuration,
  std::vector<JointRelationRisk> relation_risks)
: snapshot_id_(snapshot_id),
  maps_(std::move(maps)),
  batch_(std::move(batch)),
  candidate_pool_(std::move(candidate_pool)),
  map_association_(std::move(map_association)),
  maximum_candidate_map_time_delta_ns_(maximum_candidate_map_time_delta_ns),
  unified_cost_(std::move(unified_cost)),
  local_parameter_version_(local_parameter_version),
  risk_configuration_(std::move(risk_configuration)),
  relation_risks_(std::move(relation_risks))
{
}

JointSnapshotBuildResult build_joint_decision_snapshot(
  const JointSnapshotBuildRequest & request, FastCorridorWorkspace & workspace)
{
  if (!request.maps || !request.batch || request.joint_snapshot_id == 0U ||
    request.candidate_pool_snapshot_id == 0U || request.local_parameter_version == 0U ||
    request.max_candidates == 0U || !nonblank(request.required_source_revision))
  {
    return {JointSnapshotBuildStatus::INVALID_ARGUMENT, nullptr,
      "joint snapshot ids, inputs, source revision, and max_candidates must be valid"};
  }
  if (!std::isfinite(request.risk_configuration.corridor_half_width) ||
    request.risk_configuration.corridor_half_width < 0.0 ||
    request.risk_configuration.occupied_threshold < 0 ||
    request.risk_configuration.occupied_threshold > 100)
  {
    return {JointSnapshotBuildStatus::INVALID_ARGUMENT, nullptr,
      "joint risk corridor width or occupied threshold is invalid"};
  }
  if (request.max_candidate_map_time_delta_ns &&
    *request.max_candidate_map_time_delta_ns < 0)
  {
    return {JointSnapshotBuildStatus::INVALID_ARGUMENT, nullptr,
      "candidate-map time delta limit must be non-negative when configured"};
  }
  try {
    validate_risk_weights(request.risk_configuration.weights);
  } catch (const std::exception & error) {
    return {JointSnapshotBuildStatus::INVALID_ARGUMENT, nullptr, error.what()};
  }
  if (request.batch->metadata.source_revision != request.required_source_revision) {
    return {JointSnapshotBuildStatus::SOURCE_REVISION_CONFLICT, nullptr,
      "adapted batch source revision differs from the required runtime revision"};
  }
  if (request.batch->metadata.processing_mode == CandidateProcessingMode::ESCAPE) {
    return {JointSnapshotBuildStatus::ESCAPE_MODE_REJECTED, nullptr,
      "escape batches remain outside the normal B2.2.1 candidate pool"};
  }
  if (request.maps->occupancy->metadata.frame_id != request.batch->robot_pose.frame_id ||
    request.maps->cost->metadata.frame_id != request.batch->robot_pose.frame_id)
  {
    return {JointSnapshotBuildStatus::MAP_ASSOCIATION_CONFLICT, nullptr,
      "candidate frame conflicts with one or both frozen map frames"};
  }
  if (request.map_evidence.claimed_status != SourceAssociationStatus::VERIFIED &&
    request.map_evidence.claimed_status != SourceAssociationStatus::NOT_VERIFIED &&
    request.map_evidence.claimed_status != SourceAssociationStatus::MISMATCH)
  {
    return {JointSnapshotBuildStatus::INVALID_ARGUMENT, nullptr,
      "map association claim contains an invalid status value"};
  }
  if (const auto conflict = association_conflict(request.map_evidence, *request.maps)) {
    return {JointSnapshotBuildStatus::MAP_ASSOCIATION_CONFLICT, nullptr, *conflict};
  }
  const std::int64_t occupancy_delta = std::max(
    absolute_delta(
      request.batch->header_timestamp_ns, request.maps->occupancy->metadata.stamp_ns),
    absolute_delta(
      request.batch->robot_pose.timestamp_ns, request.maps->occupancy->metadata.stamp_ns));
  const std::int64_t cost_delta = std::max(
    absolute_delta(request.batch->header_timestamp_ns, request.maps->cost->metadata.stamp_ns),
    absolute_delta(request.batch->robot_pose.timestamp_ns, request.maps->cost->metadata.stamp_ns));
  const std::int64_t maximum_time_delta = std::max(occupancy_delta, cost_delta);
  if (request.max_candidate_map_time_delta_ns &&
    maximum_time_delta > *request.max_candidate_map_time_delta_ns)
  {
    return {JointSnapshotBuildStatus::TEMPORAL_MISMATCH, nullptr,
      "candidate batch/robot pose and frozen map timestamps exceed the configured limit"};
  }
  if (request.map_evidence.claimed_status == SourceAssociationStatus::VERIFIED) {
    return {JointSnapshotBuildStatus::STRICT_MAP_ASSOCIATION_VERIFICATION_UNAVAILABLE, nullptr,
      "caller-supplied matching versions and text cannot prove candidate/map content provenance; "
      "no trusted strict-association verifier is installed"};
  }

  MapSnapshotAssociation association;
  association.status = SourceAssociationStatus::NOT_VERIFIED;
  association.map_snapshot_id = request.maps->snapshot_id;
  association.occupancy_content_version = request.maps->occupancy->content_version;
  association.cost_content_version = request.maps->cost->content_version;
  association.epoch = request.maps->epoch;
  association.frame_id = request.batch->robot_pose.frame_id;
  association.verification_evidence =
    "candidate trust verified; map content-level provenance NOT_VERIFIED";

  CandidatePoolBuildRequest pool_request;
  pool_request.candidate_pool_snapshot_id = request.candidate_pool_snapshot_id;
  pool_request.map_geometry = request.maps->occupancy->grid->geometry();
  pool_request.map_frame_id = request.maps->occupancy->metadata.frame_id;
  pool_request.robot_pose = request.batch->robot_pose;
  pool_request.batch_metadata = request.batch->metadata;
  pool_request.candidates = request.batch->candidates;
  pool_request.max_candidates = request.max_candidates;
  pool_request.unified_cost = request.unified_cost;
  pool_request.candidate_gain_exponent = request.candidate_gain_exponent;
  pool_request.reserve_largest_frontier = request.reserve_largest_frontier;
  pool_request.parameter_version = request.local_parameter_version;
  pool_request.map_association = association;
  const CandidatePoolBuildResult pool_result = build_candidate_pool_snapshot(pool_request);
  if (pool_result.status != CandidatePoolBuildStatus::VALID &&
    pool_result.status != CandidatePoolBuildStatus::EMPTY)
  {
    return {JointSnapshotBuildStatus::CANDIDATE_POOL_REJECTED, nullptr,
      std::string("candidate pool rejected: ") + to_string(pool_result.status) + ": " +
      pool_result.reason};
  }

  std::vector<JointRelationRisk> relation_risks;
  relation_risks.reserve(pool_result.snapshot->relations().size());
  for (const DirectedAccessRelation & relation : pool_result.snapshot->relations()) {
    RiskFeatureResult features;
    try {
      features = compute_corridor_risk(
        *request.maps->occupancy->grid, *request.maps->cost->grid,
        relation.source_position, relation.target_position,
        request.risk_configuration.corridor_half_width,
        request.risk_configuration.occupied_threshold,
        request.risk_configuration.weights, workspace);
    } catch (const std::exception & error) {
      return {JointSnapshotBuildStatus::INVALID_ARGUMENT, nullptr,
        std::string("risk computation rejected the frozen relation: ") + error.what()};
    }
    const JointRelationRiskStatus status = relation_status(features.status, association.status);
    const std::optional<double> decision_score =
      status == JointRelationRiskStatus::VALID ? features.risk_score : std::nullopt;
    relation_risks.push_back({relation, std::move(features), status, decision_score});
  }

  auto snapshot = std::shared_ptr<const JointDecisionSnapshot>(new JointDecisionSnapshot(
      request.joint_snapshot_id, request.maps, request.batch, pool_result.snapshot,
      association, maximum_time_delta, request.unified_cost,
      request.local_parameter_version, request.risk_configuration, std::move(relation_risks)));
  if (pool_result.status == CandidatePoolBuildStatus::EMPTY) {
    return {JointSnapshotBuildStatus::EMPTY, std::move(snapshot),
      "joint snapshot is immutable and valid but has an empty candidate pool"};
  }
  if (association.status == SourceAssociationStatus::NOT_VERIFIED) {
    return {JointSnapshotBuildStatus::VALID_MAP_ASSOCIATION_NOT_VERIFIED,
      std::move(snapshot),
      "candidate source is trusted, but strict map content provenance is not verified"};
  }
  return {JointSnapshotBuildStatus::VALID, std::move(snapshot),
    "candidate source and exact frozen map contents are verified"};
}

JointSnapshotCurrencyResult check_joint_snapshot_currency(
  const JointDecisionSnapshot & snapshot, const MapSnapshotStore & map_store,
  const CandidateBatchMetadata & current_batch, std::uint64_t current_local_parameter_version)
{
  switch (map_store.currency(*snapshot.maps())) {
    case SnapshotCurrencyStatus::CURRENT: break;
    case SnapshotCurrencyStatus::EPOCH_CHANGED:
      return {JointSnapshotCurrencyStatus::MAP_EPOCH_CHANGED, "map epoch changed"};
    case SnapshotCurrencyStatus::OCCUPANCY_CONTENT_CHANGED:
      return {JointSnapshotCurrencyStatus::OCCUPANCY_CONTENT_CHANGED,
        "occupancy content version changed"};
    case SnapshotCurrencyStatus::COST_CONTENT_CHANGED:
      return {JointSnapshotCurrencyStatus::COST_CONTENT_CHANGED,
        "cost content version changed"};
    case SnapshotCurrencyStatus::OCCUPANCY_UNAVAILABLE:
    case SnapshotCurrencyStatus::COST_UNAVAILABLE:
      return {JointSnapshotCurrencyStatus::MAP_STREAM_UNAVAILABLE,
        "one current-epoch map stream is unavailable"};
  }
  const CandidateBatchMetadata & frozen = snapshot.batch()->metadata;
  if (current_batch.session_id != frozen.session_id) {
    return {JointSnapshotCurrencyStatus::CANDIDATE_SESSION_CHANGED,
      "candidate session changed"};
  }
  if (current_batch.batch_id != frozen.batch_id) {
    return {JointSnapshotCurrencyStatus::CANDIDATE_BATCH_CHANGED,
      "candidate batch changed"};
  }
  if (current_batch.source_revision != frozen.source_revision ||
    !version_equal(current_batch.source_version, frozen.source_version))
  {
    return {JointSnapshotCurrencyStatus::CANDIDATE_SOURCE_VERSION_CHANGED,
      "candidate source revision or generation changed"};
  }
  if (current_batch.parameter_fingerprint != frozen.parameter_fingerprint) {
    return {JointSnapshotCurrencyStatus::EXPLORER_PARAMETERS_CHANGED,
      "explorer parameter fingerprint changed"};
  }
  if (current_local_parameter_version != snapshot.local_parameter_version()) {
    return {JointSnapshotCurrencyStatus::LOCAL_PARAMETERS_CHANGED,
      "local unified-cost/risk parameter version changed"};
  }
  return {JointSnapshotCurrencyStatus::CURRENT,
    "map contents, candidate batch, and parameter versions are current"};
}

const char * to_string(JointSnapshotBuildStatus status) noexcept
{
  switch (status) {
    case JointSnapshotBuildStatus::VALID: return "VALID";
    case JointSnapshotBuildStatus::VALID_MAP_ASSOCIATION_NOT_VERIFIED:
      return "VALID_MAP_ASSOCIATION_NOT_VERIFIED";
    case JointSnapshotBuildStatus::EMPTY: return "EMPTY";
    case JointSnapshotBuildStatus::ESCAPE_MODE_REJECTED: return "ESCAPE_MODE_REJECTED";
    case JointSnapshotBuildStatus::MAP_ASSOCIATION_CONFLICT:
      return "MAP_ASSOCIATION_CONFLICT";
    case JointSnapshotBuildStatus::STRICT_MAP_ASSOCIATION_VERIFICATION_UNAVAILABLE:
      return "STRICT_MAP_ASSOCIATION_VERIFICATION_UNAVAILABLE";
    case JointSnapshotBuildStatus::TEMPORAL_MISMATCH: return "TEMPORAL_MISMATCH";
    case JointSnapshotBuildStatus::SOURCE_REVISION_CONFLICT:
      return "SOURCE_REVISION_CONFLICT";
    case JointSnapshotBuildStatus::CANDIDATE_POOL_REJECTED:
      return "CANDIDATE_POOL_REJECTED";
    case JointSnapshotBuildStatus::INVALID_ARGUMENT: return "INVALID_ARGUMENT";
  }
  return "UNKNOWN";
}

const char * to_string(JointRelationRiskStatus status) noexcept
{
  switch (status) {
    case JointRelationRiskStatus::VALID: return "VALID";
    case JointRelationRiskStatus::MAP_ASSOCIATION_NOT_VERIFIED:
      return "MAP_ASSOCIATION_NOT_VERIFIED";
    case JointRelationRiskStatus::TRUNCATED: return "TRUNCATED";
    case JointRelationRiskStatus::EMPTY_CORRIDOR: return "EMPTY_CORRIDOR";
    case JointRelationRiskStatus::NO_VALID_COST: return "NO_VALID_COST";
  }
  return "UNKNOWN";
}

const char * to_string(JointSnapshotCurrencyStatus status) noexcept
{
  switch (status) {
    case JointSnapshotCurrencyStatus::CURRENT: return "CURRENT";
    case JointSnapshotCurrencyStatus::MAP_EPOCH_CHANGED: return "MAP_EPOCH_CHANGED";
    case JointSnapshotCurrencyStatus::OCCUPANCY_CONTENT_CHANGED:
      return "OCCUPANCY_CONTENT_CHANGED";
    case JointSnapshotCurrencyStatus::COST_CONTENT_CHANGED: return "COST_CONTENT_CHANGED";
    case JointSnapshotCurrencyStatus::MAP_STREAM_UNAVAILABLE: return "MAP_STREAM_UNAVAILABLE";
    case JointSnapshotCurrencyStatus::CANDIDATE_SESSION_CHANGED:
      return "CANDIDATE_SESSION_CHANGED";
    case JointSnapshotCurrencyStatus::CANDIDATE_BATCH_CHANGED:
      return "CANDIDATE_BATCH_CHANGED";
    case JointSnapshotCurrencyStatus::CANDIDATE_SOURCE_VERSION_CHANGED:
      return "CANDIDATE_SOURCE_VERSION_CHANGED";
    case JointSnapshotCurrencyStatus::EXPLORER_PARAMETERS_CHANGED:
      return "EXPLORER_PARAMETERS_CHANGED";
    case JointSnapshotCurrencyStatus::LOCAL_PARAMETERS_CHANGED:
      return "LOCAL_PARAMETERS_CHANGED";
  }
  return "UNKNOWN";
}

}  // namespace tag_ch2::ros_adapter
