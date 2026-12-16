#pragma once

#include "tag_ch2_ros_adapter/tag_ch2_frontier_batch_adapter.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_joint_snapshot.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_map_snapshot.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_query_lifecycle.hpp"

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace tag_ch2::ros_adapter
{

struct PlannerConfigurationIdentity
{
  std::string action_name;
  std::string planner_id;
  bool use_start{};
  std::string relevant_configuration_identity;
  std::string configuration_source;
  std::uint64_t configuration_version{};
};

struct FrozenDecisionIdentity
{
  std::uint64_t run_id{};
  std::uint64_t decision_id{};
  std::uint64_t freeze_id{};
  std::uint64_t joint_snapshot_id{};
  std::uint64_t candidate_pool_snapshot_id{};
  std::uint64_t map_snapshot_id{};
  std::uint64_t map_epoch{};
  std::uint64_t occupancy_content_version{};
  std::uint64_t cost_content_version{};
  std::string candidate_session_id;
  std::uint64_t candidate_batch_id{};
  std::string source_revision;
  std::uint64_t explorer_parameter_fingerprint{};
  std::uint64_t local_parameter_version{};
  std::size_t source_node_id{};
  std::size_t target_node_id{};
  Point2d start;
  Point2d goal;
  std::string frame_id;
  PlannerConfigurationIdentity planner;
};

enum class FullCurrencyStatus {CURRENT, STALE, INDETERMINATE};

struct CurrencyGeometryObservation
{
  std::string frame_id;
  std::size_t width{};
  std::size_t height{};
  double resolution{};
  double origin_x{};
  double origin_y{};
  double yaw{};
};

struct FullCurrencyObservation
{
  FullCurrencyStatus status{FullCurrencyStatus::INDETERMINATE};
  bool occupancy_changed{};
  bool raw_cost_changed{};
  bool epoch_changed{};
  bool frame_incompatible{};
  bool geometry_incompatible{};
  bool candidate_changed{};
  bool endpoints_changed{};
  bool explorer_params_changed{};
  bool local_params_changed{};
  bool planner_config_changed{};
  bool age_expired{};
  bool result_invalid{};
  bool source_missing{};
  bool fence_changed{};
  std::uint64_t before_epoch{};
  std::uint64_t after_epoch{};
  std::uint64_t frozen_epoch{};
  std::uint64_t frozen_occupancy_content{};
  std::uint64_t current_occupancy_content{};
  std::uint64_t frozen_cost_content{};
  std::uint64_t current_cost_content{};
  std::uint64_t before_occupancy_receive{};
  std::uint64_t after_occupancy_receive{};
  std::uint64_t before_occupancy_content{};
  std::uint64_t after_occupancy_content{};
  std::uint64_t before_cost_receive{};
  std::uint64_t after_cost_receive{};
  std::uint64_t before_cost_content{};
  std::uint64_t after_cost_content{};
  std::uint64_t before_candidate_receive{};
  std::uint64_t after_candidate_receive{};
  std::optional<CurrencyGeometryObservation> frozen_occupancy_geometry;
  std::optional<CurrencyGeometryObservation> current_occupancy_geometry;
  std::optional<CurrencyGeometryObservation> frozen_cost_geometry;
  std::optional<CurrencyGeometryObservation> current_cost_geometry;
  // Exact immutable records used by this currency observation. Diagnostic
  // consumers may retain these references but must not re-read MapSnapshotStore.
  std::shared_ptr<const CostRecord> frozen_cost_record;
  std::shared_ptr<const CostRecord> current_cost_record;
  std::vector<std::string> reasons;
};

FullCurrencyObservation observe_full_currency(
  const JointDecisionSnapshot & snapshot,
  const MapStoreObservation & before_maps,
  const MapStoreObservation & after_maps,
  const FrontierBatchObservation & before_candidates,
  const FrontierBatchObservation & after_candidates,
  std::uint64_t current_local_parameter_version,
  const PlannerConfigurationIdentity & frozen_planner,
  const PlannerConfigurationIdentity & current_planner);

FullCurrencyObservation observe_full_currency(
  const JointDecisionSnapshot & snapshot,
  const MapSnapshotStore & map_store,
  const FrontierBatchStore & candidate_store,
  std::uint64_t current_local_parameter_version,
  const PlannerConfigurationIdentity & frozen_planner,
  const PlannerConfigurationIdentity & current_planner);

bool lightweight_raw_only_eligible(const FullCurrencyObservation & observation) noexcept;

// A content-only map/costmap update may support a rolling Planner estimate
// when all identity, geometry, endpoint, parameter and source contracts remain
// intact. This is never strict single-snapshot certification.
bool rolling_planner_matrix_eligible(const FullCurrencyObservation & observation) noexcept;

// V5 FULL_PLANCOST rolling decision qualification.  Content changes in the
// occupancy grid or Costmap are allowed as non-certified planner estimates;
// source identity, map structure, endpoints, parameters, and result validity
// remain mandatory.
bool full_plancost_rolling_content_eligible(
  const FullCurrencyObservation & observation) noexcept;

enum class RiskAdmission {UNAVAILABLE, ONLINE_ADMISSIBLE, STRICT_VERIFIED, LIGHTWEIGHT_FROZEN_RISK};

struct RiskAdmissionConfig
{
  std::chrono::steady_clock::duration max_age{std::chrono::milliseconds(500)};
  bool lightweight_raw_cost_currency_enabled{false};
  bool rolling_planner_matrix_enabled{false};
};

struct RiskAdmissionResult
{
  RiskAdmission admission{RiskAdmission::UNAVAILABLE};
  std::optional<double> online_risk_score;
  FrozenDecisionIdentity source_identity;
  std::chrono::steady_clock::duration occupancy_age{};
  std::chrono::steady_clock::duration costmap_age{};
  bool occupancy_changed{};
  std::vector<std::string> reasons;
};

RiskAdmissionResult admit_risk(
  const JointDecisionSnapshot & snapshot,
  const JointRelationRisk & relation,
  const FrozenDecisionIdentity & identity,
  const FullCurrencyObservation & observation,
  std::chrono::steady_clock::time_point use_time,
  RiskAdmissionConfig config = {});

struct PlannerObservation
{
  FrozenDecisionIdentity source_identity;
  PlannerQueryIdentity query_identity;
  PlannerQueryStatus original_status{PlannerQueryStatus::INVALID_REQUEST};
  PlannerExecutionStatus action_status{PlannerExecutionStatus::PLANNER_FAILURE};
  std::int32_t nav2_error_code{};
  std::optional<double> diagnostic_refined_cost;
  std::optional<double> path_length;
  std::optional<Point2d> path_start;
  std::optional<Point2d> path_goal;
  std::string path_frame_id;
  std::chrono::steady_clock::time_point submitted_at{};
  std::chrono::steady_clock::time_point completed_at{};
  std::chrono::steady_clock::time_point used_at{};
  FullCurrencyObservation at_submit;
  FullCurrencyObservation at_complete;
  FullCurrencyObservation at_use;
  PlannerConfigurationIdentity planner;
  CleanupStatus cleanup{CleanupStatus::NOT_REQUIRED};
  bool action_cleanup_confirmed{};
  bool valid_path{};
  bool identity_compatible{};
  bool evidence_bound{};
  bool query_identity_complete{};
  std::vector<std::string> evidence_reasons;
};

enum class CostAdmission {B3_CURRENT, ONLINE_ESTIMATE, DIAGNOSTIC_ONLY, NO_RESULT, LIGHTWEIGHT_NONCERTIFIED_ESTIMATE};

struct CostAdmissionConfig
{
  std::chrono::steady_clock::duration max_age{std::chrono::milliseconds(500)};
  std::optional<std::chrono::steady_clock::time_point> decision_deadline;
  bool lightweight_raw_cost_currency_enabled{false};
  bool rolling_planner_matrix_enabled{false};
  bool full_plancost_rolling_decision_enabled{false};
};

struct CostAdmissionResult
{
  CostAdmission admission{CostAdmission::NO_RESULT};
  std::optional<double> online_usable_cost;
  FrozenDecisionIdentity source_identity;
  std::chrono::steady_clock::duration cost_age{};
  std::vector<std::string> reasons;
};

CostAdmissionResult admit_cost(
  const PlannerObservation & observation,
  CostAdmissionConfig config = {});

PlannerObservation build_planner_observation(
  const PlannerQueryRequest & request,
  const PlannerExecutionResult & execution,
  const CurrencyGatedPlannerResult & gated,
  std::chrono::steady_clock::time_point submitted_at,
  std::chrono::steady_clock::time_point completed_at,
  std::chrono::steady_clock::time_point used_at,
  const FrozenDecisionIdentity & source_identity,
  const PlannerConfigurationIdentity & planner,
  const FullCurrencyObservation & at_submit,
  const FullCurrencyObservation & at_complete,
  const FullCurrencyObservation & at_use,
  CleanupStatus cleanup,
  bool action_cleanup_confirmed);

bool same_frozen_identity(const FrozenDecisionIdentity &, const FrozenDecisionIdentity &) noexcept;
std::string frozen_identity_json(const FrozenDecisionIdentity &);
std::string full_currency_status_string(FullCurrencyStatus) noexcept;
std::string risk_admission_string(RiskAdmission) noexcept;
std::string cost_admission_string(CostAdmission) noexcept;

}  // namespace tag_ch2::ros_adapter
