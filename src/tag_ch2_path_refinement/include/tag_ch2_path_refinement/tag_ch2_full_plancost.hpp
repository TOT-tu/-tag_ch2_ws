#pragma once

#include "tag_ch2_path_refinement/tag_ch2_competition.hpp"
#include "tag_ch2_path_refinement/tag_ch2_da_etpp.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace tag_ch2
{

// This module is deliberately independent from the historical Currency,
// Refreeze, B3 and query-selection implementations.  It is the production
// algorithm contract for the V6 FULL_PLANCOST family.
enum class FullPlancostMode
{
  DP,
  DISTANCE_ADVANTAGE,
  DIRECTION,
  DISTANCE_AND_DIRECTION
};

enum class RollingMapChange
{
  NO_CHANGE,
  CONTENT_UPDATED,
  GEOMETRY_REBUILD_REQUIRED,
  FRAME_OR_EPOCH_INVALID,
  SOURCE_INVALID
};

struct RollingMapChangeDetail
{
  bool source_missing{};
  bool source_identity_mismatch{};
  bool frame_mismatch{};
  bool epoch_mismatch{};
  bool occupancy_geometry_changed{};
  bool cost_geometry_changed{};
  bool legacy_geometry_changed{};
  bool occupancy_content_changed{};
  bool cost_content_changed{};
  bool legacy_content_changed{};
  RollingMapChange classification{RollingMapChange::NO_CHANGE};
};

struct RollingGeometry
{
  std::size_t width{};
  std::size_t height{};
  double resolution{};
  double origin_x{};
  double origin_y{};
  double origin_yaw{};
  std::string frame_id;

  bool operator==(const RollingGeometry & other) const noexcept;
  bool operator!=(const RollingGeometry & other) const noexcept {return !(*this == other);}
};

struct RollingDecisionValidity
{
  bool source_present{true};
  bool source_identity_matches{true};
  bool frame_matches{true};
  bool epoch_matches{true};
  bool geometry_matches{true};
  RollingGeometry frozen_geometry;
  RollingGeometry current_geometry;
  std::uint64_t frozen_content_version{};
  std::uint64_t current_content_version{};
  std::optional<RollingGeometry> frozen_occupancy_geometry;
  std::optional<RollingGeometry> current_occupancy_geometry;
  std::optional<RollingGeometry> frozen_cost_geometry;
  std::optional<RollingGeometry> current_cost_geometry;
  std::uint64_t frozen_occupancy_content_version{};
  std::uint64_t current_occupancy_content_version{};
  std::uint64_t frozen_cost_content_version{};
  std::uint64_t current_cost_content_version{};
  bool occupancy_content_changed{};
  bool cost_content_changed{};

  RollingMapChangeDetail classify_detail() const noexcept;
  RollingMapChange classify() const noexcept;
};

struct FullPlancostCandidate
{
  std::size_t source_index{};
  Point2d position;
};

struct FullPlancostInput
{
  std::string session_id;
  std::uint64_t batch_id{};
  std::uint64_t decision_id{};
  std::uint64_t snapshot_id{};
  std::string source_revision;
  std::string frame_id;
  std::uint64_t epoch{};
  RollingGeometry geometry;
  Point2d robot_position;
  double robot_heading_rad{};
  bool robot_heading_valid{};
  std::vector<FullPlancostCandidate> candidates;
};

enum class FullPlancostRelationStatus
{
  PLANNED,
  TRUSTED_UNREACHABLE,
  UNKNOWN
};

struct FullPlancostRelationResult
{
  FullPlancostRelationStatus status{FullPlancostRelationStatus::UNKNOWN};
  std::uint64_t query_id{};
  std::size_t source_node{};
  std::size_t target_node{};
  std::string session_id;
  std::uint64_t batch_id{};
  std::string frame_id;
  std::uint64_t epoch{};
  double path_length_m{kInfinity};
  std::vector<Point2d> path;
  bool action_submitted{true};
  bool submission_uncertain{};
  bool action_terminal_confirmed{};
  bool cleanup_confirmed{};
  bool identity_verified{true};
  bool resource_exhausted{};
  bool structural_invalid{};
  std::optional<Point2d> verified_start;
  std::optional<Point2d> verified_goal;
  std::string reason;
  // Observation only. Never participate in matrix admissibility or scoring.
  std::optional<std::chrono::steady_clock::time_point> submitted_at;
  std::optional<std::chrono::steady_clock::time_point> completed_at;
  std::optional<std::chrono::steady_clock::time_point> used_at;
};

struct FullPlancostConfig
{
  std::size_t planning_horizon{3U};
  double relative_cost_slack{0.10};
  double orientation_weight{0.20};
  bool path_tangent{false};
  bool reverse_guard{false};
  bool da_direction_gate{false};
  FullPlancostMode mode{FullPlancostMode::DISTANCE_AND_DIRECTION};
  std::size_t max_geometry_rebuilds{2U};
  std::size_t max_queries{};
  std::size_t episode_query_limit{};
  std::size_t episode_queries_used_before{};
};

struct FullPlancostHorizonAttempt
{
  std::size_t horizon{};
  bool feasible{};
  double minimum_cost{kInfinity};
  std::vector<double> first_target_costs;
  double dp_duration_ms{};
};

struct FullPlancostFirstTargetSummary
{
  std::size_t first{};
  double fixed_first_cost{kInfinity};
  double direct_distance_m{kInfinity};
  double distance_advantage_m{kInfinity};
  double direction_cos{};
  double combined_score{kInfinity};
  bool in_cost_band{};
  bool feasible_at_solved_horizon{};
};

enum class FullPlancostDecisionStatus
{
  DECISION_SELECTED,
  MAP_REBUILD_REQUIRED,
  PLANNER_TEMPORARY_FAILURE,
  PARTIAL_MATRIX_UNUSABLE,
  NO_SAFE_TARGET,
  SAFETY_BLOCKED,
  RESOURCE_EXHAUSTED
};

struct FullPlancostDecisionResult
{
  FullPlancostDecisionStatus status{FullPlancostDecisionStatus::SAFETY_BLOCKED};
  std::string matrix_status{"NOT_STARTED"};
  std::string reason;
  std::string final_session_id;
  std::uint64_t final_batch_id{};
  std::size_t candidate_count{};
  std::size_t expected_relation_count{};
  std::size_t attempted_query_count{};
  std::size_t submitted_queries{};
  std::size_t actually_submitted_query_count{};
  std::size_t not_submitted_query_count{};
  std::size_t submission_uncertain_query_count{};
  std::size_t discarded_query_count{};
  std::size_t episode_cumulative_query_count{};
  std::size_t planned_queries{};
  std::size_t trusted_unreachable_queries{};
  std::size_t unknown_queries{};
  std::size_t geometry_rebuild_count{};
  std::size_t content_update_count{};
  std::string horizon_policy{"MAX_FEASIBLE_EXACT_K_V1"};
  std::size_t configured_horizon{};
  std::size_t batch_horizon_cap{};
  std::size_t effective_horizon{};
  std::optional<std::size_t> solved_horizon;
  bool horizon_clamped_by_candidate_count{};
  bool horizon_shortened_by_infeasibility{};
  std::string horizon_shortening_reason{"NOT_EVALUATED"};
  std::vector<FullPlancostHorizonAttempt> horizon_attempts;
  std::vector<FullPlancostFirstTargetSummary> solved_layer_first_targets;
  std::size_t dp_solve_calls{};
  double dp_compute_time_ms{};
  bool cleanup_unconfirmed{};
  std::size_t selected_first{};
  std::vector<std::size_t> selected_sequence;
  std::vector<FullPlancostRelationResult> relation_results;
  std::optional<FirstTargetCompetition> competition;
  std::optional<DistanceOrientationEvaluation> first_goal_evaluation;
  std::optional<RollingMapChangeDetail> last_map_change;
};

using FullPlancostQuery = std::function<FullPlancostRelationResult(
  std::size_t source_node, std::size_t target_node, const FullPlancostInput & input)>;
using FullPlancostValidityProbe = std::function<RollingDecisionValidity()>;
using FullPlancostInputRefresh = std::function<std::optional<FullPlancostInput>()>;
using FullPlancostCleanup = std::function<bool()>;
using FullPlancostStopOrDeadline = std::function<bool()>;

FullPlancostDecisionResult run_full_plancost(
  const FullPlancostInput & input,
  const FullPlancostConfig & config,
  const FullPlancostQuery & query,
  const FullPlancostValidityProbe & validity_probe = {},
  const FullPlancostInputRefresh & refresh_input = {},
  const FullPlancostCleanup & cleanup = {},
  const FullPlancostStopOrDeadline & expired_or_cancelled = {});

const char * to_string(FullPlancostMode value) noexcept;
const char * to_string(RollingMapChange value) noexcept;
const char * to_string(FullPlancostRelationStatus value) noexcept;
const char * to_string(FullPlancostDecisionStatus value) noexcept;

}  // namespace tag_ch2
