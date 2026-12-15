#include "tag_ch2_path_refinement/tag_ch2_query_selection.hpp"

#include <cassert>
#include <chrono>
#include <iostream>
#include <map>
#include <stdexcept>

namespace
{
using namespace tag_ch2;

FrozenSourceIdentity make_identity(std::uint64_t decision_id)
{
  FrozenSourceIdentity identity;
  identity.run_id = 300U;
  identity.decision_id = decision_id;
  identity.freeze_id = 1U;
  identity.joint_snapshot_id = 1U;
  identity.candidate_pool_snapshot_id = 1U;
  identity.map_snapshot_id = 1U;
  identity.occupancy_content_version = 1U;
  identity.cost_content_version = 1U;
  identity.candidate_session_id = "v3-test";
  identity.candidate_batch_id = 1U;
  identity.source_revision = "v3-test-revision";
  identity.explorer_parameter_fingerprint = 1U;
  identity.local_parameter_version = 1U;
  identity.planner = {"offline", "planner", true, "config", "test", 1U};
  return identity;
}

CostMatrix make_costs()
{
  CostMatrix costs(3U);
  costs(0U, 1U) = 1.0;
  costs(1U, 2U) = 1.0;
  costs(1U, 3U) = 1.0;
  costs(0U, 2U) = 2.0;
  costs(2U, 1U) = 2.0;
  costs(0U, 3U) = 3.0;
  costs(3U, 1U) = 1.0;
  costs(2U, 3U) = 20.0;
  costs(3U, 2U) = 20.0;
  costs(2U, 0U) = kInfinity;
  costs(3U, 0U) = kInfinity;
  return costs;
}

struct Fixture
{
  DecisionContext context;
  FrozenDecisionContext frozen;
  DpBudgetExecutor executor;
  QuerySelectionState state;
  FrozenSourceIdentity identity;
  SteadyTimePoint now;

  explicit Fixture(std::uint64_t decision_id, std::size_t dp_budget = 32U)
  : context(make_decision_context(
      300U, decision_id, 4U, dp_budget, 0.4, 2U, 0U,
      std::chrono::seconds(1), std::chrono::seconds(20), SteadyTimePoint{})),
    frozen(make_identity(decision_id), 2U,
      UnifiedCostConfig{1.0, 0.0, 0.0, EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED,
        0.0, 0.0, kDefaultEpsilon, UnifiedCostProfile::PAPER_ALIGNED_PROFILE},
      make_costs(), "v3-candidate-map"),
    executor(context), identity(frozen.source_identity), now(std::chrono::seconds(2))
  {
    context.current_freeze_id = identity.freeze_id;
    context.last_frozen_source_identity = identity;
    context.used_freeze_ids.insert(identity.freeze_id);
  }
};

std::map<Edge, RiskEligibility> artificial_risks(
  const FrozenSourceIdentity & identity, SteadyTimePoint now, double score)
{
  std::map<Edge, RiskEligibility> result;
  for (const Edge edge : {Edge{0U, 1U}, Edge{1U, 2U}, Edge{1U, 3U},
      Edge{0U, 2U}, Edge{2U, 1U}, Edge{0U, 3U}, Edge{3U, 1U}}) {
    result.emplace(edge, RiskEligibility{
      RiskEligibilityStatus::VALID, score, identity, now, std::chrono::hours(1)});
  }
  return result;
}

void require(bool condition, const char * message)
{
  if (!condition) {throw std::runtime_error(message);}
}
}  // namespace

int main()
{
  try {
    Fixture first_fixture(1U);
    const auto first = select_next_query(
      first_fixture.context, first_fixture.frozen, first_fixture.executor,
      first_fixture.state, {}, first_fixture.now,
      std::chrono::hours(1), QuerySelectionPolicy::COMPETITION_SENSITIVITY_V3);
    require(first.status == QuerySelectionStatus::SELECTED, "V3 first selection failed");
    require(first.selected_query_role == V3QueryRole::INCUMBENT_SENSITIVITY,
      "V3 did not start with incumbent sensitivity");
    require(first.basis == SelectionBasis::V3_INCUMBENT_SENSITIVITY,
      "V3 first basis is not incumbent sensitivity");
    require(first.competitor_first_target && !first.competitor_candidate_edges.empty(),
      "V3 competition pool was not constructed");
    require(first.mode == QuerySelectionMode::SENSITIVITY_ONLY,
      "V3 unexpectedly depends on risk mode");
    const Edge first_edge = *first.selected_edge;
    require(record_query_submitted(
      first_fixture.context, first_fixture.frozen, first_edge, false, first_fixture.now) ==
      DecisionOperationStatus::ACCEPTED, "V3 first query was not recorded");
    require(apply_admitted_cost(
      first_fixture.frozen, first_edge, AdmissionKind::ONLINE_ESTIMATE,
      first_fixture.frozen.C_lower(first_edge.source, first_edge.target) + 0.5,
      first_fixture.now, first_fixture.now + std::chrono::milliseconds(1),
      first_fixture.identity, std::chrono::hours(1)) == DecisionOperationStatus::ACCEPTED,
      "V3 first query admission failed");

    const auto second = select_next_query(
      first_fixture.context, first_fixture.frozen, first_fixture.executor,
      first_fixture.state, {}, first_fixture.now + std::chrono::seconds(1),
      std::chrono::hours(1), QuerySelectionPolicy::COMPETITION_SENSITIVITY_V3);
    require(second.status == QuerySelectionStatus::SELECTED, "V3 second selection failed");
    require(second.selected_query_role == V3QueryRole::COMPETITOR_VERIFICATION,
      "V3 did not alternate to competitor verification");
    require(second.basis == SelectionBasis::V3_COMPETITOR_VERIFICATION,
      "V3 competitor basis is incorrect");
    require(second.selected_edge && second.competitor_structural_importance,
      "V3 structural importance was not evaluated");
    require(second.competitor_has_finite_alternative,
      "V3 finite structural alternative state was not recorded");
    require(first_fixture.context.dp_solver_count <= first_fixture.context.B_dp,
      "V3 exceeded DP budget");

    Fixture no_finite_alternative(7U);
    for (std::size_t source = 0U; source <= 3U; ++source) {
      for (std::size_t target = 1U; target <= 3U; ++target) {
        if (source != target) {
          no_finite_alternative.frozen.C_work(source, target) = kInfinity;
        }
      }
    }
    no_finite_alternative.frozen.C_work(0U, 2U) = 2.0;
    no_finite_alternative.frozen.C_work(2U, 1U) = 2.0;
    const auto no_alternative = no_finite_alternative.executor
      .evaluate_competitor_structural_importance(
        no_finite_alternative.frozen, 2U, {2U, 1U}, no_finite_alternative.now);
    require(no_alternative.status == DpExecutionStatus::COMPUTED &&
      !no_alternative.structural_importance &&
      !no_alternative.structural_has_finite_alternative,
      "no-finite structural alternative was mixed into finite scoring");

    // Risk changes are invisible to the base V3 selector when all other input
    // is unchanged.  This is the required no-risk-dependence negative test.
    Fixture risk_low(2U);
    Fixture risk_high(2U);
    const auto low = select_next_query(
      risk_low.context, risk_low.frozen, risk_low.executor, risk_low.state,
      artificial_risks(risk_low.identity, risk_low.now, 0.0), risk_low.now,
      std::chrono::hours(1), QuerySelectionPolicy::COMPETITION_SENSITIVITY_V3);
    const auto high = select_next_query(
      risk_high.context, risk_high.frozen, risk_high.executor, risk_high.state,
      artificial_risks(risk_high.identity, risk_high.now, 1.0), risk_high.now,
      std::chrono::hours(1), QuerySelectionPolicy::COMPETITION_SENSITIVITY_V3);
    require(low.selected_edge && high.selected_edge && *low.selected_edge == *high.selected_edge,
      "V3 first query changed when only risk changed");
    require(!low.risk_score && !high.risk_score,
      "base V3 exposed a risk score");
    Fixture risk_augmented(5U);
    const auto augmented = select_next_query(
      risk_augmented.context, risk_augmented.frozen, risk_augmented.executor,
      risk_augmented.state, artificial_risks(risk_augmented.identity, risk_augmented.now, 0.5),
      risk_augmented.now, std::chrono::hours(1), QuerySelectionPolicy::V3_RISK_AUGMENTED);
    require(augmented.status == QuerySelectionStatus::SELECTED && augmented.risk_score,
      "diagnostic risk-augmented V3 did not expose its declared risk input");

    // Bounded DP budget: no structural/sensitivity evaluation may overrun the
    // one available unit, and the selector must use an explicit fallback.
    Fixture bounded(3U, 1U);
    const auto bounded_result = select_next_query(
      bounded.context, bounded.frozen, bounded.executor, bounded.state, {}, bounded.now,
      std::chrono::hours(1), QuerySelectionPolicy::COMPETITION_SENSITIVITY_V3);
    require(bounded_result.status == QuerySelectionStatus::SELECTED && bounded_result.selected_edge,
      "V3 budget fallback did not select a legal edge");
    require(bounded_result.basis == SelectionBasis::V3_DETERMINISTIC_FALLBACK,
      "V3 budget exhaustion did not use explicit fallback");
    require(bounded.context.dp_solver_count <= bounded.context.B_dp,
      "V3 budget fallback exceeded DP budget");

    // No competitor must not dereference an empty competitor sequence.
    CostMatrix single_cost(1U);
    single_cost(0U, 1U) = 1.0;
    Fixture no_competitor(4U, 8U);
    no_competitor.frozen = FrozenDecisionContext(
      no_competitor.identity, 1U, no_competitor.frozen.unified_cost, single_cost, "single-map");
    const auto no_competitor_result = select_next_query(
      no_competitor.context, no_competitor.frozen, no_competitor.executor,
      no_competitor.state, {}, no_competitor.now,
      std::chrono::hours(1), QuerySelectionPolicy::COMPETITION_SENSITIVITY_V3);
    require(no_competitor_result.status == QuerySelectionStatus::SELECTED &&
      no_competitor_result.selected_edge &&
      no_competitor_result.selected_query_role == V3QueryRole::INCUMBENT_SENSITIVITY,
      "V3 no-competitor fallback is invalid");
  } catch (const std::exception & error) {
    std::cerr << "test_tag_ch2_competition_query_policy: " << error.what() << '\n';
    return 1;
  }
  std::cout << "test_tag_ch2_competition_query_policy: PASS\n";
  return 0;
}
