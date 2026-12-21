#pragma once

#include "tag_ch2_path_refinement/tag_ch2_cost_model.hpp"
#include "tag_ch2_path_refinement/tag_ch2_grid_geometry.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace tag_ch2
{

enum class CandidateSourceKind
{
  SYNTHETIC,
  FRONTIER_EXPLORER,
  OTHER
};

enum class CandidateProcessingMode
{
  NORMAL,
  ESCAPE
};

enum class SuppressionFilterStatus
{
  CONFIRMED_FILTERED,
  NOT_VERIFIED
};

enum class PositionValidationStatus
{
  VALID,
  MISSING,
  NON_FINITE,
  FRAME_UNSPECIFIED,
  FRAME_MISMATCH,
  OUTSIDE_MAP
};

enum class RepresentativePositionSource
{
  GOAL_POINT,
  CENTER_FALLBACK,
  INVALID_POSITION
};

enum class NavigationFeasibilityStatus
{
  POSITION_VALID_PATH_NOT_VERIFIED,
  INVALID_POSITION
};

enum class CandidateRejectionReason
{
  NONE,
  INVALID_POSITION,
  INVALID_CENTROID,
  INVALID_INFORMATION_GAIN,
  INVALID_SOURCE_ID,
  NON_FINITE_HEURISTIC_COST
};

enum class SourceAssociationStatus
{
  VERIFIED,
  NOT_VERIFIED,
  MISMATCH
};

enum class CandidateIdentityStatus
{
  NO_CANDIDATES,
  ALL_SOURCE_IDS_UNIQUE,
  SOURCE_ID_MISSING,
  SOURCE_ID_DUPLICATED
};

enum class CandidateSourceConsistencyStatus
{
  PRESENT_AND_CONSISTENT,
  VERSION_METADATA_MISSING
};

enum class PlanningHeadingPolicyStatus
{
  NOT_DETERMINED
};

enum class CandidatePoolBuildStatus
{
  VALID,
  EMPTY,
  ESCAPE_MODE_REJECTED,
  SUPPRESSION_NOT_VERIFIED,
  INCONSISTENT_SOURCE_METADATA,
  INVALID_ARGUMENT,
  SOURCE_ASSOCIATION_MISMATCH,
  STRICT_MAP_ASSOCIATION_VERIFICATION_UNAVAILABLE
};

struct CandidateSourceVersionMetadata
{
  std::optional<std::uint64_t> candidate_set_version;
  std::optional<std::uint64_t> map_generation;
  std::optional<std::uint64_t> decision_map_generation;
  std::optional<std::uint64_t> costmap_generation;
  std::optional<std::uint64_t> local_costmap_generation;
  std::optional<std::int64_t> source_timestamp_ns;
};

struct CandidateBatchMetadata
{
  CandidateSourceKind source_kind{CandidateSourceKind::SYNTHETIC};
  std::string source_label;
  std::uint32_t schema_version{};
  std::string source_revision;
  std::string source_kind_label;
  std::string session_id;
  std::uint64_t batch_id{};
  std::uint8_t source_event_type{};
  std::uint8_t source_outcome{};
  std::uint64_t parameter_fingerprint{};
  CandidateProcessingMode processing_mode{CandidateProcessingMode::NORMAL};
  SuppressionFilterStatus suppression_status{SuppressionFilterStatus::NOT_VERIFIED};
  CandidateSourceVersionMetadata source_version;
};

struct CandidateInput
{
  std::size_t source_index{};
  std::optional<std::size_t> pre_suppression_source_index;
  std::optional<std::string> source_id;
  Point2d centroid;
  Point2d center_point;
  std::optional<Point2d> goal_point;
  std::int64_t frontier_size{};
  std::string source_frame_id;
  CandidateSourceKind source_kind{CandidateSourceKind::SYNTHETIC};
  CandidateProcessingMode processing_mode{CandidateProcessingMode::NORMAL};
  SuppressionFilterStatus suppression_status{SuppressionFilterStatus::NOT_VERIFIED};
  CandidateSourceVersionMetadata source_version;
};

struct FrozenRobotPoseInput
{
  Point2d position;
  double yaw{};
  std::string frame_id;
  std::int64_t timestamp_ns{};
  std::string pose_source;
  std::optional<std::uint64_t> pose_version;
};

struct FrozenRobotPose
{
  Point2d position;
  double yaw{};
  std::string frame_id;
  std::int64_t timestamp_ns{};
  std::string pose_source;
  std::optional<std::uint64_t> pose_version;
};

struct MapSnapshotAssociation
{
  SourceAssociationStatus status{SourceAssociationStatus::NOT_VERIFIED};
  std::optional<std::uint64_t> map_snapshot_id;
  std::optional<std::uint64_t> occupancy_content_version;
  std::optional<std::uint64_t> cost_content_version;
  std::optional<std::uint64_t> epoch;
  std::string frame_id;
  std::string verification_evidence;
};

struct NormalizedCandidate
{
  CandidateInput source;
  Point2d representative_position;
  RepresentativePositionSource position_source{RepresentativePositionSource::INVALID_POSITION};
  PositionValidationStatus goal_validation{PositionValidationStatus::MISSING};
  PositionValidationStatus center_validation{PositionValidationStatus::NON_FINITE};
  NavigationFeasibilityStatus navigation_status{NavigationFeasibilityStatus::INVALID_POSITION};
  std::size_t pre_sort_position{};
  std::size_t sorted_position{};
  double robot_distance{};
  double heuristic_start_cost{};
  double prefilter_score{};
  std::size_t prefilter_rank{};
  bool admitted_to_pool{false};
  std::optional<std::size_t> pooled_candidate_id;
};

struct RejectedCandidate
{
  CandidateInput source;
  PositionValidationStatus goal_validation{PositionValidationStatus::MISSING};
  PositionValidationStatus center_validation{PositionValidationStatus::NON_FINITE};
  CandidateRejectionReason reason{CandidateRejectionReason::NONE};
  std::string detail;
};

struct CandidatePoolEntry
{
  std::size_t candidate_id{};
  NormalizedCandidate candidate;
};

struct RelationCandidateTrace
{
  std::size_t candidate_id{};
  std::size_t source_index{};
  std::optional<std::string> source_id;
};

struct DirectedAccessRelation
{
  // Access-node identifiers are snapshot-local v_0..v_m, not upstream source_id values.
  std::size_t source_node_id{};
  std::size_t target_node_id{};
  Point2d source_position;
  Point2d target_position;
  std::uint64_t candidate_pool_snapshot_id{};
  MapSnapshotAssociation map_association;
  std::uint64_t parameter_version{};
  std::optional<RelationCandidateTrace> source_candidate;
  RelationCandidateTrace target_candidate;
};

struct CandidatePoolBuildRequest
{
  std::uint64_t candidate_pool_snapshot_id{};
  GridGeometry map_geometry;
  std::string map_frame_id;
  FrozenRobotPoseInput robot_pose;
  CandidateBatchMetadata batch_metadata;
  std::vector<CandidateInput> candidates;
  std::size_t max_candidates{};
  UnifiedCostConfig unified_cost;
  double candidate_gain_exponent{0.0};
  std::uint64_t parameter_version{};
  MapSnapshotAssociation map_association;
  bool reserve_largest_frontier{false};
};

class CandidatePoolSnapshot;

struct CandidatePoolBuildResult
{
  CandidatePoolBuildStatus status{CandidatePoolBuildStatus::INVALID_ARGUMENT};
  std::shared_ptr<const CandidatePoolSnapshot> snapshot;
  std::string reason;
};

class CandidatePoolSnapshot
{
public:
  std::uint64_t snapshot_id() const noexcept {return snapshot_id_;}
  const GridGeometry & map_geometry() const noexcept {return map_geometry_;}
  const std::string & map_frame_id() const noexcept {return map_frame_id_;}
  const FrozenRobotPose & robot_pose() const noexcept {return robot_pose_;}
  const CandidateBatchMetadata & batch_metadata() const noexcept {return batch_metadata_;}
  const std::vector<NormalizedCandidate> & normalized_candidates() const noexcept
  {
    return normalized_candidates_;
  }
  const std::vector<RejectedCandidate> & rejected_candidates() const noexcept
  {
    return rejected_candidates_;
  }
  const std::vector<CandidatePoolEntry> & candidates() const noexcept {return candidates_;}
  const std::vector<DirectedAccessRelation> & relations() const noexcept {return relations_;}
  std::size_t max_candidates() const noexcept {return max_candidates_;}
  const UnifiedCostConfig & unified_cost() const noexcept {return unified_cost_;}
  double candidate_gain_exponent() const noexcept {return candidate_gain_exponent_;}
  std::uint64_t parameter_version() const noexcept {return parameter_version_;}
  const MapSnapshotAssociation & map_association() const noexcept {return map_association_;}
  CandidateIdentityStatus identity_status() const noexcept {return identity_status_;}
  CandidateSourceConsistencyStatus source_consistency_status() const noexcept
  {
    return source_consistency_status_;
  }
  PlanningHeadingPolicyStatus heading_policy_status() const noexcept
  {
    return heading_policy_status_;
  }

private:
  friend CandidatePoolBuildResult build_candidate_pool_snapshot(
    const CandidatePoolBuildRequest & request);

  CandidatePoolSnapshot(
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
    CandidateSourceConsistencyStatus source_consistency_status);

  const std::uint64_t snapshot_id_;
  const GridGeometry map_geometry_;
  const std::string map_frame_id_;
  const FrozenRobotPose robot_pose_;
  const CandidateBatchMetadata batch_metadata_;
  const std::vector<NormalizedCandidate> normalized_candidates_;
  const std::vector<RejectedCandidate> rejected_candidates_;
  const std::vector<CandidatePoolEntry> candidates_;
  const std::vector<DirectedAccessRelation> relations_;
  const std::size_t max_candidates_;
  const UnifiedCostConfig unified_cost_;
  const double candidate_gain_exponent_;
  const std::uint64_t parameter_version_;
  const MapSnapshotAssociation map_association_;
  const CandidateIdentityStatus identity_status_;
  const CandidateSourceConsistencyStatus source_consistency_status_;
  const PlanningHeadingPolicyStatus heading_policy_status_{
    PlanningHeadingPolicyStatus::NOT_DETERMINED};
};

CandidatePoolBuildResult build_candidate_pool_snapshot(
  const CandidatePoolBuildRequest & request);

const char * to_string(CandidatePoolBuildStatus status) noexcept;
const char * to_string(PositionValidationStatus status) noexcept;
const char * to_string(CandidateRejectionReason reason) noexcept;
const char * to_string(SourceAssociationStatus status) noexcept;

}  // namespace tag_ch2
