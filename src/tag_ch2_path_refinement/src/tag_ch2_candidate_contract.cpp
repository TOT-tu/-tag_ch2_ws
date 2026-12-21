#include "tag_ch2_path_refinement/tag_ch2_candidate_contract.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <set>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace tag_ch2
{

namespace
{

bool nonblank(const std::string & value)
{
  return !value.empty() && value.find_first_not_of(" \t\r\n") != std::string::npos;
}

bool finite_point(const Point2d & point)
{
  return std::isfinite(point.x) && std::isfinite(point.y);
}

bool valid_endpoint_policy(EndpointPolicy policy)
{
  return policy == EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED ||
         policy == EndpointPolicy::PLANNER_TOLERANCE_AWARE;
}

bool valid_source_kind(CandidateSourceKind kind)
{
  return kind == CandidateSourceKind::SYNTHETIC ||
         kind == CandidateSourceKind::FRONTIER_EXPLORER ||
         kind == CandidateSourceKind::OTHER;
}

bool valid_processing_mode(CandidateProcessingMode mode)
{
  return mode == CandidateProcessingMode::NORMAL || mode == CandidateProcessingMode::ESCAPE;
}

bool valid_suppression_status(SuppressionFilterStatus status)
{
  return status == SuppressionFilterStatus::CONFIRMED_FILTERED ||
         status == SuppressionFilterStatus::NOT_VERIFIED;
}

bool valid_association_status(SourceAssociationStatus status)
{
  return status == SourceAssociationStatus::VERIFIED ||
         status == SourceAssociationStatus::NOT_VERIFIED ||
         status == SourceAssociationStatus::MISMATCH;
}

bool version_metadata_complete(const CandidateSourceVersionMetadata & version)
{
  return version.candidate_set_version && version.map_generation &&
         version.decision_map_generation && version.costmap_generation &&
         version.local_costmap_generation && version.source_timestamp_ns;
}

template<typename T>
bool optional_values_conflict(const std::optional<T> & lhs, const std::optional<T> & rhs)
{
  return lhs && rhs && *lhs != *rhs;
}

bool versions_conflict(
  const CandidateSourceVersionMetadata & lhs,
  const CandidateSourceVersionMetadata & rhs)
{
  return optional_values_conflict(lhs.candidate_set_version, rhs.candidate_set_version) ||
         optional_values_conflict(lhs.map_generation, rhs.map_generation) ||
         optional_values_conflict(lhs.decision_map_generation, rhs.decision_map_generation) ||
         optional_values_conflict(lhs.costmap_generation, rhs.costmap_generation) ||
         optional_values_conflict(lhs.local_costmap_generation, rhs.local_costmap_generation) ||
         optional_values_conflict(lhs.source_timestamp_ns, rhs.source_timestamp_ns);
}

template<typename T>
void merge_known_optional(std::optional<T> & aggregate, const std::optional<T> & value)
{
  if (!aggregate && value) {aggregate = value;}
}

void merge_known_versions(
  CandidateSourceVersionMetadata & aggregate,
  const CandidateSourceVersionMetadata & value)
{
  merge_known_optional(aggregate.candidate_set_version, value.candidate_set_version);
  merge_known_optional(aggregate.map_generation, value.map_generation);
  merge_known_optional(aggregate.decision_map_generation, value.decision_map_generation);
  merge_known_optional(aggregate.costmap_generation, value.costmap_generation);
  merge_known_optional(aggregate.local_costmap_generation, value.local_costmap_generation);
  merge_known_optional(aggregate.source_timestamp_ns, value.source_timestamp_ns);
}

std::optional<std::string> validate_request(const CandidatePoolBuildRequest & request)
{
  try {
    validate_grid_geometry(request.map_geometry);
  } catch (const std::exception & error) {
    return std::string("invalid map geometry: ") + error.what();
  }
  if (request.candidate_pool_snapshot_id == 0U) {
    return "candidate_pool_snapshot_id must be non-zero";
  }
  if (request.parameter_version == 0U) {
    return "parameter_version must be non-zero";
  }
  if (request.max_candidates == 0U) {
    return "max_candidates must be positive";
  }
  if (!nonblank(request.map_frame_id)) {
    return "map_frame_id must not be blank";
  }
  if (!valid_source_kind(request.batch_metadata.source_kind) ||
    !valid_processing_mode(request.batch_metadata.processing_mode) ||
    !valid_suppression_status(request.batch_metadata.suppression_status))
  {
    return "candidate batch contains an invalid enum value";
  }

  const UnifiedCostConfig & config = request.unified_cost;
  std::string cost_reason;
  if (!validate_unified_cost_config(config, false, &cost_reason)) {return cost_reason;}
  if (!valid_endpoint_policy(config.endpoint_policy)) {
    return "unified-cost endpoint_policy is invalid";
  }
  if (!std::isfinite(request.candidate_gain_exponent) || request.candidate_gain_exponent < 0.0) {
    return "candidate_gain_exponent must be finite and non-negative";
  }

  if (!finite_point(request.robot_pose.position) || !std::isfinite(request.robot_pose.yaw)) {
    return "robot pose coordinates and yaw must be finite";
  }
  if (!nonblank(request.robot_pose.frame_id) ||
    request.robot_pose.frame_id != request.map_frame_id)
  {
    return "robot pose frame must be nonblank and match the map frame";
  }
  if (request.robot_pose.timestamp_ns < 0 || !nonblank(request.robot_pose.pose_source)) {
    return "robot pose timestamp and source are invalid";
  }
  try {
    if (continuous_corridor_status(
        request.map_geometry, request.robot_pose.position,
        request.robot_pose.position, 0.0) != CorridorStatus::VALID)
    {
      return "robot pose is outside the map geometry";
    }
  } catch (const std::exception & error) {
    return std::string("robot pose geometry check failed: ") + error.what();
  }

  const MapSnapshotAssociation & association = request.map_association;
  if (!valid_association_status(association.status)) {
    return "map association contains an invalid status value";
  }
  if (!association.frame_id.empty() && !nonblank(association.frame_id)) {
    return "map association frame_id must not be whitespace";
  }
  if (association.status == SourceAssociationStatus::VERIFIED) {
    if (!association.map_snapshot_id || !association.occupancy_content_version ||
      !association.cost_content_version || !association.epoch ||
      association.frame_id != request.map_frame_id ||
      !nonblank(association.verification_evidence))
    {
      return "VERIFIED map association requires all versions, matching frame, and evidence";
    }
  } else if (association.status == SourceAssociationStatus::MISMATCH &&
    !nonblank(association.verification_evidence))
  {
    return "MISMATCH map association requires an evidence description";
  }

  if (!nonblank(request.batch_metadata.source_label)) {
    return "candidate batch source_label must not be blank";
  }
  if (request.batch_metadata.source_version.source_timestamp_ns &&
    *request.batch_metadata.source_version.source_timestamp_ns < 0)
  {
    return "candidate batch timestamp must be non-negative";
  }

  if (request.max_candidates > std::numeric_limits<std::size_t>::max() /
    request.max_candidates)
  {
    return "max_candidates squared overflows size_t";
  }
  return std::nullopt;
}

PositionValidationStatus validate_position(
  const std::optional<Point2d> & point,
  const std::string & source_frame,
  const CandidatePoolBuildRequest & request)
{
  if (!point) {
    return PositionValidationStatus::MISSING;
  }
  if (!nonblank(source_frame)) {
    return PositionValidationStatus::FRAME_UNSPECIFIED;
  }
  if (source_frame != request.map_frame_id) {
    return PositionValidationStatus::FRAME_MISMATCH;
  }
  if (!finite_point(*point)) {
    return PositionValidationStatus::NON_FINITE;
  }
  try {
    return continuous_corridor_status(request.map_geometry, *point, *point, 0.0) ==
           CorridorStatus::VALID ?
           PositionValidationStatus::VALID : PositionValidationStatus::OUTSIDE_MAP;
  } catch (const std::exception &) {
    return PositionValidationStatus::OUTSIDE_MAP;
  }
}

bool normalized_less(const NormalizedCandidate & lhs, const NormalizedCandidate & rhs)
{
  if (lhs.heuristic_start_cost != rhs.heuristic_start_cost) {
    return lhs.heuristic_start_cost < rhs.heuristic_start_cost;
  }
  if (lhs.source.source_id.has_value() != rhs.source.source_id.has_value()) {
    return lhs.source.source_id.has_value();
  }
  if (lhs.source.source_id && *lhs.source.source_id != *rhs.source.source_id) {
    return *lhs.source.source_id < *rhs.source.source_id;
  }
  const auto lhs_geometry = std::tie(
    lhs.representative_position.x, lhs.representative_position.y,
    lhs.source.centroid.x, lhs.source.centroid.y,
    lhs.source.frontier_size, lhs.position_source,
    lhs.goal_validation, lhs.center_validation);
  const auto rhs_geometry = std::tie(
    rhs.representative_position.x, rhs.representative_position.y,
    rhs.source.centroid.x, rhs.source.centroid.y,
    rhs.source.frontier_size, rhs.position_source,
    rhs.goal_validation, rhs.center_validation);
  if (lhs_geometry != rhs_geometry) {
    return lhs_geometry < rhs_geometry;
  }
  if (lhs.source.source_kind != rhs.source.source_kind) {
    return static_cast<int>(lhs.source.source_kind) < static_cast<int>(rhs.source.source_kind);
  }
  return lhs.source.source_index < rhs.source.source_index;
}

bool prefilter_less(const NormalizedCandidate & lhs, const NormalizedCandidate & rhs)
{
  if (lhs.prefilter_score != rhs.prefilter_score) {
    return lhs.prefilter_score < rhs.prefilter_score;
  }
  return normalized_less(lhs, rhs);
}

CandidateIdentityStatus identity_status(const std::vector<NormalizedCandidate> & candidates)
{
  if (candidates.empty()) {
    return CandidateIdentityStatus::NO_CANDIDATES;
  }
  std::set<std::string> ids;
  bool missing = false;
  for (const NormalizedCandidate & normalized : candidates) {
    const CandidateInput & candidate = normalized.source;
    if (!candidate.source_id) {
      missing = true;
      continue;
    }
    if (!ids.insert(*candidate.source_id).second) {
      return CandidateIdentityStatus::SOURCE_ID_DUPLICATED;
    }
  }
  return missing ? CandidateIdentityStatus::SOURCE_ID_MISSING :
         CandidateIdentityStatus::ALL_SOURCE_IDS_UNIQUE;
}

RelationCandidateTrace trace(const CandidatePoolEntry & entry)
{
  return {entry.candidate_id, entry.candidate.source.source_index,
    entry.candidate.source.source_id};
}

std::vector<DirectedAccessRelation> build_relations(
  const CandidatePoolBuildRequest & request,
  const FrozenRobotPose & robot,
  const std::vector<CandidatePoolEntry> & candidates)
{
  const std::size_t count = candidates.size();
  if (count > 0U && count > std::numeric_limits<std::size_t>::max() / count) {
    throw std::overflow_error("candidate relation count overflows size_t");
  }
  std::vector<DirectedAccessRelation> result;
  result.reserve(count * count);

  for (const CandidatePoolEntry & target : candidates) {
    result.push_back({
      0U,
      target.candidate_id,
      robot.position,
      target.candidate.representative_position,
      request.candidate_pool_snapshot_id,
      request.map_association,
      request.parameter_version,
      std::nullopt,
      trace(target)});
  }
  for (const CandidatePoolEntry & source : candidates) {
    for (const CandidatePoolEntry & target : candidates) {
      if (source.candidate_id == target.candidate_id) {
        continue;
      }
      result.push_back({
        source.candidate_id,
        target.candidate_id,
        source.candidate.representative_position,
        target.candidate.representative_position,
        request.candidate_pool_snapshot_id,
        request.map_association,
        request.parameter_version,
        trace(source),
        trace(target)});
    }
  }
  return result;
}

}  // namespace

CandidatePoolSnapshot::CandidatePoolSnapshot(
  std::uint64_t snapshot_id,
  GridGeometry map_geometry,
  std::string map_frame_id,
  FrozenRobotPose robot_pose,
  CandidateBatchMetadata batch_metadata,
  std::vector<NormalizedCandidate> normalized_candidates,
  std::vector<RejectedCandidate> rejected_candidates,
  std::vector<CandidatePoolEntry> candidates,
  std::vector<DirectedAccessRelation> relations,
  std::size_t max_candidates,
  UnifiedCostConfig unified_cost,
  double candidate_gain_exponent,
  std::uint64_t parameter_version,
  MapSnapshotAssociation map_association,
  CandidateIdentityStatus identity_status,
  CandidateSourceConsistencyStatus source_consistency_status)
: snapshot_id_(snapshot_id),
  map_geometry_(std::move(map_geometry)),
  map_frame_id_(std::move(map_frame_id)),
  robot_pose_(std::move(robot_pose)),
  batch_metadata_(std::move(batch_metadata)),
  normalized_candidates_(std::move(normalized_candidates)),
  rejected_candidates_(std::move(rejected_candidates)),
  candidates_(std::move(candidates)),
  relations_(std::move(relations)),
  max_candidates_(max_candidates),
  unified_cost_(std::move(unified_cost)),
  candidate_gain_exponent_(candidate_gain_exponent),
  parameter_version_(parameter_version),
  map_association_(std::move(map_association)),
  identity_status_(identity_status),
  source_consistency_status_(source_consistency_status)
{
}

CandidatePoolBuildResult build_candidate_pool_snapshot(
  const CandidatePoolBuildRequest & request)
{
  if (const auto invalid = validate_request(request)) {
    return {CandidatePoolBuildStatus::INVALID_ARGUMENT, nullptr, *invalid};
  }
  if (request.batch_metadata.processing_mode == CandidateProcessingMode::ESCAPE) {
    return {CandidatePoolBuildStatus::ESCAPE_MODE_REJECTED, nullptr,
      "escape-mode batches are not part of the normal candidate pool"};
  }
  if (request.batch_metadata.suppression_status !=
    SuppressionFilterStatus::CONFIRMED_FILTERED)
  {
    return {CandidatePoolBuildStatus::SUPPRESSION_NOT_VERIFIED, nullptr,
      "normal candidate input must have confirmed suppression filtering"};
  }
  std::set<std::size_t> source_indices;
  bool source_version_missing = !version_metadata_complete(request.batch_metadata.source_version);
  CandidateSourceVersionMetadata known_candidate_versions;
  bool candidate_version_seen = false;
  for (std::size_t input_position = 0U; input_position < request.candidates.size();
    ++input_position)
  {
    const CandidateInput & candidate = request.candidates[input_position];
    if (!valid_source_kind(candidate.source_kind) ||
      !valid_processing_mode(candidate.processing_mode) ||
      !valid_suppression_status(candidate.suppression_status))
    {
      return {CandidatePoolBuildStatus::INCONSISTENT_SOURCE_METADATA, nullptr,
        "candidate contains an invalid enum value"};
    }
    if (candidate.source_kind != request.batch_metadata.source_kind ||
      candidate.processing_mode != request.batch_metadata.processing_mode ||
      candidate.suppression_status != request.batch_metadata.suppression_status)
    {
      return {CandidatePoolBuildStatus::INCONSISTENT_SOURCE_METADATA, nullptr,
        "candidate metadata does not match the batch metadata"};
    }
    if (!source_indices.insert(candidate.source_index).second) {
      return {CandidatePoolBuildStatus::INCONSISTENT_SOURCE_METADATA, nullptr,
        "source_index values must be unique within the input list"};
    }
    if (candidate.source_version.source_timestamp_ns &&
      *candidate.source_version.source_timestamp_ns < 0)
    {
      return {CandidatePoolBuildStatus::INCONSISTENT_SOURCE_METADATA, nullptr,
        "candidate source timestamp must be non-negative"};
    }
    if (versions_conflict(candidate.source_version, request.batch_metadata.source_version)) {
      return {CandidatePoolBuildStatus::INCONSISTENT_SOURCE_METADATA, nullptr,
        "candidate source version conflicts with the batch source version"};
    }
    if (candidate_version_seen &&
      versions_conflict(candidate.source_version, known_candidate_versions))
    {
      return {CandidatePoolBuildStatus::INCONSISTENT_SOURCE_METADATA, nullptr,
        "candidate source versions conflict with each other"};
    }
    merge_known_versions(known_candidate_versions, candidate.source_version);
    candidate_version_seen = true;
    source_version_missing = source_version_missing ||
      !version_metadata_complete(candidate.source_version);
  }
  if (request.map_association.status == SourceAssociationStatus::VERIFIED) {
    return {CandidatePoolBuildStatus::STRICT_MAP_ASSOCIATION_VERIFICATION_UNAVAILABLE, nullptr,
      "caller-supplied versions and text cannot prove candidate/map content provenance; "
      "no trusted strict-association verifier is installed"};
  }

  const FrozenRobotPose robot{
    request.robot_pose.position,
    request.robot_pose.yaw,
    request.robot_pose.frame_id,
    request.robot_pose.timestamp_ns,
    request.robot_pose.pose_source,
    request.robot_pose.pose_version};

  std::vector<NormalizedCandidate> normalized;
  std::vector<RejectedCandidate> rejected;
  normalized.reserve(request.candidates.size());
  rejected.reserve(request.candidates.size());

  for (std::size_t input_position = 0U; input_position < request.candidates.size();
    ++input_position)
  {
    const CandidateInput & candidate = request.candidates[input_position];
    const PositionValidationStatus goal_status = validate_position(
      candidate.goal_point, candidate.source_frame_id, request);
    const PositionValidationStatus center_status = validate_position(
      std::optional<Point2d>{candidate.center_point}, candidate.source_frame_id, request);

    CandidateRejectionReason rejection = CandidateRejectionReason::NONE;
    std::string detail;
    if (candidate.source_id && !nonblank(*candidate.source_id)) {
      rejection = CandidateRejectionReason::INVALID_SOURCE_ID;
      detail = "source_id is present but blank";
    } else if (!finite_point(candidate.centroid)) {
      rejection = CandidateRejectionReason::INVALID_CENTROID;
      detail = "centroid coordinates must be finite";
    } else if (candidate.frontier_size <= 0) {
      rejection = CandidateRejectionReason::INVALID_INFORMATION_GAIN;
      detail = "frontier_size must be positive";
    }

    Point2d representative{};
    RepresentativePositionSource position_source =
      RepresentativePositionSource::INVALID_POSITION;
    if (rejection == CandidateRejectionReason::NONE) {
      if (goal_status == PositionValidationStatus::VALID) {
        representative = *candidate.goal_point;
        position_source = RepresentativePositionSource::GOAL_POINT;
      } else if (center_status == PositionValidationStatus::VALID) {
        representative = candidate.center_point;
        position_source = RepresentativePositionSource::CENTER_FALLBACK;
      } else {
        rejection = CandidateRejectionReason::INVALID_POSITION;
        detail = "neither goal_point nor center_point is a valid map endpoint";
      }
    }

    if (rejection != CandidateRejectionReason::NONE) {
      rejected.push_back({candidate, goal_status, center_status, rejection, detail});
      continue;
    }

    const double distance = euclidean_distance(robot.position, representative);
    const double cost = transform_path_length(
      distance, static_cast<double>(candidate.frontier_size), request.unified_cost);
    double prefilter_score = cost;
    bool prefilter_score_valid = std::isfinite(cost);
    if (request.candidate_gain_exponent != 0.0) {
      const double gain_denom = std::pow(
        static_cast<double>(candidate.frontier_size), request.candidate_gain_exponent);
      if (!std::isfinite(gain_denom) || gain_denom <= 0.0) {
        prefilter_score_valid = false;
      } else {
        prefilter_score = distance / gain_denom;
        // Reject silent underflow to zero when distance > 0 (e.g. huge finite exponent).
        prefilter_score_valid = std::isfinite(prefilter_score) &&
          (distance == 0.0 || prefilter_score > 0.0);
      }
    }
    if (!std::isfinite(distance) || !std::isfinite(cost) || !prefilter_score_valid) {
      rejected.push_back({candidate, goal_status, center_status,
        CandidateRejectionReason::NON_FINITE_HEURISTIC_COST,
        "unified heuristic start cost or prefilter score is not representable"});
      continue;
    }

    normalized.push_back({
      candidate,
      representative,
      position_source,
      goal_status,
      center_status,
      NavigationFeasibilityStatus::POSITION_VALID_PATH_NOT_VERIFIED,
      input_position,
      0U,
      distance,
      cost,
      prefilter_score,
      0U,
      false,
      std::nullopt});
  }

  // Step 1: Canonical deterministic order (unchanged from baseline).
  std::sort(normalized.begin(), normalized.end(), normalized_less);
  for (std::size_t index = 0U; index < normalized.size(); ++index) {
    normalized[index].sorted_position = index;
  }

  // Step 2: Pre-filtering score ranking and admission selection.
  // Only changes the admitted member set when N > max_candidates; when N <= max_candidates,
  // all valid candidates are admitted and receive identical deterministic pooled IDs.
  const std::size_t selected_count = std::min(request.max_candidates, normalized.size());
  std::vector<std::size_t> prefilter_order(normalized.size());
  for (std::size_t i = 0U; i < normalized.size(); ++i) {
    prefilter_order[i] = i;
  }
  std::sort(
    prefilter_order.begin(), prefilter_order.end(),
    [&normalized](std::size_t a, std::size_t b) {
      return prefilter_less(normalized[a], normalized[b]);
    });
  if (request.reserve_largest_frontier && selected_count >= 2U) {
    // Preserve canonical pool IDs. Equal sizes prefer the nearer representative.
    std::stable_sort(prefilter_order.begin(), prefilter_order.end(),
      [&](auto a, auto b) {return normalized[a].robot_distance < normalized[b].robot_distance;});
    auto largest = std::max_element(prefilter_order.begin(), prefilter_order.end(),
      [&](auto a, auto b) {
        return normalized[a].source.frontier_size < normalized[b].source.frontier_size;
      });
    if (largest != prefilter_order.begin()) {
      std::rotate(prefilter_order.begin() + 1, largest, largest + 1);
    }
  }
  for (std::size_t rank = 0U; rank < prefilter_order.size(); ++rank) {
    auto & entry = normalized[prefilter_order[rank]];
    entry.prefilter_rank = rank + 1U;
    entry.admitted_to_pool = (rank < selected_count);
  }

  // Step 3: Assign 1-based pooled_candidate_id in original deterministic normalized_less order.
  std::vector<CandidatePoolEntry> pool;
  pool.reserve(selected_count);
  for (std::size_t index = 0U; index < normalized.size(); ++index) {
    if (!normalized[index].admitted_to_pool) {
      continue;
    }
    const std::size_t pool_id = pool.size() + 1U;
    normalized[index].pooled_candidate_id = pool_id;
    pool.push_back({pool_id, normalized[index]});
  }

  std::vector<DirectedAccessRelation> relations;
  try {
    relations = build_relations(request, robot, pool);
  } catch (const std::exception & error) {
    return {CandidatePoolBuildStatus::INVALID_ARGUMENT, nullptr, error.what()};
  }

  auto snapshot = std::shared_ptr<const CandidatePoolSnapshot>(
    new CandidatePoolSnapshot(
      request.candidate_pool_snapshot_id,
      request.map_geometry,
      request.map_frame_id,
      robot,
      request.batch_metadata,
      normalized,
      rejected,
      pool,
      relations,
      request.max_candidates,
      request.unified_cost,
      request.candidate_gain_exponent,
      request.parameter_version,
      request.map_association,
      identity_status(normalized),
      source_version_missing ? CandidateSourceConsistencyStatus::VERSION_METADATA_MISSING :
      CandidateSourceConsistencyStatus::PRESENT_AND_CONSISTENT));

  if (request.map_association.status == SourceAssociationStatus::MISMATCH) {
    return {CandidatePoolBuildStatus::SOURCE_ASSOCIATION_MISMATCH, snapshot,
      "candidate source and B2.1 map snapshot association is mismatched"};
  }
  return {pool.empty() ? CandidatePoolBuildStatus::EMPTY : CandidatePoolBuildStatus::VALID,
    snapshot, pool.empty() ? "candidate pool is valid but empty" : "candidate pool is valid"};
}

const char * to_string(CandidatePoolBuildStatus status) noexcept
{
  switch (status) {
    case CandidatePoolBuildStatus::VALID: return "VALID";
    case CandidatePoolBuildStatus::EMPTY: return "EMPTY";
    case CandidatePoolBuildStatus::ESCAPE_MODE_REJECTED: return "ESCAPE_MODE_REJECTED";
    case CandidatePoolBuildStatus::SUPPRESSION_NOT_VERIFIED: return "SUPPRESSION_NOT_VERIFIED";
    case CandidatePoolBuildStatus::INCONSISTENT_SOURCE_METADATA:
      return "INCONSISTENT_SOURCE_METADATA";
    case CandidatePoolBuildStatus::INVALID_ARGUMENT: return "INVALID_ARGUMENT";
    case CandidatePoolBuildStatus::SOURCE_ASSOCIATION_MISMATCH:
      return "SOURCE_ASSOCIATION_MISMATCH";
    case CandidatePoolBuildStatus::STRICT_MAP_ASSOCIATION_VERIFICATION_UNAVAILABLE:
      return "STRICT_MAP_ASSOCIATION_VERIFICATION_UNAVAILABLE";
  }
  return "UNKNOWN";
}

const char * to_string(PositionValidationStatus status) noexcept
{
  switch (status) {
    case PositionValidationStatus::VALID: return "VALID";
    case PositionValidationStatus::MISSING: return "MISSING";
    case PositionValidationStatus::NON_FINITE: return "NON_FINITE";
    case PositionValidationStatus::FRAME_UNSPECIFIED: return "FRAME_UNSPECIFIED";
    case PositionValidationStatus::FRAME_MISMATCH: return "FRAME_MISMATCH";
    case PositionValidationStatus::OUTSIDE_MAP: return "OUTSIDE_MAP";
  }
  return "UNKNOWN";
}

const char * to_string(CandidateRejectionReason reason) noexcept
{
  switch (reason) {
    case CandidateRejectionReason::NONE: return "NONE";
    case CandidateRejectionReason::INVALID_POSITION: return "INVALID_POSITION";
    case CandidateRejectionReason::INVALID_CENTROID: return "INVALID_CENTROID";
    case CandidateRejectionReason::INVALID_INFORMATION_GAIN:
      return "INVALID_INFORMATION_GAIN";
    case CandidateRejectionReason::INVALID_SOURCE_ID: return "INVALID_SOURCE_ID";
    case CandidateRejectionReason::NON_FINITE_HEURISTIC_COST:
      return "NON_FINITE_HEURISTIC_COST";
  }
  return "UNKNOWN";
}

const char * to_string(SourceAssociationStatus status) noexcept
{
  switch (status) {
    case SourceAssociationStatus::VERIFIED: return "VERIFIED";
    case SourceAssociationStatus::NOT_VERIFIED: return "NOT_VERIFIED";
    case SourceAssociationStatus::MISMATCH: return "MISMATCH";
  }
  return "UNKNOWN";
}

}  // namespace tag_ch2
