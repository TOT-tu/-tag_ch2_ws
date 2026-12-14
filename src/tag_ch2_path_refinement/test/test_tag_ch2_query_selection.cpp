#include "tag_ch2_path_refinement/tag_ch2_query_selection.hpp"

#include <cassert>
#include <algorithm>
#include <chrono>
#include <iostream>
#include <fstream>
#include <map>
#include <string>

using namespace tag_ch2;

namespace
{
CandidatePoolSnapshot make_pool(
  std::uint64_t snapshot_id = 71U, std::uint64_t batch_id = 1U,
  const std::string & session = "session", std::size_t candidate_count = 3U)
{
  CandidatePoolBuildRequest request;
  request.candidate_pool_snapshot_id = snapshot_id;
  request.map_geometry = {30U, 30U, 1.0, {0.0, 0.0}, 0.0};
  request.map_frame_id = "map";
  request.robot_pose = {{2.0, 2.0}, 0.0, "map", 10, "test", 1U};
  request.batch_metadata.source_kind = CandidateSourceKind::SYNTHETIC;
  request.batch_metadata.source_label = "synthetic";
  request.batch_metadata.schema_version = 1U;
  request.batch_metadata.source_revision = "rev";
  request.batch_metadata.session_id = session;
  request.batch_metadata.batch_id = batch_id;
  request.batch_metadata.parameter_fingerprint = 7U;
  request.batch_metadata.processing_mode = CandidateProcessingMode::NORMAL;
  request.batch_metadata.suppression_status = SuppressionFilterStatus::CONFIRMED_FILTERED;
  request.max_candidates = candidate_count;
  request.parameter_version = 9U;
  request.unified_cost = {2.0, 0.0, 1.0, EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED,
    0.0, 0.0, 1.0e-9};
  request.map_association.status = SourceAssociationStatus::NOT_VERIFIED;
  for (std::size_t index = 0U; index < candidate_count; ++index) {
    CandidateInput candidate;
    candidate.source_index = index;
    candidate.centroid = {5.0 + static_cast<double>(index) * 2.0, 5.0};
    candidate.center_point = candidate.centroid;
    candidate.goal_point = candidate.centroid;
    candidate.frontier_size = static_cast<std::int64_t>(4U + index);
    candidate.source_frame_id = "map";
    candidate.source_kind = CandidateSourceKind::SYNTHETIC;
    candidate.processing_mode = CandidateProcessingMode::NORMAL;
    candidate.suppression_status = SuppressionFilterStatus::CONFIRMED_FILTERED;
    request.candidates.push_back(candidate);
  }
  const auto result = build_candidate_pool_snapshot(request);
  assert(result.status == CandidatePoolBuildStatus::VALID && result.snapshot);
  return *result.snapshot;
}

FrozenSourceIdentity identity(
  std::uint64_t pool_id = 71U, std::uint64_t batch_id = 1U,
  const std::string & session = "session", std::uint64_t decision_id = 8U,
  std::uint64_t freeze_id = 9U)
{
  FrozenSourceIdentity value;
  value.run_id = 7U; value.decision_id = decision_id; value.freeze_id = freeze_id;
  value.joint_snapshot_id = 10U; value.candidate_pool_snapshot_id = pool_id;
  value.map_snapshot_id = 11U; value.occupancy_content_version = 12U;
  value.cost_content_version = 13U; value.candidate_session_id = session;
  value.candidate_batch_id = batch_id; value.source_revision = "rev";
  value.explorer_parameter_fingerprint = 7U; value.local_parameter_version = 9U;
  value.planner = {"/compute_path_to_pose", "GridBased", true, "cfg", "test", 1U};
  return value;
}

std::map<Edge, RiskEligibility> risks_for(
  const std::vector<std::size_t> & sequence, const FrozenSourceIdentity & source,
  SteadyTimePoint now, bool omit_last = false, double score = 0.5)
{
  std::map<Edge, RiskEligibility> risks;
  std::size_t source_node = 0U;
  std::size_t index = 0U;
  for (const auto target : sequence) {
    if (!(omit_last && index + 1U == sequence.size())) {
      risks.emplace(Edge{source_node, target}, RiskEligibility{
        RiskEligibilityStatus::VALID, score, source, now, std::chrono::seconds(10)});
    }
    source_node = target;
    ++index;
  }
  return risks;
}

std::map<Edge, RiskEligibility> all_risks(
  const FrozenDecisionContext & frozen, const FrozenSourceIdentity & source,
  SteadyTimePoint now, double score)
{
  std::map<Edge, RiskEligibility> risks;
  for (const auto & item : frozen.edge_states) {
    risks.emplace(item.first, RiskEligibility{
      RiskEligibilityStatus::VALID, score, source, now, std::chrono::seconds(10)});
  }
  return risks;
}

int independent_tier(SensitivityState state)
{
  switch (state) {
    case SensitivityState::STRICT_FLIP: return 0;
    case SensitivityState::TIED: return 1;
    case SensitivityState::TIE_ONLY: return 2;
    case SensitivityState::NO_COMPETITOR: return 3;
    case SensitivityState::NO_FINITE_CRITICAL: return 4;
  }
  return 5;
}

Edge independent_expected(
  const std::vector<QuerySelectionResult::CandidateTrace> & candidates, bool use_risk)
{
  assert(candidates.size() >= 2U);
  auto better = [use_risk](const auto & lhs, const auto & rhs) {
      assert(lhs.sensitivity_state && lhs.sensitivity_score);
      assert(rhs.sensitivity_state && rhs.sensitivity_score);
      const int lhs_tier = independent_tier(*lhs.sensitivity_state);
      const int rhs_tier = independent_tier(*rhs.sensitivity_state);
      if (lhs_tier != rhs_tier) {return lhs_tier < rhs_tier;}
      const double lhs_score = *lhs.sensitivity_score *
        (use_risk ? lhs.risk_score.value() : 1.0);
      const double rhs_score = *rhs.sensitivity_score *
        (use_risk ? rhs.risk_score.value() : 1.0);
      if (lhs_score != rhs_score) {return lhs_score > rhs_score;}
      return lhs.edge < rhs.edge;
    };
  return std::min_element(candidates.begin(), candidates.end(), better)->edge;
}
}

int main()
{
  using Clock = std::chrono::steady_clock;
  const auto t0 = Clock::now();
  const auto pool = make_pool();
  const auto source = identity();
  auto context = make_decision_context(7U, 8U, 5U, 20U, 0.4, 2U, 0U,
    std::chrono::seconds(5), std::chrono::seconds(20), t0);
  auto frozen_result = freeze_decision(context, source, pool, 2U, t0 + std::chrono::seconds(1));
  assert(frozen_result.status == DecisionOperationStatus::ACCEPTED && frozen_result.frozen);
  auto frozen = std::move(*frozen_result.frozen);
  DpBudgetExecutor executor(context);
  QuerySelectionState state;
  std::map<Edge, RiskEligibility> no_risks;

  auto first = select_next_query(context, frozen, executor, state, no_risks,
    t0 + std::chrono::seconds(2));
  assert(first.status == QuerySelectionStatus::SELECTED &&
    first.phase == QuerySelectionPhase::PHASE1 &&
    first.basis == SelectionBasis::PHASE1_SEQUENCE_PREFIX && first.selected_edge);
  assert(context.baseline_dp_count == 1U && context.dp_solver_count == 0U);
  assert(context.submitted_q == 0U && context.phase1_used == 0U);
  const auto first_edge = *first.selected_edge;
  assert(record_query_submitted(context, frozen, first_edge, true,
    t0 + std::chrono::seconds(2)) == DecisionOperationStatus::ACCEPTED);
  assert(apply_admitted_cost(frozen, first_edge, AdmissionKind::ONLINE_ESTIMATE,
    frozen.C_lower(first_edge.source, first_edge.target) + 1.0,
    t0 + std::chrono::seconds(2), t0 + std::chrono::seconds(2) + std::chrono::milliseconds(100),
    source, std::chrono::milliseconds(500)) == DecisionOperationStatus::ACCEPTED);
  auto after_expiry = select_next_query(context, frozen, executor, state, {},
    t0 + std::chrono::seconds(3));
  assert(after_expiry.matrix_revision == frozen.matrix_revision &&
    after_expiry.matrix_revision != first.matrix_revision &&
    after_expiry.status == QuerySelectionStatus::SELECTED);

  auto second = select_next_query(context, frozen, executor, state, no_risks,
    t0 + std::chrono::seconds(3));
  assert(second.status == QuerySelectionStatus::SELECTED && second.phase == QuerySelectionPhase::PHASE1 &&
    second.selected_edge && !(*second.selected_edge == first_edge));
  assert(record_query_submitted(context, frozen, *second.selected_edge, true,
    t0 + std::chrono::seconds(3)) == DecisionOperationStatus::ACCEPTED);
  assert(context.phase1_used == context.phase1_limit && context.submitted_q == 2U);

  auto no_reopt_context = make_decision_context(7U, 38U, 2U, 0U, 0.4, 2U, 0U,
    std::chrono::seconds(5), std::chrono::seconds(20), t0);
  auto no_reopt_source = identity(71U, 1U, "session", 38U, 1U);
  auto no_reopt_freeze = freeze_decision(
    no_reopt_context, no_reopt_source, pool, 2U, t0 + std::chrono::seconds(1));
  assert(no_reopt_freeze.status == DecisionOperationStatus::ACCEPTED && no_reopt_freeze.frozen);
  DpBudgetExecutor no_reopt_executor(no_reopt_context);
  QuerySelectionState no_reopt_state;
  auto no_reopt = select_next_query(no_reopt_context, *no_reopt_freeze.frozen,
    no_reopt_executor, no_reopt_state, {}, t0 + std::chrono::seconds(2));
  assert(no_reopt.status == QuerySelectionStatus::DP_BUDGET_EXHAUSTED &&
    no_reopt_context.baseline_dp_count == 1U && no_reopt_context.dp_solver_count == 0U);

  auto phase2 = select_next_query(context, frozen, executor, state, no_risks,
    t0 + std::chrono::seconds(4));
  assert(phase2.phase == QuerySelectionPhase::PHASE2 &&
    phase2.mode == QuerySelectionMode::SENSITIVITY_ONLY);
  assert(context.submitted_q == 2U && context.phase1_used == 2U);

  const auto risk_pool = make_pool(73U, 3U, "risk", 4U);
  auto risk_context = make_decision_context(7U, 18U, 5U, 20U, 0.0, 3U, 0U,
    std::chrono::seconds(5), std::chrono::seconds(20), t0);
  auto risk_source = source; risk_source.decision_id = 18U;
  risk_source.candidate_pool_snapshot_id = 73U; risk_source.candidate_batch_id = 3U;
  risk_source.candidate_session_id = "risk";
  auto risk_freeze = freeze_decision(risk_context, risk_source, risk_pool, 3U, t0 + std::chrono::seconds(1));
  assert(risk_freeze.status == DecisionOperationStatus::ACCEPTED && risk_freeze.frozen);
  auto risk_frozen = std::move(*risk_freeze.frozen);
  DpBudgetExecutor risk_executor(risk_context);
  QuerySelectionState risk_state;
  auto risk_first = select_next_query(risk_context, risk_frozen, risk_executor, risk_state,
    all_risks(risk_frozen, risk_source, t0 + std::chrono::seconds(2), 0.0),
    t0 + std::chrono::seconds(2));
  assert(risk_first.status == QuerySelectionStatus::SELECTED && risk_first.selected_edge);
  assert(record_query_submitted(risk_context, risk_frozen, *risk_first.selected_edge, false,
    t0 + std::chrono::seconds(2)) == DecisionOperationStatus::ACCEPTED);
  auto ranked_risks = all_risks(
    risk_frozen, risk_source, t0 + std::chrono::seconds(3), 0.2);
  for (auto & item : ranked_risks) {
    if (item.first.target == 3U) {item.second.score = 0.9;}
  }
  auto risk_second = select_next_query(risk_context, risk_frozen, risk_executor, risk_state,
    ranked_risks,
    t0 + std::chrono::seconds(3));
  assert(risk_second.mode == QuerySelectionMode::RISK_SENSITIVITY);
  assert(risk_second.phase == QuerySelectionPhase::PHASE2 && risk_second.candidate_trace.size() >= 2U);
  assert(std::all_of(risk_second.candidate_trace.begin(), risk_second.candidate_trace.end(),
    [](const auto & item) {
      return item.risk_valid && item.risk_score && *item.risk_score > 0.0 &&
             item.sensitivity_evaluated && item.sensitivity_state &&
             item.sensitivity_score && *item.sensitivity_score > 0.0;
    }));
  assert(risk_second.candidate_trace[0].sensitivity_state ==
    risk_second.candidate_trace[1].sensitivity_state);
  const auto expected_risk_edge = independent_expected(risk_second.candidate_trace, true);
  assert(risk_second.selected_edge && *risk_second.selected_edge == expected_risk_edge);
  assert(risk_context.submitted_q == 1U);

  // An invalid risk entry outside the current phase-2 candidate set must not
  // downgrade the current decision cycle.  The input is changed after the
  // first production selection, while the same frozen context/state is kept.
  auto noncandidate_context = make_decision_context(7U, 181U, 5U, 20U, 0.0, 3U, 0U,
    std::chrono::seconds(5), std::chrono::seconds(20), t0);
  auto noncandidate_source = risk_source; noncandidate_source.decision_id = 181U;
  auto noncandidate_freeze = freeze_decision(
    noncandidate_context, noncandidate_source, risk_pool, 3U, t0 + std::chrono::seconds(1));
  assert(noncandidate_freeze.status == DecisionOperationStatus::ACCEPTED &&
    noncandidate_freeze.frozen);
  auto noncandidate_frozen = std::move(*noncandidate_freeze.frozen);
  DpBudgetExecutor noncandidate_executor(noncandidate_context);
  QuerySelectionState noncandidate_state;
  const auto all_noncandidate_risks = all_risks(
    noncandidate_frozen, noncandidate_source, t0 + std::chrono::seconds(2), 0.2);
  const auto noncandidate_first = select_next_query(
    noncandidate_context, noncandidate_frozen, noncandidate_executor, noncandidate_state,
    all_noncandidate_risks, t0 + std::chrono::seconds(2));
  assert(noncandidate_first.status == QuerySelectionStatus::SELECTED &&
    noncandidate_first.selected_edge && noncandidate_first.mode == QuerySelectionMode::RISK_SENSITIVITY);
  assert(record_query_submitted(noncandidate_context, noncandidate_frozen,
    *noncandidate_first.selected_edge, false, t0 + std::chrono::seconds(2)) ==
    DecisionOperationStatus::ACCEPTED);
  assert(apply_admitted_cost(noncandidate_frozen, *noncandidate_first.selected_edge,
    AdmissionKind::ONLINE_ESTIMATE,
    noncandidate_frozen.C_lower(noncandidate_first.selected_edge->source,
      noncandidate_first.selected_edge->target) + 1.0, t0 + std::chrono::seconds(2),
    t0 + std::chrono::seconds(2) + std::chrono::milliseconds(100), noncandidate_source,
    std::chrono::milliseconds(500)) == DecisionOperationStatus::ACCEPTED);
  const auto noncandidate_baseline = select_next_query(
    noncandidate_context, noncandidate_frozen, noncandidate_executor, noncandidate_state,
    all_noncandidate_risks, t0 + std::chrono::seconds(3));
  assert(noncandidate_baseline.mode == QuerySelectionMode::RISK_SENSITIVITY);
  auto noncandidate_risks = all_noncandidate_risks;
  Edge deliberately_non_candidate{};
  bool found_non_candidate = false;
  for (const auto & item : noncandidate_frozen.edge_states) {
    const bool is_candidate = std::any_of(noncandidate_baseline.candidate_trace.begin(),
      noncandidate_baseline.candidate_trace.end(), [&](const auto & trace) {return trace.edge == item.first;});
    if (!is_candidate) {deliberately_non_candidate = item.first; found_non_candidate = true; break;}
  }
  assert(found_non_candidate);
  noncandidate_risks = all_noncandidate_risks;
  noncandidate_risks.erase(deliberately_non_candidate);
  // The chosen edge is only an initial phase-2 prefix; the next selection
  // observes the missing entry only if that edge is actually a candidate.
  const auto noncandidate_second = select_next_query(
    noncandidate_context, noncandidate_frozen, noncandidate_executor, noncandidate_state,
    noncandidate_risks, t0 + std::chrono::seconds(3));
  assert(noncandidate_second.mode == QuerySelectionMode::RISK_SENSITIVITY);
  assert(std::all_of(noncandidate_second.candidate_trace.begin(),
    noncandidate_second.candidate_trace.end(), [](const auto & item) {return item.risk_valid;}));

  auto flipped_context = make_decision_context(7U, 19U, 5U, 20U, 0.0, 3U, 0U,
    std::chrono::seconds(5), std::chrono::seconds(20), t0);
  auto flipped_source = risk_source; flipped_source.decision_id = 19U;
  auto flipped_freeze_result = freeze_decision(
    flipped_context, flipped_source, risk_pool, 3U, t0 + std::chrono::seconds(1));
  assert(flipped_freeze_result.status == DecisionOperationStatus::ACCEPTED &&
    flipped_freeze_result.frozen);
  auto flipped_frozen = std::move(*flipped_freeze_result.frozen);
  assert(record_query_submitted(flipped_context, flipped_frozen, *risk_first.selected_edge, false,
    t0 + std::chrono::seconds(2)) == DecisionOperationStatus::ACCEPTED);
  auto flipped_risks = all_risks(
    flipped_frozen, flipped_source, t0 + std::chrono::seconds(3), 0.2);
  for (auto & item : flipped_risks) {
    if (item.first.target == 3U) {item.second.score = 0.9;}
    if (item.first.target == 4U) {item.second.score = 0.01;}
  }
  DpBudgetExecutor flipped_executor(flipped_context);
  QuerySelectionState flipped_state;
  const auto flipped = select_next_query(flipped_context, flipped_frozen, flipped_executor,
    flipped_state, flipped_risks, t0 + std::chrono::seconds(3));
  assert(flipped.mode == QuerySelectionMode::RISK_SENSITIVITY &&
    flipped.candidate_trace.size() == risk_second.candidate_trace.size());
  const auto expected_flipped_edge = independent_expected(flipped.candidate_trace, true);
  assert(flipped.selected_edge && *flipped.selected_edge == expected_flipped_edge &&
    !(*flipped.selected_edge == *risk_second.selected_edge));

  auto stale_risk = risks_for(risk_first.current_selected_sequence, risk_source,
    t0 + std::chrono::seconds(3), true);
  auto degraded = select_next_query(risk_context, risk_frozen, risk_executor, risk_state,
    stale_risk, t0 + std::chrono::seconds(4));
  assert(degraded.mode != QuerySelectionMode::RISK_SENSITIVITY);
  assert(degraded.mode == QuerySelectionMode::SENSITIVITY_ONLY);
  assert(degraded.candidate_trace.size() >= 2U && degraded.selected_edge);
  assert(std::any_of(degraded.candidate_trace.begin(), degraded.candidate_trace.end(),
    [](const auto & item) {return !item.risk_valid;}));
  assert(std::all_of(degraded.candidate_trace.begin(), degraded.candidate_trace.end(),
    [](const auto & item) {return item.sensitivity_evaluated && item.sensitivity_state &&
      item.sensitivity_score;}));
  const auto expected_sensitivity_edge = independent_expected(degraded.candidate_trace, false);
  assert(*degraded.selected_edge == expected_sensitivity_edge);
  {
    std::ofstream evidence("tag_ch2_dfix_3_3_a_selection_cases.json", std::ios::trunc);
    const auto write_edge = [&evidence](const Edge & edge) {
        evidence << "{\"source\":" << edge.source << ",\"target\":" << edge.target << '}';
      };
    const auto write_candidates = [&evidence, &write_edge](const auto & candidates) {
        evidence << '[';
        for (std::size_t i = 0U; i < candidates.size(); ++i) {
          if (i) {evidence << ',';}
          const auto & item = candidates[i]; evidence << "{\"edge\":"; write_edge(item.edge);
          evidence << ",\"risk_score\":";
          if (item.risk_score) {evidence << *item.risk_score;} else {evidence << "null";}
          evidence << ",\"sensitivity_state\":\"" << to_string(*item.sensitivity_state)
            << "\",\"sensitivity_score\":" << *item.sensitivity_score
            << ",\"priority_tier\":" << *item.priority_tier << ",\"priority_score\":";
          if (item.priority_score) {evidence << *item.priority_score;} else {evidence << "null";}
          evidence << '}';
        }
        evidence << ']';
      };
    evidence << "{\"A3-R\":{\"phase2_reached\":true,\"risk_sensitivity\":true,"
      "\"ranking_verified\":true,\"risk_flip_verified\":true,\"candidate_edges\":";
    write_candidates(risk_second.candidate_trace);
    evidence << ",\"expected_edge\":"; write_edge(expected_risk_edge);
    evidence << ",\"selected_edge\":"; write_edge(*risk_second.selected_edge);
    evidence << ",\"flipped_expected_edge\":"; write_edge(expected_flipped_edge);
    evidence << ",\"flipped_selected_edge\":"; write_edge(*flipped.selected_edge);
    evidence << "},\"A3-S\":{\"phase2_reached\":true,\"sensitivity_only\":true,"
      "\"ranking_verified\":true,\"missing_risk_preserved\":true,\"candidate_edges\":";
    write_candidates(degraded.candidate_trace);
    evidence << ",\"expected_edge\":"; write_edge(expected_sensitivity_edge);
    evidence << ",\"selected_edge\":"; write_edge(*degraded.selected_edge);
    evidence << "}}\n";
  }

  risk_context.B_dp = risk_context.dp_solver_count + 1U;
  auto cached_only = select_next_query(risk_context, risk_frozen, risk_executor, risk_state,
    all_risks(risk_frozen, risk_source, t0 + std::chrono::seconds(5), 0.0),
    t0 + std::chrono::seconds(5));
  assert(cached_only.status == QuerySelectionStatus::SELECTED ||
    cached_only.status == QuerySelectionStatus::NO_CANDIDATE);
  assert(cached_only.mode == QuerySelectionMode::SENSITIVITY_ONLY);

  auto fallback_context = make_decision_context(7U, 48U, 2U, 1U, 0.0, 2U, 0U,
    std::chrono::seconds(5), std::chrono::seconds(20), t0);
  auto fallback_source = identity(71U, 1U, "session", 48U, 1U);
  auto fallback_freeze = freeze_decision(
    fallback_context, fallback_source, pool, 2U, t0 + std::chrono::seconds(1));
  assert(fallback_freeze.status == DecisionOperationStatus::ACCEPTED && fallback_freeze.frozen);
  DpBudgetExecutor fallback_executor(fallback_context);
  QuerySelectionState fallback_state;
  auto fallback = select_next_query(fallback_context, *fallback_freeze.frozen,
    fallback_executor, fallback_state,
    all_risks(*fallback_freeze.frozen, fallback_source, t0 + std::chrono::seconds(2), 0.0),
    t0 + std::chrono::seconds(2));
  assert(fallback.status == QuerySelectionStatus::SELECTED &&
    fallback.mode == QuerySelectionMode::RISK_SENSITIVITY &&
    fallback.basis == SelectionBasis::DETERMINISTIC_BUDGET_FALLBACK);

  auto reset_context = make_decision_context(7U, 58U, 2U, 10U, 0.0, 2U, 1U,
    std::chrono::seconds(5), std::chrono::seconds(20), t0);
  auto reset_source = identity(71U, 1U, "session", 58U, 1U);
  auto reset_freeze = freeze_decision(
    reset_context, reset_source, pool, 2U, t0 + std::chrono::seconds(1));
  assert(reset_freeze.status == DecisionOperationStatus::ACCEPTED && reset_freeze.frozen);
  auto reset_frozen = std::move(*reset_freeze.frozen);
  DpBudgetExecutor reset_executor(reset_context);
  QuerySelectionState reset_state;
  auto reset_degraded = select_next_query(
    reset_context, reset_frozen, reset_executor, reset_state, {}, t0 + std::chrono::seconds(2));
  assert(reset_degraded.mode == QuerySelectionMode::SENSITIVITY_ONLY);
  const auto reset_pool = make_pool(72U, 2U, "session");
  auto reset_identity = identity(72U, 2U, "session", 58U, 10U);
  auto reset_result = refreeze_decision(
    reset_context, reset_identity, reset_pool, 2U, t0 + std::chrono::seconds(3));
  assert(reset_result.status == DecisionOperationStatus::ACCEPTED && reset_result.frozen);
  auto reset_risks = all_risks(*reset_result.frozen, reset_identity,
    t0 + std::chrono::seconds(4), 0.0);
  auto reset_selected = select_next_query(
    reset_context, *reset_result.frozen, reset_executor, reset_state, reset_risks,
    t0 + std::chrono::seconds(4));
  assert(reset_selected.mode == QuerySelectionMode::RISK_SENSITIVITY);

  auto deadline_context = make_decision_context(7U, 28U, 2U, 20U, 0.0, 2U, 0U,
    std::chrono::seconds(5), std::chrono::seconds(2), t0);
  auto deadline_source = source; deadline_source.decision_id = 28U;
  auto deadline_freeze = freeze_decision(
    deadline_context, deadline_source, pool, 2U, t0 + std::chrono::seconds(1));
  assert(deadline_freeze.status == DecisionOperationStatus::ACCEPTED && deadline_freeze.frozen);
  DpBudgetExecutor deadline_executor(deadline_context);
  QuerySelectionState deadline_state;
  auto expired = select_next_query(deadline_context, *deadline_freeze.frozen,
    deadline_executor, deadline_state, {}, t0 + std::chrono::seconds(3));
  assert(expired.status == QuerySelectionStatus::DEADLINE_EXPIRED);
  assert(deadline_context.submitted_q == 0U && deadline_context.dp_solver_count == 0U);

  auto paper_context = make_decision_context(7U, 128U, 2U, 32U, 0.4, 2U, 0U,
    std::chrono::seconds(5), std::chrono::seconds(20), t0);
  auto paper_source = identity(71U, 1U, "session", 128U, 1U);
  auto paper_freeze = freeze_decision(
    paper_context, paper_source, pool, 2U, t0 + std::chrono::seconds(1));
  assert(paper_freeze.status == DecisionOperationStatus::ACCEPTED && paper_freeze.frozen);
  auto paper_frozen = std::move(*paper_freeze.frozen);
  DpBudgetExecutor paper_executor(paper_context);
  QuerySelectionState paper_state;
  const auto paper = select_next_query(
    paper_context, paper_frozen, paper_executor, paper_state,
    all_risks(paper_frozen, paper_source, t0 + std::chrono::seconds(2), 0.5),
    t0 + std::chrono::seconds(2), std::chrono::milliseconds(500),
    QuerySelectionPolicy::PAPER_LAYERED_OURS_V2);
  assert(paper.status == QuerySelectionStatus::SELECTED &&
    paper.phase == QuerySelectionPhase::PHASE2 && paper.candidate_trace.size() > 2U);

  // B2-T1: a tied/intermediate layer is ordered by risk, not by the legacy
  // sensitivity score or edge order.
  auto tied_context = make_decision_context(7U, 129U, 2U, 32U, 0.4, 2U, 0U,
    std::chrono::seconds(5), std::chrono::seconds(20), t0);
  auto tied_source = identity(71U, 1U, "session", 129U, 1U);
  auto tied_freeze = freeze_decision(
    tied_context, tied_source, pool, 2U, t0 + std::chrono::seconds(1));
  assert(tied_freeze.status == DecisionOperationStatus::ACCEPTED && tied_freeze.frozen);
  auto tied_frozen = std::move(*tied_freeze.frozen);
  for (std::size_t source_node = 0U; source_node <= 3U; ++source_node) {
    for (std::size_t target_node = 1U; target_node <= 3U; ++target_node) {
      if (source_node != target_node) {
        tied_frozen.C_lower(source_node, target_node) = 1.0;
        tied_frozen.C_work(source_node, target_node) = 1.0;
      }
    }
  }
  DpBudgetExecutor tied_executor(tied_context);
  QuerySelectionState tied_state;
  auto tied_risks = all_risks(tied_frozen, tied_source, t0 + std::chrono::seconds(2), 0.01);
  tied_risks.at({0U, 3U}).score = 0.99;
  const auto tied_selection = select_next_query(
    tied_context, tied_frozen, tied_executor, tied_state, tied_risks,
    t0 + std::chrono::seconds(2), std::chrono::milliseconds(500),
    QuerySelectionPolicy::PAPER_LAYERED_OURS_V2);
  assert(tied_selection.status == QuerySelectionStatus::SELECTED &&
    tied_selection.selected_edge && *tied_selection.selected_edge == (Edge{0U, 3U}));
  assert(tied_selection.selected_edge && tied_selection.basis ==
    SelectionBasis::PAPER_LAYERED_RISK_SENSITIVITY);
  assert(tied_selection.sensitivity && tied_selection.sensitivity->state == SensitivityState::TIED);

  // B2-T2: after removing the incumbent first-target edge, two no-finite-
  // critical candidates are still ordered by their valid risk values.
  auto no_finite_context = make_decision_context(7U, 130U, 2U, 32U, 0.4, 1U, 0U,
    std::chrono::seconds(5), std::chrono::seconds(20), t0);
  auto no_finite_source = identity(71U, 1U, "session", 130U, 1U);
  auto no_finite_freeze = freeze_decision(
    no_finite_context, no_finite_source, pool, 1U, t0 + std::chrono::seconds(1));
  assert(no_finite_freeze.status == DecisionOperationStatus::ACCEPTED && no_finite_freeze.frozen);
  auto no_finite_frozen = std::move(*no_finite_freeze.frozen);
  for (std::size_t source_node = 0U; source_node <= 3U; ++source_node) {
    for (std::size_t target_node = 1U; target_node <= 3U; ++target_node) {
      if (source_node != target_node) {
        no_finite_frozen.C_lower(source_node, target_node) = 10.0;
        no_finite_frozen.C_work(source_node, target_node) = 10.0;
      }
    }
  }
  no_finite_frozen.C_lower(0U, 1U) = 1.0;
  no_finite_frozen.C_work(0U, 1U) = 1.0;
  no_finite_frozen.C_lower(0U, 2U) = 10.0;
  no_finite_frozen.C_work(0U, 2U) = 10.0;
  no_finite_frozen.C_lower(0U, 3U) = 11.0;
  no_finite_frozen.C_work(0U, 3U) = 11.0;
  assert(record_query_submitted(no_finite_context, no_finite_frozen, {0U, 1U}, false,
    t0 + std::chrono::seconds(2)) == DecisionOperationStatus::ACCEPTED);
  DpBudgetExecutor no_finite_executor(no_finite_context);
  QuerySelectionState no_finite_state;
  auto no_finite_risks = all_risks(
    no_finite_frozen, no_finite_source, t0 + std::chrono::seconds(2), 0.01);
  no_finite_risks.at({0U, 3U}).score = 0.99;
  const auto no_finite_selection = select_next_query(
    no_finite_context, no_finite_frozen, no_finite_executor, no_finite_state, no_finite_risks,
    t0 + std::chrono::seconds(2), std::chrono::milliseconds(500),
    QuerySelectionPolicy::PAPER_LAYERED_OURS_V2);
  assert(no_finite_selection.status == QuerySelectionStatus::SELECTED &&
    no_finite_selection.selected_edge && *no_finite_selection.selected_edge == (Edge{0U, 3U}));
  assert(no_finite_selection.sensitivity && no_finite_selection.sensitivity->state ==
    SensitivityState::NO_FINITE_CRITICAL);

  std::cout << "D-Fix-2.2 query selection tests passed\n"
    << "paper_layered_L2_risk_order PASS\n"
    << "paper_layered_L3_risk_order PASS\n"
    << "risk_downgrade_persistence PASS\n"
    << "noncandidate_invalidity_no_trigger PASS\n";
}
