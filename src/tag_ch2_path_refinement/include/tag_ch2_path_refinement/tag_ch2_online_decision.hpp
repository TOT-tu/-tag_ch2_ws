#pragma once

#include "tag_ch2_path_refinement/tag_ch2_candidate_contract.hpp"
#include "tag_ch2_path_refinement/tag_ch2_competition.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace tag_ch2
{

struct PlannerIdentity
{
  std::string action_name;
  std::string planner_id;
  bool use_start{};
  std::string configuration_identity;
  std::string configuration_source;
  std::uint64_t configuration_version{};
};

struct FrozenSourceIdentity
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
  PlannerIdentity planner;
};

bool same_frozen_source_identity(
  const FrozenSourceIdentity & lhs, const FrozenSourceIdentity & rhs) noexcept;

using SteadyTimePoint = std::chrono::steady_clock::time_point;
using SteadyDuration = std::chrono::steady_clock::duration;

struct DecisionContext
{
  std::uint64_t run_id{};
  std::uint64_t decision_id{};
  std::size_t B_q{};
  std::size_t B_dp{};
  std::size_t submitted_q{};
  std::size_t dp_solver_count{};
  std::size_t baseline_dp_count{};
  std::size_t working_dp_compute_count{};
  std::size_t sensitivity_compute_count{};
  std::size_t first_target_cache_hit_count{};
  std::size_t sensitivity_cache_hit_count{};
  SteadyDuration baseline_dp_compute_duration{};
  SteadyDuration working_dp_compute_duration{};
  SteadyDuration sensitivity_compute_duration{};
  std::size_t phase1_used{};
  std::size_t phase1_limit{};
  std::size_t refreeze_count{};
  std::size_t max_refreezes{};
  double phase1_alpha{};
  SteadyTimePoint prepare_started{};
  SteadyTimePoint prepare_deadline{};
  std::optional<SteadyTimePoint> cycle_deadline;
  SteadyDuration cycle_duration{};
  std::uint64_t current_freeze_id{};
  std::optional<FrozenSourceIdentity> last_frozen_source_identity;
  std::set<std::uint64_t> used_freeze_ids;
};

DecisionContext make_decision_context(
  std::uint64_t run_id,
  std::uint64_t decision_id,
  std::size_t query_budget,
  std::size_t dp_budget,
  double phase1_alpha,
  std::size_t horizon,
  std::size_t max_refreezes,
  SteadyDuration prepare_duration,
  SteadyDuration cycle_duration,
  SteadyTimePoint now = std::chrono::steady_clock::now());

enum class DecisionOperationStatus
{
  ACCEPTED,
  REJECTED,
  BUDGET_EXHAUSTED,
  DEADLINE_EXPIRED,
  INVALID_ARGUMENT,
  HARD_INVALID
};

enum class AdmissionKind
{
  B3_CURRENT,
  ONLINE_ESTIMATE,
  LIGHTWEIGHT_NONCERTIFIED_ESTIMATE,
  DIAGNOSTIC_ONLY,
  NO_RESULT
};

struct EdgeDecisionState
{
  Edge edge;
  std::uint64_t freeze_id{};
  bool attempted{};
  bool admitted{};
  AdmissionKind admission_kind{AdmissionKind::NO_RESULT};
  std::optional<double> online_cost;
  FrozenSourceIdentity cost_source_identity;
  SteadyTimePoint completed_at{};
  SteadyTimePoint last_admission_check_at{};
  std::string rejection_or_revocation_reason;
};

struct FrozenDecisionContext
{
  FrozenSourceIdentity source_identity;
  std::size_t horizon{};
  UnifiedCostConfig unified_cost;
  CostMatrix C_lower;
  CostMatrix C_work;
  std::uint64_t matrix_revision{};
  std::string candidate_mapping_identity;
  std::map<Edge, EdgeDecisionState> edge_states;
  bool hard_invalidated{};
  std::string hard_invalidation_reason;

  FrozenDecisionContext(
    FrozenSourceIdentity identity,
    std::size_t horizon,
    UnifiedCostConfig unified_cost,
    CostMatrix lower_costs,
    std::string candidate_mapping_identity = {});
};

struct FreezeResult
{
  DecisionOperationStatus status{DecisionOperationStatus::INVALID_ARGUMENT};
  std::optional<FrozenDecisionContext> frozen;
  std::string reason;
};

FreezeResult freeze_decision(
  DecisionContext & context,
  const FrozenSourceIdentity & source_identity,
  const CandidatePoolSnapshot & candidate_pool,
  std::size_t horizon,
  SteadyTimePoint now = std::chrono::steady_clock::now());

FreezeResult refreeze_decision(
  DecisionContext & context,
  const FrozenSourceIdentity & source_identity,
  const CandidatePoolSnapshot & candidate_pool,
  std::size_t horizon,
  SteadyTimePoint now = std::chrono::steady_clock::now());

DecisionOperationStatus can_submit_query(
  const DecisionContext & context,
  const FrozenDecisionContext & frozen,
  const Edge & edge,
  bool phase1,
  SteadyTimePoint now = std::chrono::steady_clock::now());

DecisionOperationStatus record_query_submitted(
  DecisionContext & context,
  FrozenDecisionContext & frozen,
  const Edge & edge,
  bool phase1,
  SteadyTimePoint now = std::chrono::steady_clock::now());

DecisionOperationStatus apply_admitted_cost(
  FrozenDecisionContext & frozen,
  const Edge & edge,
  AdmissionKind kind,
  double cost,
  SteadyTimePoint completed_at,
  SteadyTimePoint use_time,
  const FrozenSourceIdentity & source_identity,
  SteadyDuration max_age);

DecisionOperationStatus apply_trusted_explicit_unreachable(
  FrozenDecisionContext & frozen,
  const Edge & edge,
  const FrozenSourceIdentity & source_identity,
  const std::string & reason = "TRUSTED_EXPLICIT_UNREACHABLE");

DecisionOperationStatus revoke_admitted_cost(
  FrozenDecisionContext & frozen,
  const Edge & edge,
  const std::string & reason,
  SteadyTimePoint now = std::chrono::steady_clock::now());

std::size_t expire_admitted_costs(
  FrozenDecisionContext & frozen,
  SteadyTimePoint now,
  SteadyDuration max_age,
  const std::string & reason = "cost_expired");

DecisionOperationStatus mark_hard_invalid(
  FrozenDecisionContext & frozen, const std::string & reason);

enum class DpExecutionStatus
{
  COMPUTED,
  CACHE_HIT,
  DP_BUDGET_EXHAUSTED,
  DEADLINE_EXPIRED,
  INVALID_ARGUMENT,
  HARD_INVALID
};

struct DpExecutionResult
{
  DpExecutionResult() = default;
  DpExecutionResult(
    DpExecutionStatus status_value,
    std::optional<FirstTargetCompetition> competition_value,
    std::optional<EdgeSensitivity> sensitivity_value,
    bool baseline_value,
    std::optional<double> structural_importance_value = std::nullopt,
    bool structural_has_finite_alternative_value = false)
  : status(status_value), competition(std::move(competition_value)),
    sensitivity(std::move(sensitivity_value)), baseline(baseline_value),
    structural_importance(std::move(structural_importance_value)),
    structural_has_finite_alternative(structural_has_finite_alternative_value) {}

  DpExecutionStatus status{DpExecutionStatus::INVALID_ARGUMENT};
  std::optional<FirstTargetCompetition> competition;
  std::optional<EdgeSensitivity> sensitivity;
  bool baseline{};
  std::optional<double> structural_importance;
  bool structural_has_finite_alternative{};
};

class DpBudgetExecutor
{
public:
  explicit DpBudgetExecutor(DecisionContext & context) : context_(context) {}

  DpExecutionResult solve_first_target(
    FrozenDecisionContext & frozen, bool use_working_matrix = true,
    SteadyTimePoint now = std::chrono::steady_clock::now());

  DpExecutionResult evaluate_edge_sensitivity(
    FrozenDecisionContext & frozen, const Edge & edge,
    SteadyTimePoint now = std::chrono::steady_clock::now());

  DpExecutionResult evaluate_competitor_structural_importance(
    FrozenDecisionContext & frozen, std::size_t competitor_first, const Edge & edge,
    SteadyTimePoint now = std::chrono::steady_clock::now());

  bool has_edge_sensitivity_cache(
    const FrozenDecisionContext & frozen, const Edge & edge) const;

  std::optional<FirstTargetCompetition> baseline_result(
    const FrozenDecisionContext & frozen) const;

private:
  struct CacheKey
  {
    std::uint64_t run_id{};
    std::uint64_t decision_id{};
    std::uint64_t freeze_id{};
    std::uint64_t matrix_revision{};
    std::size_t horizon{};
    UnifiedCostConfig unified_cost;
    std::size_t fixed_first_target{};
    std::uint8_t calculation_type{};
    Edge edge;

    bool operator<(const CacheKey & other) const noexcept;
  };

  DecisionContext & context_;
  std::map<CacheKey, DpExecutionResult> cache_;
};

const char * to_string(DecisionOperationStatus status) noexcept;
const char * to_string(AdmissionKind kind) noexcept;
const char * to_string(DpExecutionStatus status) noexcept;

}  // namespace tag_ch2
