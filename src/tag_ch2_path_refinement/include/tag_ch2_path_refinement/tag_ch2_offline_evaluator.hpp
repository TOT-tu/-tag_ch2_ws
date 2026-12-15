#pragma once

#include "tag_ch2_path_refinement/tag_ch2_da_etpp.hpp"
#include "tag_ch2_path_refinement/tag_ch2_decision_cycle.hpp"

#include <cstdint>
#include <map>
#include <limits>
#include <optional>
#include <string>
#include <vector>
#include <chrono>

namespace tag_ch2
{

enum class OfflineStrategy
{
  HEURISTIC_DP,
  RANDOM,
  RISK_ONLY,
  SENSITIVITY_ONLY,
  ONE_STAGE_ADAPTIVE,
  TWO_STAGE_OURS,
  PAPER_LAYERED_OURS_V2,
  FULL_MATRIX_QUERY_V1,
  FULL_MATRIX_DA_V1,
  FULL_MATRIX_DIRECTION_V1,
  FULL_MATRIX_DA_DIRECTION_V1,
  FULL_QUERY_REFERENCE
};

struct OfflineProblem
{
  std::string problem_id;
  CandidatePoolSnapshot candidate_pool;
  FrozenSourceIdentity source_identity;
  CostMatrix heuristic_costs;
  CostMatrix reference_costs;
  std::map<Edge, double> risks;
  std::size_t horizon{};
  double tie_epsilon{kDefaultEpsilon};
  std::optional<CostMatrix> physical_path_lengths_m;
  std::vector<Point2d> points;
  double motion_heading_rad{};
  bool motion_heading_valid{};
  std::string physical_distance_source{"EUCLIDEAN_FRONTIER_PROXY"};
};

// The strategy-facing portion of an offline problem.  Reference costs are
// deliberately absent: only FixedReferenceDecisionOracle may reveal a
// requested edge value.
struct StrategyVisibleInput
{
  CandidatePoolSnapshot candidate_pool;
  FrozenSourceIdentity source_identity;
  CostMatrix heuristic_costs;
  std::map<Edge, double> risks;
  std::size_t horizon{};
  std::optional<CostMatrix> physical_path_lengths_m;
  std::vector<Point2d> points;
  double motion_heading_rad{};
  bool motion_heading_valid{};
  std::string physical_distance_source{"EUCLIDEAN_FRONTIER_PROXY"};
};

struct OfflineRunConfig
{
  OfflineStrategy strategy{OfflineStrategy::HEURISTIC_DP};
  std::size_t query_budget{};
  std::size_t dp_budget{32U};
  double phase1_alpha{0.4};
  std::uint64_t random_seed{};
};

struct OfflineQueryTrace
{
  std::size_t query_index{};
  Edge edge;
  QuerySelectionPhase phase{QuerySelectionPhase::PHASE2};
  double cost_before{};
  double returned_reference_cost{};
  double cost_after{};
  std::string reference_status{"SUCCESS"};
  AdmissionKind admission_status{AdmissionKind::NO_RESULT};
  std::uint64_t matrix_revision{};
  std::size_t query_budget_used{};
};

// Read-only projection of the production selection_trace used by the offline
// diagnostic.  It intentionally contains no new decision inputs or controls.
struct OfflineSelectionTrace
{
  std::size_t selection_index{};
  std::string phase;
  std::string mode;
  std::vector<Edge> candidate_relations;
  std::vector<Edge> missing_or_invalid_risk_relations;
  std::optional<Edge> selected_edge;
  std::string selection_basis;
  std::string sensitivity_state;
  std::optional<double> sensitivity_score;
  std::optional<double> critical_delta;
  bool sensitivity_partial{};
  std::uint64_t matrix_revision{};
};

struct OfflineReferenceAnswer
{
  FirstTargetCompetition competition;
  std::vector<double> fixed_first_costs;
  double optimal_cost{kInfinity};
};

struct OfflineRunResult
{
  OfflineStrategy strategy{OfflineStrategy::HEURISTIC_DP};
  std::optional<std::size_t> selected_first;
  std::vector<std::size_t> selected_sequence;
  bool first_target_consistent{};
  std::optional<double> selected_first_reference_cost;
  std::optional<double> decision_loss;
  std::optional<double> relative_decision_loss;
  std::optional<double> sequence_reference_cost;
  std::vector<double> reference_fixed_first_costs;
  std::vector<std::size_t> reference_optimal_first_targets;
  double reference_optimal_cost{kInfinity};
  std::size_t queries_used{};
  std::size_t unique_queried_relations{};
  std::size_t successful_admissions{};
  std::size_t rejected_admissions{};
  std::size_t no_valid_path_queries{};
  std::size_t phase1_queries{};
  std::size_t phase2_queries{};
  std::size_t baseline_dp_count{};
  std::size_t additional_dp_budget_units{};
  std::size_t sensitivity_evaluation_count{};
  std::size_t sensitivity_compute_count{};
  std::size_t dp_cache_hit_count{};
  std::size_t baseline_dp_compute_count{};
  std::size_t working_dp_compute_count{};
  std::size_t sensitivity_cache_hit_count{};
  std::size_t first_target_cache_hit_count{};
  double strategy_total_wall_time_ms{};
  double dp_compute_time_ms{};
  double oracle_replay_time_ms{};
  double strategy_non_dp_non_oracle_time_ms{};
  double reference_evaluation_time_ms{};
  double baseline_dp_compute_time_ms{};
  double working_dp_compute_time_ms{};
  double sensitivity_compute_time_ms{};
  double process_end_to_end_time_ms{};
  std::size_t dp_measurement_call_count{};
  std::size_t oracle_measurement_call_count{};
  std::string decision_mode;
  std::string selection_basis;
  bool risk_valid{true};
  bool risk_mode_downgraded{};
  bool sensitivity_partial{};
  std::string fallback_reason;
  std::string selection_status;
  std::string stop_reason;
  std::string matrix_query_status;
  std::string physical_distance_source;
  std::size_t expected_relation_count{};
  std::size_t resolved_relation_count{};
  bool full_matrix_dp_matches_reference{};
  std::optional<double> selected_distance_advantage_m;
  std::optional<double> selected_direction_cos;
  std::optional<double> selected_combined_score;
  std::vector<FirstGoalScore> first_goal_scores;
  std::vector<OfflineQueryTrace> query_trace;
  std::vector<OfflineSelectionTrace> selection_trace;
};

class FixedReferenceDecisionOracle final : public DecisionOracle
{
public:
  FixedReferenceDecisionOracle(
    DecisionFreezeInput freeze, CostMatrix reference_costs,
    std::map<Edge, double> risks, SteadyTimePoint start,
    std::size_t query_budget = std::numeric_limits<std::size_t>::max());

  SteadyTimePoint now() const override {return now_;}
  std::optional<DecisionFreezeInput> acquire_initial_freeze() override;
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

  const std::vector<Edge> & requested_edges() const noexcept {return requested_edges_;}
  double query_time_ms() const noexcept {return oracle_query_time_ms_;}
  std::size_t query_measurement_count() const noexcept {return oracle_query_measurement_count_;}

private:
  SteadyTimePoint now_;
  std::optional<DecisionFreezeInput> freeze_;
  FrozenSourceIdentity identity_;
  CostMatrix reference_costs_;
  std::map<Edge, double> risks_;
  std::vector<Edge> requested_edges_;
  std::size_t query_budget_;
  double oracle_query_time_ms_{};
  std::size_t oracle_query_measurement_count_{};
};

OfflineReferenceAnswer compute_offline_reference_answer(const OfflineProblem & problem);
OfflineRunResult run_offline_strategy(
  const OfflineProblem & problem, const OfflineRunConfig & config);
const char * to_string(OfflineStrategy strategy) noexcept;

}  // namespace tag_ch2
