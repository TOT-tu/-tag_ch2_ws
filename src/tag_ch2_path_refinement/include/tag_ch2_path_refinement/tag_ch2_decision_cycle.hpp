#pragma once

#include "tag_ch2_path_refinement/tag_ch2_query_selection.hpp"
#include "tag_ch2_path_refinement/tag_ch2_da_etpp.hpp"
#include "tag_ch2_path_refinement/tag_ch2_full_plancost.hpp"

#include <deque>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace tag_ch2
{

struct DecisionFreezeInput
{
  FrozenSourceIdentity source_identity;
  CandidatePoolSnapshot candidate_pool;
};

enum class InitialFreezeFailureKind
{
  PREPARATION_TIMEOUT,
  RECOVERABLE_RAW_COST_CHANGE,
  RECOVERABLE_FORMAL_MAP_CHANGE,
  NONRECOVERABLE_CURRENCY_INVALIDATION,
  UNKNOWN_FAILURE
};

struct InitialFreezeFailure
{
  InitialFreezeFailureKind kind{InitialFreezeFailureKind::UNKNOWN_FAILURE};
  std::string reason{"UNKNOWN_FAILURE"};
};

enum class RefreezeAcquireStatus
{
  ACQUIRED,
  NO_NEW_FORMAL_BATCH,
  INVALID_JOINT_SNAPSHOT,
  INSUFFICIENT_CANDIDATES,
  DEADLINE_EXPIRED,
  STOPPED,
  CLEANUP_UNCONFIRMED,
  MAX_REFREEZES_REACHED
};

struct RefreezeAcquireResult
{
  RefreezeAcquireStatus status{RefreezeAcquireStatus::NO_NEW_FORMAL_BATCH};
  std::optional<DecisionFreezeInput> freeze;
  std::string reason;
};

enum class RefreezeActivationStatus
{
  ACTIVATED,
  IDENTITY_MISMATCH,
  NOT_CURRENT,
  ACTION_NOT_CLEAN,
  DEADLINE_EXPIRED,
  STOPPED,
  NO_PENDING_FREEZE
};

struct RefreezeActivationResult
{
  RefreezeActivationStatus status{RefreezeActivationStatus::NO_PENDING_FREEZE};
  std::string reason;
  bool activated() const noexcept {return status == RefreezeActivationStatus::ACTIVATED;}
};

enum class OracleB3Status {NOT_RUN, SUCCESS, STALE, FAILURE, TIMEOUT};
enum class OracleFailureKind
{
  NONE,
  TIMEOUT,
  SERVICE_ERROR,
  STALE,
  UNTRUSTED_FAILURE,
  TRUSTED_EXPLICIT_UNREACHABLE
};
enum class OracleCleanupStatus {CONFIRMED, UNCONFIRMED};
enum class OracleQueryState {NOT_SUBMITTED, SUBMITTED, COMPLETED};

struct OracleCurrencyObservation
{
  bool occupancy_changed{};
  bool raw_cost_changed{};
  bool candidate_changed{};
  bool epoch_changed{};
  bool frame_incompatible{};
  bool geometry_incompatible{};
  bool geometry_reentry_compatible{};
  bool endpoints_changed{};
  bool parameter_changed{};
  bool planner_config_changed{};
  bool source_missing{};
  bool lightweight_raw_cost_eligible{};
  bool lightweight_currency_enabled{};
  bool rolling_matrix_eligible{};
  std::optional<RollingGeometry> frozen_occupancy_geometry;
  std::optional<RollingGeometry> current_occupancy_geometry;
  std::optional<RollingGeometry> frozen_cost_geometry;
  std::optional<RollingGeometry> current_cost_geometry;
  std::uint64_t frozen_occupancy_content_version{};
  std::uint64_t current_occupancy_content_version{};
  std::uint64_t frozen_cost_content_version{};
  std::uint64_t current_cost_content_version{};
  std::uint64_t frozen_epoch{};
  std::uint64_t current_epoch{};

  bool hard_invalid() const noexcept
  {
    return (raw_cost_changed && !lightweight_raw_cost_eligible && !rolling_matrix_eligible) ||
           (occupancy_changed && lightweight_currency_enabled) || candidate_changed || epoch_changed ||
           frame_incompatible || geometry_incompatible || endpoints_changed || parameter_changed ||
           planner_config_changed || source_missing;
  }
};

struct MotionHeadingObservation
{
  double heading_rad{};
  bool valid{};
  std::string source;
  double age_seconds{};
};

struct OracleQueryResponse
{
  OracleQueryState state{OracleQueryState::NOT_SUBMITTED};
  bool query_submitted{};
  bool query_finished{};
  OracleB3Status original_b3_status{OracleB3Status::NOT_RUN};
  OracleFailureKind failure_kind{OracleFailureKind::NONE};
  AdmissionKind admission_kind{AdmissionKind::NO_RESULT};
  std::optional<double> admitted_cost;
  FrozenSourceIdentity source_identity;
  std::uint64_t query_id{};
  std::optional<Edge> verified_edge;
  std::string verified_session_id;
  std::uint64_t verified_batch_id{};
  std::string verified_frame_id;
  std::uint64_t verified_epoch{};
  std::optional<Point2d> verified_start;
  std::optional<Point2d> verified_goal;
  bool identity_verified{false};
  bool resource_exhausted{};
  bool submission_uncertain{};
  bool budget_exhausted{};
  SteadyTimePoint submitted_at{};
  SteadyTimePoint completed_at{};
  OracleCleanupStatus cleanup{OracleCleanupStatus::CONFIRMED};
  OracleCurrencyObservation currency;
  bool contract_valid{false};
  std::string reason;
  std::optional<double> physical_path_length_m;
  std::vector<Point2d> first_metre{};

  bool trusted_explicit_unreachable() const noexcept
  {
    return state == OracleQueryState::COMPLETED && query_submitted && query_finished &&
           original_b3_status == OracleB3Status::FAILURE &&
           failure_kind == OracleFailureKind::TRUSTED_EXPLICIT_UNREACHABLE &&
           admission_kind == AdmissionKind::NO_RESULT && !admitted_cost;
  }
};

class DecisionOracle
{
public:
  virtual ~DecisionOracle() = default;
  virtual SteadyTimePoint now() const = 0;
  virtual std::optional<DecisionFreezeInput> acquire_initial_freeze() = 0;
  virtual InitialFreezeFailure initial_freeze_failure() const
  {
    return {};
  }
  virtual RefreezeAcquireResult acquire_refreeze(
    const FrozenSourceIdentity & invalidated_identity,
    SteadyTimePoint cycle_deadline) = 0;
  virtual RefreezeActivationResult activate_refreeze(
    const FrozenSourceIdentity & accepted_identity,
    SteadyTimePoint cycle_deadline) = 0;
  virtual OracleCurrencyObservation observe_currency(
    const FrozenSourceIdentity & identity, SteadyTimePoint at) = 0;
  virtual std::map<Edge, RiskEligibility> observe_risks(
    const FrozenSourceIdentity & identity, SteadyTimePoint at) = 0;
  virtual MotionHeadingObservation observe_motion_heading(
    const FrozenSourceIdentity &, SteadyTimePoint) {return {};}
  virtual std::optional<SteadyTimePoint> decision_deadline() const {return std::nullopt;}
  virtual OracleQueryResponse submit_query(
    const Edge & edge, const FrozenSourceIdentity & identity, SteadyTimePoint at) = 0;
  virtual bool confirm_cleanup(SteadyTimePoint /*deadline*/) {return true;}
  virtual std::size_t episode_submitted_queries() const {return 0U;}
  virtual std::size_t episode_query_limit() const {return 0U;}
  virtual bool stop_requested() const {return false;}
};

class SyntheticDecisionOracle final : public DecisionOracle
{
public:
  explicit SyntheticDecisionOracle(SteadyTimePoint start = std::chrono::steady_clock::now())
  : now_(start) {}

  void set_initial_freeze(DecisionFreezeInput input)
  {
    initial_.reset();
    initial_.emplace(std::move(input));
  }
  void set_initial_failure(InitialFreezeFailure failure)
  {
    initial_.reset();
    initial_failure_ = std::move(failure);
  }
  void enqueue_refreeze(DecisionFreezeInput input) {refreezes_.push_back(std::move(input));}
  void enqueue_currency(OracleCurrencyObservation event) {currency_events_.push_back(event);}
  void enqueue_query(OracleQueryResponse response) {query_events_.push_back(std::move(response));}
  void set_risks(std::map<Edge, RiskEligibility> risks) {risks_ = std::move(risks);}
  void set_cleanup_confirmed(bool confirmed) {cleanup_confirmed_ = confirmed;}
  void set_episode_submitted_queries(std::size_t count) {episode_submitted_queries_ = count;}
  void set_episode_query_limit(std::size_t limit) {episode_query_limit_ = limit;}
  void set_stop_requested(bool stop) {stop_requested_ = stop;}
  void advance(SteadyDuration delta) {now_ += delta;}

  SteadyTimePoint now() const override {return now_;}
  std::optional<DecisionFreezeInput> acquire_initial_freeze() override;
  InitialFreezeFailure initial_freeze_failure() const override {return initial_failure_;}
  RefreezeAcquireResult acquire_refreeze(
    const FrozenSourceIdentity &, SteadyTimePoint) override;
  RefreezeActivationResult activate_refreeze(
    const FrozenSourceIdentity &, SteadyTimePoint) override;
  OracleCurrencyObservation observe_currency(
    const FrozenSourceIdentity &, SteadyTimePoint) override;
  std::map<Edge, RiskEligibility> observe_risks(
    const FrozenSourceIdentity &, SteadyTimePoint) override;
  OracleQueryResponse submit_query(
    const Edge &, const FrozenSourceIdentity &, SteadyTimePoint) override;
  bool confirm_cleanup(SteadyTimePoint) override {return cleanup_confirmed_;}
  std::size_t episode_submitted_queries() const override {return episode_submitted_queries_;}
  std::size_t episode_query_limit() const override {return episode_query_limit_;}
  bool stop_requested() const override {return stop_requested_;}

private:
  SteadyTimePoint now_;
  std::optional<DecisionFreezeInput> initial_;
  InitialFreezeFailure initial_failure_{};
  std::deque<DecisionFreezeInput> refreezes_;
  std::optional<FrozenSourceIdentity> pending_refreeze_identity_;
  std::deque<OracleCurrencyObservation> currency_events_;
  std::deque<OracleQueryResponse> query_events_;
  std::map<Edge, RiskEligibility> risks_;
  bool cleanup_confirmed_{true};
  std::size_t episode_submitted_queries_{};
  std::size_t episode_query_limit_{};
  bool stop_requested_{false};
};

enum class DecisionSelectionStatus
{
  ONLINE_SELECTED,
  FALLBACK_SELECTED,
  NO_VALID_DECISION,
  RESTART_REQUIRED,
  QUERY_CLEANUP_UNCONFIRMED
};

enum class DecisionStopReason
{
  QUERY_BUDGET_EXHAUSTED,
  DP_BUDGET_EXHAUSTED,
  CYCLE_DEADLINE,
  NO_QUERY_CANDIDATE,
  HARD_INVALIDATION,
  ACTION_FAILURE,
  PREPARATION_TIMEOUT,
  NO_EXACT_K_SEQUENCE,
  CLEANUP_UNCONFIRMED,
  COMPLETED
};

// Read-only provenance for the branch that terminated a decision cycle.
enum class DecisionTerminalStage {INITIAL_FREEZE_ACQUIRE, FREEZE_DECISION,
  DECISION_CURRENCY_CHECK, QUERY_SELECTION, POST_QUERY_CURRENCY_CHECK,
  FINAL_OUTPUT_CURRENCY_CHECK, COMPLETED};

enum class DecisionEvidenceLevel
{
  ONLINE_HEURISTIC,
  B3_OBSERVABLE_CURRENT,
  SYNTHETIC_TEST
};

enum class VerificationScope {STATIC_REVIEW, SYNTHETIC_TEST, REAL_ROS_VERIFIED};

struct DecisionCycleConfig
{
  std::size_t query_budget{5U};
  std::size_t dp_budget{32U};
  double phase1_alpha{0.4};
  std::size_t horizon{};
  std::size_t max_refreezes{1U};
  SteadyDuration prepare_duration{std::chrono::seconds(30)};
  SteadyDuration cycle_duration{std::chrono::seconds(1)};
  std::optional<SteadyTimePoint> decision_deadline;
  SteadyDuration cost_max_age{std::chrono::milliseconds(500)};
  // Explicit online degradation path.  It uses C_lower and zero physical
  // queries, while allowing a raw-costmap-only currency change.
  bool baseline_fallback{false};
  // Independent V5 production path.  It keeps structural/source/action
  // qualification but does not use the Legacy/Paper strict whole-matrix
  // Currency gate for ordinary map-content updates.
  bool full_plancost_rolling_decision{false};
  QuerySelectionPolicy query_selection_policy{
    QuerySelectionPolicy::LEGACY_TWO_STAGE_OURS_V1};
  double relative_cost_slack{0.10};
  double orientation_weight{0.20};
  bool path_tangent{false};
  bool reverse_guard{false};
  bool da_direction_gate{false};
};

struct QueryTraceEntry
{
  std::uint64_t decision_id{};
  std::uint64_t freeze_id{};
  Edge edge;
  QuerySelectionPhase phase{QuerySelectionPhase::PHASE1};
  SelectionBasis selection_basis{SelectionBasis::NONE};
  bool submitted{};
  std::optional<SteadyTimePoint> submitted_at;
  std::optional<SteadyTimePoint> completed_at;
  std::optional<SteadyTimePoint> used_at;
  OracleB3Status original_b3_status{OracleB3Status::NOT_RUN};
  OracleFailureKind failure_kind{OracleFailureKind::NONE};
  AdmissionKind admission_kind{AdmissionKind::NO_RESULT};
  bool admission_accepted{};
  double cost_before{};
  std::optional<double> cost_after;
  std::uint64_t matrix_revision{};
  std::string stop_or_failure_reason;
  std::optional<double> physical_path_length_m;
  std::vector<Point2d> first_metre{};
};

struct CostUpdateTraceEntry
{
  std::uint64_t freeze_id{};
  Edge edge;
  double cost_before{};
  double cost_after{};
  std::uint64_t matrix_revision{};
  std::string reason;
};

struct RevocationTraceEntry
{
  std::uint64_t freeze_id{};
  Edge edge;
  double old_cost{};
  double new_cost{};
  std::uint64_t matrix_revision{};
  std::string reason;
};

struct SelectionTraceEntry
{
  std::uint64_t decision_id{};
  std::uint64_t freeze_id{};
  std::uint64_t matrix_revision_before{};
  std::optional<std::size_t> current_first_target;
  std::vector<std::size_t> current_selected_sequence;
  QuerySelectionPhase phase{QuerySelectionPhase::PHASE1};
  QuerySelectionMode mode{QuerySelectionMode::SENSITIVITY_ONLY};
  SelectionBasis basis{SelectionBasis::NONE};
  QuerySelectionStatus status{QuerySelectionStatus::INVALID_ARGUMENT};
  std::optional<Edge> selected_edge;
  std::optional<double> risk_score;
  std::optional<SensitivityState> sensitivity_state;
  std::optional<double> sensitivity_score;
  std::optional<double> critical_delta;
  bool sensitivity_partial{};
  std::size_t submitted_q_before{};
  std::size_t dp_solver_count_after_selection{};
  std::vector<QuerySelectionResult::CandidateTrace> phase2_candidates;
};

struct RefreezeTraceEntry
{
  std::uint64_t decision_id{};
  std::uint64_t old_freeze_id{};
  std::optional<std::uint64_t> new_freeze_id;
  DecisionTerminalStage trigger_stage{DecisionTerminalStage::DECISION_CURRENCY_CHECK};
  std::string trigger_reason;
  std::string old_session_id;
  std::uint64_t old_batch_id{};
  std::optional<std::string> new_session_id;
  std::optional<std::uint64_t> new_batch_id;
  std::size_t submitted_q_before{};
  std::size_t submitted_q_after{};
  std::size_t dp_count_before{};
  std::size_t dp_count_after{};
  std::size_t phase1_used_before{};
  std::size_t phase1_used_after{};
  SteadyTimePoint requested_at{};
  SteadyTimePoint completed_at{};
  RefreezeAcquireStatus acquire_status{RefreezeAcquireStatus::NO_NEW_FORMAL_BATCH};
  std::optional<RefreezeActivationStatus> activation_status;
  std::string reason;
};

struct DecisionResult
{
  std::uint64_t decision_id{};
  std::uint64_t final_freeze_id{};
  FrozenSourceIdentity source_identity;
  std::optional<std::size_t> selected_first;
  std::vector<std::size_t> selected_sequence;
  DecisionSelectionStatus selection_status{DecisionSelectionStatus::NO_VALID_DECISION};
  DecisionStopReason stop_reason{DecisionStopReason::NO_QUERY_CANDIDATE};
  DecisionTerminalStage terminal_stage{DecisionTerminalStage::COMPLETED};
  QuerySelectionMode decision_mode{QuerySelectionMode::SENSITIVITY_ONLY};
  SelectionBasis selection_basis{SelectionBasis::NONE};
  DecisionEvidenceLevel evidence_level{DecisionEvidenceLevel::SYNTHETIC_TEST};
  bool lightweight_noncertified_output{};
  VerificationScope verification_scope{VerificationScope::SYNTHETIC_TEST};
  std::size_t submitted_q{};
  std::size_t phase1_used{};
  std::size_t dp_solver_count{};
  std::size_t baseline_dp_count{};
  bool baseline_output_eligible{};
  bool baseline_raw_cost_changed{};
  std::string baseline_rejection_reason;
  std::size_t working_dp_compute_count{};
  std::size_t sensitivity_compute_count{};
  std::size_t first_target_cache_hit_count{};
  std::size_t sensitivity_cache_hit_count{};
  SteadyDuration baseline_dp_compute_duration{};
  SteadyDuration working_dp_compute_duration{};
  SteadyDuration sensitivity_compute_duration{};
  std::size_t refreeze_count{};
  std::optional<std::uint64_t> final_matrix_revision;
  bool final_dp_executed{};
  std::optional<std::uint64_t> final_dp_input_matrix_revision;
  std::optional<std::string> final_dp_input_matrix_digest;
  bool final_dp_result_reused{};
  bool final_dp_attempted{};
  std::string final_dp_execution_status;
  std::string final_adopted_dp_source;
  std::string final_adopted_dp_matrix_kind;
  std::optional<std::uint64_t> final_adopted_dp_matrix_revision;
  std::optional<std::string> final_adopted_dp_matrix_digest;
  std::optional<std::string> final_adopted_dp_candidate_mapping_digest;
  std::size_t final_adopted_dp_planning_horizon{};
  // Wall-clock CPU-side planning work observed inside the decision worker.
  // It excludes the blocking ROS Action wait in DecisionOracle::submit_query.
  SteadyDuration dp_compute_duration{};
  std::vector<QueryTraceEntry> query_trace;
  std::vector<CostUpdateTraceEntry> cost_update_trace;
  std::vector<RevocationTraceEntry> revocation_trace;
  std::vector<SelectionTraceEntry> selection_trace;
  std::vector<RefreezeTraceEntry> refreeze_trace;
  std::string reason;
  std::string matrix_query_status{"NOT_APPLICABLE"};
  std::string matrix_semantics{"STRICT_SINGLE_SNAPSHOT"};
  std::size_t partial_matrix_unknown_edge_count{};
  bool partial_matrix_usable{};
  std::size_t expected_relation_count{};
  std::size_t resolved_relation_count{};
  std::string physical_distance_source;
  MotionHeadingObservation motion_heading;
  std::vector<FirstGoalScore> first_goal_scores;
  std::optional<double> selected_distance_advantage_m;
  std::optional<double> selected_direction_cos;
  std::optional<double> selected_combined_score;
  std::optional<FullPlancostDecisionStatus> full_plancost_status;
  std::size_t attempted_query_count{};
  std::size_t not_submitted_query_count{};
  std::size_t submission_uncertain_query_count{};
  std::size_t discarded_query_count{};
  std::size_t episode_cumulative_query_count{};
  std::string horizon_policy;
  std::size_t candidate_count{};
  std::size_t configured_horizon{};
  std::size_t batch_horizon_cap{};
  std::size_t effective_horizon{};
  std::optional<std::size_t> solved_horizon;
  bool horizon_clamped_by_candidate_count{};
  bool horizon_shortened_by_infeasibility{};
  std::string horizon_shortening_reason;
  std::vector<FullPlancostHorizonAttempt> horizon_attempts;
  std::vector<FullPlancostFirstTargetSummary> solved_layer_first_targets;
  double dp_compute_time_ms{};
};

RollingDecisionValidity to_rolling_decision_validity(
  const OracleCurrencyObservation & observation,
  const RollingGeometry & fallback_geometry,
  std::uint64_t fallback_content_version = 0U) noexcept;

DecisionResult run_decision_cycle(
  DecisionOracle & oracle, const DecisionCycleConfig & config,
  std::uint64_t decision_id);

// V5 FULL_PLANCOST entry point.  Legacy/Paper callers continue to use
// run_decision_cycle unchanged; this entry only accepts the four
// FULL_PLANCOST policies and enables the rolling-content validity contract.
DecisionResult run_full_plancost_rolling_decision(
  DecisionOracle & oracle, const DecisionCycleConfig & config,
  std::uint64_t decision_id);

const char * to_string(DecisionSelectionStatus value) noexcept;
const char * to_string(DecisionStopReason value) noexcept;
const char * to_string(DecisionTerminalStage value) noexcept;
const char * to_string(DecisionEvidenceLevel value) noexcept;
const char * to_string(VerificationScope value) noexcept;
const char * to_string(RefreezeAcquireStatus value) noexcept;
const char * to_string(RefreezeActivationStatus value) noexcept;
const char * to_string(OracleFailureKind value) noexcept;

}  // namespace tag_ch2
