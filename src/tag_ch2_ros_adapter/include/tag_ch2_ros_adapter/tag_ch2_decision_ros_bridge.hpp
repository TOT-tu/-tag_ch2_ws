#pragma once

#include "tag_ch2_ros_adapter/tag_ch2_online_admission.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_planner_query_contract.hpp"
#include "tag_ch2_path_refinement/tag_ch2_decision_cycle.hpp"

#include <frontier_exploration_ros2/msg/tag_ch2_decision_request.hpp>
#include <frontier_exploration_ros2/msg/tag_ch2_decision_result.hpp>

#include <algorithm>
#include <chrono>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace tag_ch2::ros_adapter
{

struct RosFrozenDecisionBundle
{
  std::shared_ptr<const JointDecisionSnapshot> joint_snapshot;
  FrozenSourceIdentity source_identity;
  PlannerConfigurationIdentity planner_configuration;
  SteadyTimePoint frozen_at{};
  std::size_t candidate_count{};
  std::size_t configured_horizon{};
  std::size_t effective_horizon{};
  bool strict_map_association_verified{};
  std::vector<std::string> diagnostics;
};

enum class RosDecisionBridgeStatus
{
  VALID,
  EMPTY_CANDIDATE_POOL,
  INVALID_ARGUMENT,
  IDENTITY_MISMATCH,
  FREEZE_REJECTED,
  NO_EXACT_K_SEQUENCE
};

struct RosFrozenDecisionRequest
{
  std::shared_ptr<const JointDecisionSnapshot> joint_snapshot;
  std::uint64_t run_id{};
  std::uint64_t decision_id{};
  std::uint64_t freeze_id{};
  std::size_t planning_horizon{};
  PlannerConfigurationIdentity planner;
  SteadyTimePoint frozen_at{std::chrono::steady_clock::now()};
};

struct RosFrozenDecisionBuildResult
{
  RosDecisionBridgeStatus status{RosDecisionBridgeStatus::INVALID_ARGUMENT};
  std::optional<RosFrozenDecisionBundle> bundle;
  std::string reason;
};

RosFrozenDecisionBuildResult build_ros_frozen_decision_bundle(
  const RosFrozenDecisionRequest & request);

struct RosCurrencyBridgeResult
{
  FullCurrencyObservation full;
  OracleCurrencyObservation decision;
  bool current{};
  bool risk_observation_usable{};
  std::vector<std::string> reasons;
};

RosCurrencyBridgeResult convert_full_currency(const FullCurrencyObservation & observation,
  bool lightweight_raw_cost_currency_enabled = false,
  bool rolling_planner_matrix_enabled = false,
  bool full_plancost_rolling_decision_enabled = false);

bool fresh_input_reentry_eligible(const FullCurrencyObservation & observation) noexcept;

// Baseline fallback may tolerate a raw Costmap content-only change, but never
// an unstable observation or any other identity/input change.
bool baseline_currency_eligible(const FullCurrencyObservation & observation) noexcept;

RosCurrencyBridgeResult observe_ros_decision_currency(
  const RosFrozenDecisionBundle & bundle,
  const MapSnapshotStore & maps,
  const FrontierBatchStore & candidates,
  std::uint64_t current_local_parameter_version,
  const PlannerConfigurationIdentity & current_planner);

struct RosRiskEligibilityDiagnostic
{
  Edge edge;
  RiskEligibility eligibility;
  RiskAdmission admission{RiskAdmission::UNAVAILABLE};
  std::chrono::steady_clock::duration occupancy_age{};
  std::chrono::steady_clock::duration costmap_age{};
  std::vector<std::string> reasons;
};

struct RosRiskEligibilityResult
{
  std::map<Edge, RiskEligibility> eligible;
  std::vector<RosRiskEligibilityDiagnostic> diagnostics;
  std::size_t valid_count{};
  std::size_t unavailable_count{};
};

RosRiskEligibilityResult build_risk_eligibility(
  const RosFrozenDecisionBundle & bundle,
  const FullCurrencyObservation & observation,
  SteadyTimePoint use_time,
  RiskAdmissionConfig config = {});

PlannerQueryBuildResult build_frozen_planner_query(
  const RosFrozenDecisionBundle & bundle,
  const FrozenSourceIdentity & requested_identity,
  const Edge & edge);

struct LowerCostSummary
{
  std::size_t finite_edge_count{};
  double minimum{kInfinity};
  double maximum{};
};

struct BaselinePreviewConfig
{
  std::size_t query_budget{};
  std::size_t dp_budget{};
  double phase1_alpha{};
  std::size_t max_refreezes{};
  SteadyDuration prepare_duration{std::chrono::seconds(30)};
  SteadyDuration cycle_duration{std::chrono::seconds(1)};
};

struct BaselinePreviewResult
{
  RosDecisionBridgeStatus status{RosDecisionBridgeStatus::INVALID_ARGUMENT};
  std::string preview_label{"BASELINE_PREVIEW_ONLY"};
  std::optional<FrozenDecisionContext> frozen;
  std::optional<FirstTargetCompetition> competition;
  std::optional<double> objective;
  LowerCostSummary lower_summary;
  std::chrono::steady_clock::duration freeze_duration{};
  std::chrono::steady_clock::duration dp_duration{};
  std::size_t submitted_q{};
  std::size_t dp_solver_count{};
  std::size_t baseline_dp_count{};
  std::string reason;
};

BaselinePreviewResult solve_baseline_preview(
  const RosFrozenDecisionBundle & bundle,
  const BaselinePreviewConfig & config,
  SteadyTimePoint now = std::chrono::steady_clock::now());

struct ResolvedOnlineCandidate
{
  std::size_t candidate_id{};
  std::size_t source_index{};
  std::size_t request_sequence_index{};
};

template<typename IndexT>
inline std::optional<ResolvedOnlineCandidate> resolve_online_candidate(
  const CandidatePoolSnapshot & pool, std::size_t selected_candidate_id,
  const std::vector<IndexT> & request_source_indices)
{
  const auto entry = std::find_if(pool.candidates().begin(), pool.candidates().end(),
    [selected_candidate_id](const auto & item) {return item.candidate_id == selected_candidate_id;});
  if (entry == pool.candidates().end()) {return std::nullopt;}
  const auto source_index = entry->candidate.source.source_index;
  const auto request_index = std::find(request_source_indices.begin(), request_source_indices.end(), source_index);
  if (request_index == request_source_indices.end()) {return std::nullopt;}
  return ResolvedOnlineCandidate{selected_candidate_id, source_index,
    static_cast<std::size_t>(std::distance(request_source_indices.begin(), request_index))};
}

inline bool decision_result_has_confirmed_no_valid_path(const DecisionResult & result)
{
  if (result.full_plancost_status.has_value()) {
    if (*result.full_plancost_status == FullPlancostDecisionStatus::NO_SAFE_TARGET) {
      return true;
    }
    for (std::size_t i = 0; i < result.selected_sequence.size(); ++i) {
      const auto source = i == 0U ? 0U : result.selected_sequence[i - 1U];
      const auto target = result.selected_sequence[i];
      for (const auto & trace : result.query_trace) {
        if (trace.edge.source == source && trace.edge.target == target && trace.submitted &&
          trace.original_b3_status == OracleB3Status::FAILURE &&
          trace.failure_kind == OracleFailureKind::TRUSTED_EXPLICIT_UNREACHABLE) {return true;}
      }
    }
    return false;
  }
  for (std::size_t i = 0; i < result.selected_sequence.size(); ++i) {
    const auto source = i == 0U ? 0U : result.selected_sequence[i - 1U];
    const auto target = result.selected_sequence[i];
    for (const auto & trace : result.query_trace) {
      if (trace.edge.source == source && trace.edge.target == target && trace.submitted &&
        trace.original_b3_status == OracleB3Status::FAILURE &&
        trace.stop_or_failure_reason.find("NO_VALID_PATH") != std::string::npos) {return true;}
    }
  }
  return false;
}

RollingDecisionValidity to_rolling_decision_validity(
  const FullCurrencyObservation & observation) noexcept;

frontier_exploration_ros2::msg::TagCh2DecisionResult populate_tag_ch2_decision_result_message(
  const frontier_exploration_ros2::msg::TagCh2DecisionRequest & request,
  const std::optional<DecisionResult> & result,
  const std::string & worker_error,
  const std::optional<RosFrozenDecisionBundle> & active_bundle,
  bool oracle_idle,
  bool full_plancost_mode);

const char * to_string(RosDecisionBridgeStatus status) noexcept;

}  // namespace tag_ch2::ros_adapter
