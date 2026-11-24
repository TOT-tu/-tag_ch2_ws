#pragma once

#include "tag_ch2_path_refinement/tag_ch2_decision_cycle.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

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
  AdmissionKind admission_status{AdmissionKind::NO_RESULT};
  std::uint64_t matrix_revision{};
  std::size_t query_budget_used{};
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
  std::size_t queries_used{};
  std::size_t unique_queried_relations{};
  std::size_t successful_admissions{};
  std::size_t rejected_admissions{};
  std::size_t phase1_queries{};
  std::size_t phase2_queries{};
  std::size_t baseline_dp_count{};
  std::size_t additional_dp_budget_units{};
  std::size_t sensitivity_evaluation_count{};
  std::size_t dp_cache_hit_count{};
  std::string selection_status;
  std::string stop_reason;
  std::vector<OfflineQueryTrace> query_trace;
};

class FixedReferenceDecisionOracle final : public DecisionOracle
{
public:
  FixedReferenceDecisionOracle(
    DecisionFreezeInput freeze, CostMatrix reference_costs,
    std::map<Edge, double> risks, SteadyTimePoint start);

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

private:
  SteadyTimePoint now_;
  std::optional<DecisionFreezeInput> freeze_;
  FrozenSourceIdentity identity_;
  CostMatrix reference_costs_;
  std::map<Edge, double> risks_;
  std::vector<Edge> requested_edges_;
};

OfflineReferenceAnswer compute_offline_reference_answer(const OfflineProblem & problem);
OfflineRunResult run_offline_strategy(
  const OfflineProblem & problem, const OfflineRunConfig & config);
const char * to_string(OfflineStrategy strategy) noexcept;

}  // namespace tag_ch2
