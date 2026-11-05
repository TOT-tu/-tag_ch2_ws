#include "tag_ch2_ros_adapter/tag_ch2_frontier_probe_contract.hpp"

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

bool finite_point(const Point2d & point)
{
  return std::isfinite(point.x) && std::isfinite(point.y);
}

PositionValidationStatus validate_observer_position(
  const std::optional<Point2d> & point,
  const std::string & source_frame,
  const GridGeometry & geometry,
  const std::string & map_frame)
{
  if (!point) {
    return PositionValidationStatus::MISSING;
  }
  if (!nonblank(source_frame)) {
    return PositionValidationStatus::FRAME_UNSPECIFIED;
  }
  if (source_frame != map_frame) {
    return PositionValidationStatus::FRAME_MISMATCH;
  }
  if (!finite_point(*point)) {
    return PositionValidationStatus::NON_FINITE;
  }
  try {
    return continuous_corridor_status(geometry, *point, *point, 0.0) ==
           CorridorStatus::VALID ?
           PositionValidationStatus::VALID : PositionValidationStatus::OUTSIDE_MAP;
  } catch (const std::exception &) {
    return PositionValidationStatus::OUTSIDE_MAP;
  }
}

Point2d point(const std::pair<double, double> & value)
{
  return {value.first, value.second};
}

}  // namespace

ObserverBatchDiagnostic diagnose_observer_candidates(
  const std::vector<frontier_exploration_ros2::FrontierCandidate> & candidates,
  const GridGeometry & map_geometry,
  const std::string & map_frame_id,
  const FrozenRobotPoseInput & robot_pose,
  const UnifiedCostConfig & unified_cost,
  std::size_t max_candidates,
  std::uint64_t observation_id,
  std::uint64_t parameter_version,
  std::int64_t observation_timestamp_ns)
{
  if (observation_timestamp_ns < 0) {
    throw std::invalid_argument("observation timestamp must be non-negative");
  }

  CandidatePoolBuildRequest request;
  request.candidate_pool_snapshot_id = observation_id;
  request.map_geometry = map_geometry;
  request.map_frame_id = map_frame_id;
  request.robot_pose = robot_pose;
  request.batch_metadata.source_kind = CandidateSourceKind::FRONTIER_EXPLORER;
  request.batch_metadata.source_label = "frontier_debug_observer";
  request.batch_metadata.processing_mode = CandidateProcessingMode::NORMAL;
  request.batch_metadata.suppression_status = SuppressionFilterStatus::NOT_VERIFIED;
  request.batch_metadata.source_version.source_timestamp_ns = observation_timestamp_ns;
  request.max_candidates = max_candidates;
  request.unified_cost = unified_cost;
  request.parameter_version = parameter_version;
  request.map_association.status = SourceAssociationStatus::NOT_VERIFIED;
  request.map_association.frame_id = map_frame_id;
  request.map_association.verification_evidence =
    "debug_analyzer candidates are not bound to a B2.1 content-version snapshot";

  ObserverBatchDiagnostic result;
  result.candidates.reserve(candidates.size());
  request.candidates.reserve(candidates.size());

  for (std::size_t index = 0U; index < candidates.size(); ++index) {
    const auto & source = candidates[index];
    CandidateInput input;
    input.source_index = index;
    input.source_id = std::nullopt;
    input.centroid = point(source.centroid);
    input.center_point = point(source.center_point);
    if (source.goal_point) {
      input.goal_point = point(*source.goal_point);
    }
    input.frontier_size = source.size;
    input.source_frame_id = map_frame_id;
    input.source_kind = CandidateSourceKind::FRONTIER_EXPLORER;
    input.processing_mode = CandidateProcessingMode::NORMAL;
    input.suppression_status = SuppressionFilterStatus::NOT_VERIFIED;
    input.source_version.source_timestamp_ns = observation_timestamp_ns;
    request.candidates.push_back(input);

    ObserverCandidateDiagnostic diagnostic;
    diagnostic.source_index = index;
    diagnostic.contract_input = input;
    diagnostic.goal_validation = validate_observer_position(
      input.goal_point, input.source_frame_id, map_geometry, map_frame_id);
    diagnostic.center_validation = validate_observer_position(
      std::optional<Point2d>{input.center_point}, input.source_frame_id,
      map_geometry, map_frame_id);

    if (diagnostic.goal_validation == PositionValidationStatus::VALID) {
      diagnostic.representative_position = input.goal_point;
      diagnostic.position_source = RepresentativePositionSource::GOAL_POINT;
    } else if (diagnostic.center_validation == PositionValidationStatus::VALID) {
      diagnostic.representative_position = input.center_point;
      diagnostic.position_source = RepresentativePositionSource::CENTER_FALLBACK;
    }

    if (diagnostic.representative_position) {
      diagnostic.navigation_status =
        NavigationFeasibilityStatus::POSITION_VALID_PATH_NOT_VERIFIED;
      if (input.frontier_size > 0) {
        const double distance = euclidean_distance(
          robot_pose.position, *diagnostic.representative_position);
        const double cost = transform_path_length(
          distance, static_cast<double>(input.frontier_size), unified_cost);
        if (std::isfinite(cost)) {
          diagnostic.observer_only_unified_cost = cost;
        }
      }
    }
    result.candidates.push_back(std::move(diagnostic));
  }

  const CandidatePoolBuildResult formal = build_candidate_pool_snapshot(request);
  result.formal_pool_status = formal.status;
  result.formal_pool_reason = formal.reason;
  if (formal.status != CandidatePoolBuildStatus::SUPPRESSION_NOT_VERIFIED || formal.snapshot) {
    throw std::logic_error(
            "observer-only candidate batch unexpectedly entered the formal candidate pool");
  }
  return result;
}

}  // namespace tag_ch2::ros_adapter
