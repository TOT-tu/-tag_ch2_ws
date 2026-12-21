#pragma once

#include "tag_ch2_ros_adapter/tag_ch2_frontier_batch_adapter.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_map_snapshot.hpp"
#include "tag_ch2_path_refinement/tag_ch2_risk_features.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace tag_ch2::ros_adapter
{

struct StrictMapAssociationEvidence
{
  // These caller-supplied fields can expose contradictions, but cannot prove
  // that explorer candidate state came from these exact map contents.
  SourceAssociationStatus claimed_status{SourceAssociationStatus::NOT_VERIFIED};
  std::optional<std::uint64_t> map_snapshot_id;
  std::optional<std::uint64_t> epoch;
  std::optional<std::uint64_t> occupancy_content_version;
  std::optional<std::uint64_t> cost_content_version;
  std::string evidence;
};

struct JointRiskConfiguration
{
  double corridor_half_width{};
  int occupied_threshold{65};
  RiskWeights weights;
};

enum class JointRelationRiskStatus
{
  VALID,
  MAP_ASSOCIATION_NOT_VERIFIED,
  TRUNCATED,
  EMPTY_CORRIDOR,
  NO_VALID_COST
};

struct JointRelationRisk
{
  const DirectedAccessRelation relation;
  const RiskFeatureResult features;
  const JointRelationRiskStatus status;
  // Present only when both the feature result and strict content association
  // are valid. A provisional raw score remains in features for diagnostics.
  const std::optional<double> decision_risk_score;
};

struct JointSnapshotBuildRequest;
struct JointSnapshotBuildResult;

enum class JointSnapshotBuildStatus
{
  VALID,
  VALID_MAP_ASSOCIATION_NOT_VERIFIED,
  EMPTY,
  ESCAPE_MODE_REJECTED,
  MAP_ASSOCIATION_CONFLICT,
  STRICT_MAP_ASSOCIATION_VERIFICATION_UNAVAILABLE,
  TEMPORAL_MISMATCH,
  SOURCE_REVISION_CONFLICT,
  CANDIDATE_POOL_REJECTED,
  INVALID_ARGUMENT
};

class JointDecisionSnapshot
{
public:
  std::uint64_t snapshot_id() const noexcept {return snapshot_id_;}
  const std::shared_ptr<const MapSnapshot> & maps() const noexcept {return maps_;}
  const std::shared_ptr<const AdaptedFrontierBatch> & batch() const noexcept {return batch_;}
  const std::shared_ptr<const CandidatePoolSnapshot> & candidate_pool() const noexcept
  {
    return candidate_pool_;
  }
  const MapSnapshotAssociation & map_association() const noexcept {return map_association_;}
  std::int64_t maximum_candidate_map_time_delta_ns() const noexcept
  {
    return maximum_candidate_map_time_delta_ns_;
  }
  const UnifiedCostConfig & unified_cost() const noexcept {return unified_cost_;}
  std::uint64_t local_parameter_version() const noexcept {return local_parameter_version_;}
  const JointRiskConfiguration & risk_configuration() const noexcept {return risk_configuration_;}
  const std::vector<JointRelationRisk> & relation_risks() const noexcept
  {
    return relation_risks_;
  }

private:
  friend struct JointSnapshotBuildResult;
  friend JointSnapshotBuildResult build_joint_decision_snapshot(
    const JointSnapshotBuildRequest & request,
    FastCorridorWorkspace & workspace);

  JointDecisionSnapshot(
    std::uint64_t snapshot_id,
    std::shared_ptr<const MapSnapshot> maps,
    std::shared_ptr<const AdaptedFrontierBatch> batch,
    std::shared_ptr<const CandidatePoolSnapshot> candidate_pool,
    MapSnapshotAssociation map_association,
    std::int64_t maximum_candidate_map_time_delta_ns,
    UnifiedCostConfig unified_cost,
    std::uint64_t local_parameter_version,
    JointRiskConfiguration risk_configuration,
    std::vector<JointRelationRisk> relation_risks);

  const std::uint64_t snapshot_id_;
  const std::shared_ptr<const MapSnapshot> maps_;
  const std::shared_ptr<const AdaptedFrontierBatch> batch_;
  const std::shared_ptr<const CandidatePoolSnapshot> candidate_pool_;
  const MapSnapshotAssociation map_association_;
  const std::int64_t maximum_candidate_map_time_delta_ns_;
  const UnifiedCostConfig unified_cost_;
  const std::uint64_t local_parameter_version_;
  const JointRiskConfiguration risk_configuration_;
  const std::vector<JointRelationRisk> relation_risks_;
};

struct JointSnapshotBuildRequest
{
  std::uint64_t joint_snapshot_id{};
  std::uint64_t candidate_pool_snapshot_id{};
  std::shared_ptr<const MapSnapshot> maps;
  std::shared_ptr<const AdaptedFrontierBatch> batch;
  std::string required_source_revision;
  std::size_t max_candidates{};
  UnifiedCostConfig unified_cost;
  double candidate_gain_exponent{0.0};
  std::uint64_t local_parameter_version{};
  JointRiskConfiguration risk_configuration;
  StrictMapAssociationEvidence map_evidence;
  std::optional<std::int64_t> max_candidate_map_time_delta_ns{2000000000LL};
  bool reserve_largest_frontier{false};
};

struct JointSnapshotBuildResult
{
  JointSnapshotBuildStatus status{JointSnapshotBuildStatus::INVALID_ARGUMENT};
  std::shared_ptr<const JointDecisionSnapshot> snapshot;
  std::string reason;
};

JointSnapshotBuildResult build_joint_decision_snapshot(
  const JointSnapshotBuildRequest & request,
  FastCorridorWorkspace & workspace);

enum class JointSnapshotCurrencyStatus
{
  CURRENT,
  MAP_EPOCH_CHANGED,
  OCCUPANCY_CONTENT_CHANGED,
  COST_CONTENT_CHANGED,
  MAP_STREAM_UNAVAILABLE,
  CANDIDATE_SESSION_CHANGED,
  CANDIDATE_BATCH_CHANGED,
  CANDIDATE_SOURCE_VERSION_CHANGED,
  EXPLORER_PARAMETERS_CHANGED,
  LOCAL_PARAMETERS_CHANGED
};

struct JointSnapshotCurrencyResult
{
  JointSnapshotCurrencyStatus status{JointSnapshotCurrencyStatus::CURRENT};
  std::string reason;
};

JointSnapshotCurrencyResult check_joint_snapshot_currency(
  const JointDecisionSnapshot & snapshot,
  const MapSnapshotStore & map_store,
  const CandidateBatchMetadata & current_batch,
  std::uint64_t current_local_parameter_version);

const char * to_string(JointSnapshotBuildStatus status) noexcept;
const char * to_string(JointRelationRiskStatus status) noexcept;
const char * to_string(JointSnapshotCurrencyStatus status) noexcept;

}  // namespace tag_ch2::ros_adapter
