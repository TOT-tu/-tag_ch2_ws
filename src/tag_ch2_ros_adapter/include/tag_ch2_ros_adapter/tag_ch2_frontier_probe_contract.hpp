#pragma once

#include "tag_ch2_path_refinement/tag_ch2_candidate_contract.hpp"

#include <frontier_exploration_ros2/frontier_types.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace tag_ch2::ros_adapter
{

// Observer-only result. It is deliberately separate from CandidatePoolSnapshot:
// debug_analyzer output has not passed the main explorer's runtime suppression filter.
struct ObserverCandidateDiagnostic
{
  std::size_t source_index{};
  CandidateInput contract_input;
  PositionValidationStatus goal_validation{PositionValidationStatus::MISSING};
  PositionValidationStatus center_validation{PositionValidationStatus::NON_FINITE};
  RepresentativePositionSource position_source{
    RepresentativePositionSource::INVALID_POSITION};
  NavigationFeasibilityStatus navigation_status{
    NavigationFeasibilityStatus::INVALID_POSITION};
  std::optional<Point2d> representative_position;
  std::optional<double> observer_only_unified_cost;
};

struct ObserverBatchDiagnostic
{
  std::vector<ObserverCandidateDiagnostic> candidates;
  CandidatePoolBuildStatus formal_pool_status{CandidatePoolBuildStatus::INVALID_ARGUMENT};
  std::string formal_pool_reason;
};

// Converts the original FrontierCandidate fields without inventing source IDs or
// generation values. The formal pool request always carries NOT_VERIFIED suppression,
// so its expected result is SUPPRESSION_NOT_VERIFIED.
ObserverBatchDiagnostic diagnose_observer_candidates(
  const std::vector<frontier_exploration_ros2::FrontierCandidate> & candidates,
  const GridGeometry & map_geometry,
  const std::string & map_frame_id,
  const FrozenRobotPoseInput & robot_pose,
  const UnifiedCostConfig & unified_cost,
  std::size_t max_candidates,
  std::uint64_t observation_id,
  std::uint64_t parameter_version,
  std::int64_t observation_timestamp_ns);

}  // namespace tag_ch2::ros_adapter
