#pragma once

#include "tag_ch2_path_refinement/tag_ch2_online_decision.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace tag_ch2
{

enum class QuerySelectionPhase {PHASE1, PHASE2};

enum class QuerySelectionMode
{
  RISK_SENSITIVITY,
  SENSITIVITY_ONLY
};

enum class QuerySelectionPolicy
{
  LEGACY_TWO_STAGE_OURS_V1,
  PAPER_LAYERED_OURS_V2,
  COMPETITION_SENSITIVITY_V3,
  COMPETITION_ONLY_V3,
  V3_INCUMBENT_SENS_ONLY,
  V3_RISK_AUGMENTED
};

enum class V3QueryRole
{
  INCUMBENT_SENSITIVITY,
  COMPETITOR_VERIFICATION,
  DETERMINISTIC_FALLBACK,
  NONE
};

enum class RiskEligibilityStatus
{
  VALID,
  MISSING,
  EXPIRED,
  IDENTITY_MISMATCH,
  INVALID
};

struct RiskEligibility
{
  RiskEligibilityStatus status{RiskEligibilityStatus::MISSING};
  std::optional<double> score;
  FrozenSourceIdentity source_identity;
  SteadyTimePoint checked_at{};
  SteadyDuration max_age{};
};

struct QuerySelectionState
{
  bool initialized{};
  std::uint64_t run_id{};
  std::uint64_t decision_id{};
  std::uint64_t freeze_id{};
  QuerySelectionPhase phase{QuerySelectionPhase::PHASE1};
  QuerySelectionMode mode{QuerySelectionMode::SENSITIVITY_ONLY};
  bool entered_phase2{};
  bool risk_mode_downgraded{};
  V3QueryRole next_v3_role{V3QueryRole::INCUMBENT_SENSITIVITY};
  std::vector<std::size_t> last_sequence;
  std::optional<std::size_t> last_first_target;
  std::uint64_t last_matrix_revision{};
};

enum class QuerySelectionStatus
{
  SELECTED,
  NO_CANDIDATE,
  QUERY_BUDGET_EXHAUSTED,
  DP_BUDGET_EXHAUSTED,
  DEADLINE_EXPIRED,
  INVALID_ARGUMENT,
  HARD_INVALID,
  NO_EXACT_K
};

enum class SelectionBasis
{
  PHASE1_SEQUENCE_PREFIX,
  RISK_SENSITIVITY,
  SENSITIVITY_ONLY,
  DETERMINISTIC_BUDGET_FALLBACK,
  PAPER_LAYERED_RISK_SENSITIVITY,
  PAPER_LAYERED_SENSITIVITY_ONLY,
  PAPER_LAYERED_FALLBACK,
  V3_INCUMBENT_SENSITIVITY,
  V3_COMPETITOR_VERIFICATION,
  V3_DETERMINISTIC_FALLBACK,
  NONE
};

struct QuerySelectionResult
{
  QuerySelectionStatus status{QuerySelectionStatus::INVALID_ARGUMENT};
  std::optional<Edge> selected_edge;
  QuerySelectionPhase phase{QuerySelectionPhase::PHASE1};
  QuerySelectionMode mode{QuerySelectionMode::SENSITIVITY_ONLY};
  SelectionBasis basis{SelectionBasis::NONE};
  FrozenSourceIdentity source_identity;
  std::uint64_t matrix_revision{};
  std::optional<std::size_t> current_first_target;
  std::optional<std::size_t> competitor_first_target;
  double competition_gap{kInfinity};
  std::vector<std::size_t> current_selected_sequence;
  std::vector<std::size_t> competitor_selected_sequence;
  std::vector<Edge> incumbent_candidate_edges;
  std::vector<Edge> competitor_candidate_edges;
  std::vector<Edge> shared_edges;
  V3QueryRole selected_query_role{V3QueryRole::NONE};
  std::optional<double> competitor_structural_importance;
  bool competitor_has_finite_alternative{};
  std::optional<double> risk_score;
  std::optional<EdgeSensitivity> sensitivity;
  bool sensitivity_partial{};
  struct CandidateTrace
  {
    Edge edge;
    bool risk_valid{};
    std::optional<double> risk_score;
    bool sensitivity_evaluated{};
    std::optional<SensitivityState> sensitivity_state;
    std::optional<double> sensitivity_score;
    std::optional<double> critical_delta;
    std::optional<double> competitor_structural_importance;
    bool competitor_has_finite_alternative{};
    V3QueryRole query_role{V3QueryRole::NONE};
    std::optional<int> priority_tier;
    std::optional<double> priority_score;
    bool selected{};
    bool not_evaluated{};
  };
  std::vector<CandidateTrace> candidate_trace;
  std::string reason;
};

QuerySelectionResult select_next_query(
  DecisionContext & context,
  FrozenDecisionContext & frozen,
  DpBudgetExecutor & executor,
  QuerySelectionState & state,
  const std::map<Edge, RiskEligibility> & risk_eligibility,
  SteadyTimePoint now = std::chrono::steady_clock::now(),
  SteadyDuration online_cost_max_age = std::chrono::milliseconds(500),
  QuerySelectionPolicy policy = QuerySelectionPolicy::LEGACY_TWO_STAGE_OURS_V1);

const char * to_string(QuerySelectionPhase value) noexcept;
const char * to_string(QuerySelectionMode value) noexcept;
const char * to_string(QuerySelectionPolicy value) noexcept;
const char * to_string(V3QueryRole value) noexcept;
const char * to_string(RiskEligibilityStatus value) noexcept;
const char * to_string(QuerySelectionStatus value) noexcept;
const char * to_string(SelectionBasis value) noexcept;
int sensitivity_priority_tier(SensitivityState state) noexcept;

}  // namespace tag_ch2
