#include "tag_ch2_path_refinement/tag_ch2_online_decision.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <sstream>
#include <tuple>
#include <utility>

namespace tag_ch2
{
namespace
{
void annotate_competition(
  FirstTargetCompetition & competition, const FrozenDecisionContext & frozen)
{
  attach_competition_provenance(
    competition, frozen.source_identity.freeze_id, frozen.matrix_revision,
    frozen.candidate_mapping_identity, frozen.horizon,
    to_string(frozen.unified_cost.profile));
}

bool valid_identity(const FrozenSourceIdentity & identity)
{
  return identity.run_id != 0U && identity.decision_id != 0U && identity.freeze_id != 0U &&
         identity.joint_snapshot_id != 0U && identity.candidate_pool_snapshot_id != 0U &&
         identity.map_snapshot_id != 0U && identity.occupancy_content_version != 0U &&
         identity.cost_content_version != 0U && !identity.candidate_session_id.empty() &&
         identity.candidate_batch_id != 0U && !identity.source_revision.empty() &&
         identity.explorer_parameter_fingerprint != 0U && identity.local_parameter_version != 0U &&
         !identity.planner.action_name.empty() && !identity.planner.planner_id.empty() &&
         !identity.planner.configuration_identity.empty() &&
         !identity.planner.configuration_source.empty() && identity.planner.configuration_version != 0U;
}

bool identity_matches_pool(
  const FrozenSourceIdentity & identity, const CandidatePoolSnapshot & pool)
{
  const auto & metadata = pool.batch_metadata();
  const auto & association = pool.map_association();
  return identity.candidate_pool_snapshot_id == pool.snapshot_id() &&
    identity.candidate_session_id == metadata.session_id &&
    identity.candidate_batch_id == metadata.batch_id &&
    identity.source_revision == metadata.source_revision &&
    identity.explorer_parameter_fingerprint == metadata.parameter_fingerprint &&
    identity.local_parameter_version == pool.parameter_version() &&
    (!association.map_snapshot_id || identity.map_snapshot_id == *association.map_snapshot_id) &&
    (!association.epoch || identity.map_epoch == *association.epoch) &&
    (!association.occupancy_content_version ||
      identity.occupancy_content_version == *association.occupancy_content_version) &&
    (!association.cost_content_version ||
      identity.cost_content_version == *association.cost_content_version);
}

bool finite_nonnegative(double value)
{
  return std::isfinite(value) && value >= 0.0;
}

std::optional<Edge> relation_edge(const DirectedAccessRelation & relation)
{
  if (relation.source_node_id == relation.target_node_id || relation.target_node_id == 0U) {
    return std::nullopt;
  }
  return Edge{relation.source_node_id, relation.target_node_id};
}

CostMatrix build_lower_costs(
  const CandidatePoolSnapshot & pool, const UnifiedCostConfig & config)
{
  CostMatrix lower(pool.candidates().size());
  for (const auto & relation : pool.relations()) {
    const auto edge = relation_edge(relation);
    if (!edge || edge->source > pool.candidates().size() ||
      edge->target > pool.candidates().size()) {
      continue;
    }
    const auto target = std::find_if(pool.candidates().begin(), pool.candidates().end(),
      [&relation](const CandidatePoolEntry & entry) {
        return entry.candidate_id == relation.target_candidate.candidate_id;
      });
    if (target == pool.candidates().end()) {continue;}
    const double value = transform_path_length(
      euclidean_distance(relation.source_position, relation.target_position),
      static_cast<double>(target->candidate.source.frontier_size), config);
    if (finite_nonnegative(value)) {lower(edge->source, edge->target) = value;}
  }
  return lower;
}

bool deadline_reached(const DecisionContext & context, SteadyTimePoint now)
{
  return context.cycle_deadline && now >= *context.cycle_deadline;
}

bool current_frozen_context(
  const DecisionContext & context, const FrozenDecisionContext & frozen)
{
  return context.current_freeze_id != 0U &&
    context.current_freeze_id == frozen.source_identity.freeze_id &&
    context.run_id == frozen.source_identity.run_id &&
    context.decision_id == frozen.source_identity.decision_id;
}

bool new_formal_candidate_batch(
  const FrozenSourceIdentity & previous, const FrozenSourceIdentity & next)
{
  if (previous.candidate_session_id == next.candidate_session_id) {
    return next.candidate_batch_id > previous.candidate_batch_id;
  }
  return previous.candidate_session_id != next.candidate_session_id;
}
}  // namespace

bool same_frozen_source_identity(
  const FrozenSourceIdentity & lhs, const FrozenSourceIdentity & rhs) noexcept
{
  return lhs.run_id == rhs.run_id && lhs.decision_id == rhs.decision_id &&
    lhs.freeze_id == rhs.freeze_id && lhs.joint_snapshot_id == rhs.joint_snapshot_id &&
    lhs.candidate_pool_snapshot_id == rhs.candidate_pool_snapshot_id &&
    lhs.map_snapshot_id == rhs.map_snapshot_id && lhs.map_epoch == rhs.map_epoch &&
    lhs.occupancy_content_version == rhs.occupancy_content_version &&
    lhs.cost_content_version == rhs.cost_content_version &&
    lhs.candidate_session_id == rhs.candidate_session_id &&
    lhs.candidate_batch_id == rhs.candidate_batch_id &&
    lhs.source_revision == rhs.source_revision &&
    lhs.explorer_parameter_fingerprint == rhs.explorer_parameter_fingerprint &&
    lhs.local_parameter_version == rhs.local_parameter_version &&
    lhs.planner.action_name == rhs.planner.action_name &&
    lhs.planner.planner_id == rhs.planner.planner_id &&
    lhs.planner.use_start == rhs.planner.use_start &&
    lhs.planner.configuration_identity == rhs.planner.configuration_identity &&
    lhs.planner.configuration_source == rhs.planner.configuration_source &&
    lhs.planner.configuration_version == rhs.planner.configuration_version;
}

DecisionContext make_decision_context(
  std::uint64_t run_id, std::uint64_t decision_id, std::size_t query_budget,
  std::size_t dp_budget, double phase1_alpha, std::size_t horizon,
  std::size_t max_refreezes, SteadyDuration prepare_duration,
  SteadyDuration cycle_duration, SteadyTimePoint now)
{
  if (run_id == 0U || decision_id == 0U || !std::isfinite(phase1_alpha) ||
    phase1_alpha < 0.0 || phase1_alpha > 1.0 || horizon == 0U ||
    prepare_duration < SteadyDuration::zero() || cycle_duration < SteadyDuration::zero()) {
    throw std::invalid_argument("invalid decision context configuration");
  }
  const auto phase_limit = static_cast<std::size_t>(
    std::ceil(phase1_alpha * static_cast<double>(query_budget)));
  DecisionContext context;
  context.run_id = run_id;
  context.decision_id = decision_id;
  context.B_q = query_budget;
  context.B_dp = dp_budget;
  context.phase1_limit = std::min(horizon, phase_limit);
  context.max_refreezes = max_refreezes;
  context.phase1_alpha = phase1_alpha;
  context.prepare_started = now;
  context.prepare_deadline = now + prepare_duration;
  context.cycle_duration = cycle_duration;
  return context;
}

FrozenDecisionContext::FrozenDecisionContext(
  FrozenSourceIdentity identity, std::size_t horizon,
  UnifiedCostConfig unified_cost, CostMatrix lower_costs,
  std::string candidate_mapping_identity)
: source_identity(std::move(identity)), horizon(horizon),
  unified_cost(std::move(unified_cost)), C_lower(std::move(lower_costs)),
  C_work(C_lower), matrix_revision(0U),
  candidate_mapping_identity(std::move(candidate_mapping_identity))
{
  for (std::size_t source = 0U; source < C_lower.node_count(); ++source) {
    for (std::size_t target = 0U; target < C_lower.node_count(); ++target) {
      if (source != target && std::isfinite(C_lower(source, target))) {
        edge_states.emplace(Edge{source, target},
          EdgeDecisionState{Edge{source, target}, source_identity.freeze_id, false, false,
            AdmissionKind::NO_RESULT, std::nullopt, source_identity, {}, {}, {}});
      }
    }
  }
}

FreezeResult freeze_decision(
  DecisionContext & context, const FrozenSourceIdentity & identity,
  const CandidatePoolSnapshot & pool, std::size_t horizon, SteadyTimePoint now)
{
  if (!valid_identity(identity) || !identity_matches_pool(identity, pool) ||
    identity.run_id != context.run_id ||
    identity.decision_id != context.decision_id || context.current_freeze_id != 0U ||
    context.used_freeze_ids.count(identity.freeze_id) != 0U ||
    now >= context.prepare_deadline || horizon == 0U || horizon > pool.candidates().size() ||
    pool.candidates().size() > 63U) {
    return {DecisionOperationStatus::INVALID_ARGUMENT, std::nullopt,
      "invalid or late first freeze"};
  }
  const auto lower = build_lower_costs(pool, pool.unified_cost());
  std::ostringstream mapping;
  mapping << pool.snapshot_id() << ':' << pool.candidates().size();
  for (const auto & entry : pool.candidates()) {
    mapping << '|' << entry.candidate_id << ':' << entry.candidate.source.source_index;
    if (entry.candidate.source.source_id) {mapping << ':' << *entry.candidate.source.source_id;}
  }
  context.current_freeze_id = identity.freeze_id;
  context.cycle_deadline = now + context.cycle_duration;
  context.last_frozen_source_identity = identity;
  context.used_freeze_ids.insert(identity.freeze_id);
  return {DecisionOperationStatus::ACCEPTED,
    FrozenDecisionContext(identity, horizon, pool.unified_cost(), lower, mapping.str()),
    "initial freeze accepted"};
}

FreezeResult refreeze_decision(
  DecisionContext & context, const FrozenSourceIdentity & identity,
  const CandidatePoolSnapshot & pool, std::size_t horizon, SteadyTimePoint now)
{
  if (context.current_freeze_id == 0U || context.refreeze_count >= context.max_refreezes ||
    identity.freeze_id == context.current_freeze_id || identity.run_id != context.run_id ||
    identity.decision_id != context.decision_id || !valid_identity(identity) ||
    context.used_freeze_ids.count(identity.freeze_id) != 0U ||
    !identity_matches_pool(identity, pool) ||
    !context.last_frozen_source_identity ||
    identity.candidate_pool_snapshot_id ==
    context.last_frozen_source_identity->candidate_pool_snapshot_id ||
    !new_formal_candidate_batch(*context.last_frozen_source_identity, identity) ||
    deadline_reached(context, now) ||
    horizon == 0U || horizon > pool.candidates().size() || pool.candidates().size() > 63U) {
    return {DecisionOperationStatus::REJECTED, std::nullopt, "refreeze rejected"};
  }
  const auto lower = build_lower_costs(pool, pool.unified_cost());
  std::ostringstream mapping;
  mapping << pool.snapshot_id() << ':' << pool.candidates().size();
  for (const auto & entry : pool.candidates()) {
    mapping << '|' << entry.candidate_id << ':' << entry.candidate.source.source_index;
    if (entry.candidate.source.source_id) {mapping << ':' << *entry.candidate.source.source_id;}
  }
  ++context.refreeze_count;
  context.current_freeze_id = identity.freeze_id;
  context.last_frozen_source_identity = identity;
  context.used_freeze_ids.insert(identity.freeze_id);
  return {DecisionOperationStatus::ACCEPTED,
    FrozenDecisionContext(identity, horizon, pool.unified_cost(), lower, mapping.str()),
    "refreeze accepted"};
}

DecisionOperationStatus can_submit_query(
  const DecisionContext & context, const FrozenDecisionContext & frozen,
  const Edge & edge, bool phase1, SteadyTimePoint now)
{
  if (frozen.hard_invalidated) {return DecisionOperationStatus::HARD_INVALID;}
  if (!current_frozen_context(context, frozen)) {return DecisionOperationStatus::REJECTED;}
  const auto found = frozen.edge_states.find(edge);
  if (found == frozen.edge_states.end() || found->second.attempted) {
    return DecisionOperationStatus::REJECTED;
  }
  if (context.submitted_q >= context.B_q || (phase1 && context.phase1_used >= context.phase1_limit)) {
    return DecisionOperationStatus::BUDGET_EXHAUSTED;
  }
  if ((context.current_freeze_id == 0U && now >= context.prepare_deadline) ||
    deadline_reached(context, now)) {
    return DecisionOperationStatus::DEADLINE_EXPIRED;
  }
  return DecisionOperationStatus::ACCEPTED;
}

DecisionOperationStatus record_query_submitted(
  DecisionContext & context, FrozenDecisionContext & frozen,
  const Edge & edge, bool phase1, SteadyTimePoint now)
{
  const auto status = can_submit_query(context, frozen, edge, phase1, now);
  if (status != DecisionOperationStatus::ACCEPTED) {return status;}
  ++context.submitted_q;
  if (phase1) {++context.phase1_used;}
  frozen.edge_states.at(edge).attempted = true;
  return DecisionOperationStatus::ACCEPTED;
}

DecisionOperationStatus apply_admitted_cost(
  FrozenDecisionContext & frozen, const Edge & edge, AdmissionKind kind,
  double cost, SteadyTimePoint completed_at, SteadyTimePoint use_time,
  const FrozenSourceIdentity & source_identity, SteadyDuration max_age)
{
  if (frozen.hard_invalidated || (kind != AdmissionKind::B3_CURRENT &&
    kind != AdmissionKind::ONLINE_ESTIMATE && kind != AdmissionKind::LIGHTWEIGHT_NONCERTIFIED_ESTIMATE) || !finite_nonnegative(cost) ||
    !same_frozen_source_identity(source_identity, frozen.source_identity) ||
    completed_at > use_time || use_time - completed_at < SteadyDuration::zero() ||
    use_time - completed_at > max_age) {
    return frozen.hard_invalidated ? DecisionOperationStatus::HARD_INVALID :
      DecisionOperationStatus::REJECTED;
  }
  const auto found = frozen.edge_states.find(edge);
  if (found == frozen.edge_states.end() || !found->second.attempted ||
    cost + frozen.unified_cost.epsilon <
    frozen.C_lower(edge.source, edge.target)) {
    return DecisionOperationStatus::REJECTED;
  }
  auto & state = found->second;
  const bool matrix_changed = frozen.C_work(edge.source, edge.target) != cost;
  state.admitted = true; state.admission_kind = kind; state.online_cost = cost;
  state.cost_source_identity = source_identity; state.completed_at = completed_at;
  state.last_admission_check_at = use_time; state.rejection_or_revocation_reason.clear();
  if (matrix_changed) {++frozen.matrix_revision; frozen.C_work(edge.source, edge.target) = cost;}
  return DecisionOperationStatus::ACCEPTED;
}

DecisionOperationStatus apply_trusted_explicit_unreachable(
  FrozenDecisionContext & frozen, const Edge & edge,
  const FrozenSourceIdentity & source_identity, const std::string & reason)
{
  if (frozen.hard_invalidated || !same_frozen_source_identity(source_identity, frozen.source_identity)) {
    return frozen.hard_invalidated ? DecisionOperationStatus::HARD_INVALID :
      DecisionOperationStatus::REJECTED;
  }
  const auto found = frozen.edge_states.find(edge);
  if (found == frozen.edge_states.end() || !found->second.attempted) {
    return DecisionOperationStatus::REJECTED;
  }
  auto & state = found->second;
  const bool changed = !std::isinf(frozen.C_work(edge.source, edge.target));
  state.admitted = false;
  state.admission_kind = AdmissionKind::NO_RESULT;
  state.online_cost.reset();
  state.cost_source_identity = source_identity;
  state.rejection_or_revocation_reason = reason;
  if (changed) {
    frozen.C_work(edge.source, edge.target) = kInfinity;
    ++frozen.matrix_revision;
  }
  return DecisionOperationStatus::ACCEPTED;
}

DecisionOperationStatus revoke_admitted_cost(
  FrozenDecisionContext & frozen, const Edge & edge,
  const std::string & reason, SteadyTimePoint now)
{
  const auto found = frozen.edge_states.find(edge);
  if (found == frozen.edge_states.end()) {return DecisionOperationStatus::REJECTED;}
  auto & state = found->second;
  const bool changed = frozen.C_work(edge.source, edge.target) !=
    frozen.C_lower(edge.source, edge.target);
  state.admitted = false; state.admission_kind = AdmissionKind::DIAGNOSTIC_ONLY;
  state.online_cost.reset(); state.last_admission_check_at = now;
  state.rejection_or_revocation_reason = reason;
  frozen.C_work(edge.source, edge.target) = frozen.C_lower(edge.source, edge.target);
  if (changed) {++frozen.matrix_revision;}
  return DecisionOperationStatus::ACCEPTED;
}

std::size_t expire_admitted_costs(
  FrozenDecisionContext & frozen, SteadyTimePoint now,
  SteadyDuration max_age, const std::string & reason)
{
  std::size_t count = 0U;
  for (auto & item : frozen.edge_states) {
    if (item.second.admitted && now >= item.second.completed_at &&
      now - item.second.completed_at > max_age) {
      revoke_admitted_cost(frozen, item.first, reason, now); ++count;
    }
  }
  return count;
}

DecisionOperationStatus mark_hard_invalid(FrozenDecisionContext & frozen, const std::string & reason)
{
  frozen.hard_invalidated = true; frozen.hard_invalidation_reason = reason;
  return DecisionOperationStatus::ACCEPTED;
}

bool DpBudgetExecutor::CacheKey::operator<(const CacheKey & other) const noexcept
{
  return std::tie(run_id, decision_id, freeze_id, matrix_revision, horizon,
    unified_cost.distance_weight, unified_cost.sensor_range, unified_cost.gain_exponent,
    unified_cost.endpoint_policy, unified_cost.start_tolerance, unified_cost.goal_tolerance,
    unified_cost.epsilon, fixed_first_target, calculation_type, edge) <
    std::tie(other.run_id, other.decision_id, other.freeze_id, other.matrix_revision,
    other.horizon, other.unified_cost.distance_weight, other.unified_cost.sensor_range,
    other.unified_cost.gain_exponent, other.unified_cost.endpoint_policy,
    other.unified_cost.start_tolerance, other.unified_cost.goal_tolerance,
    other.unified_cost.epsilon, other.fixed_first_target, other.calculation_type, other.edge);
}

DpExecutionResult DpBudgetExecutor::solve_first_target(
  FrozenDecisionContext & frozen, bool use_working_matrix, SteadyTimePoint now)
{
  if (frozen.hard_invalidated) {return {DpExecutionStatus::HARD_INVALID, std::nullopt, std::nullopt, false};}
  if (!current_frozen_context(context_, frozen)) {
    return {DpExecutionStatus::INVALID_ARGUMENT, std::nullopt, std::nullopt, false};
  }
  const auto type = static_cast<std::uint8_t>(use_working_matrix ? 1U : 0U);
  const CacheKey key{frozen.source_identity.run_id, frozen.source_identity.decision_id,
    frozen.source_identity.freeze_id, use_working_matrix ? frozen.matrix_revision : 0U,
    frozen.horizon, frozen.unified_cost, 0U, type, {}};
  const auto found = cache_.find(key);
  if (found != cache_.end()) {
    ++context_.first_target_cache_hit_count;
    return {DpExecutionStatus::CACHE_HIT, found->second.competition, std::nullopt, !use_working_matrix};
  }
  if (deadline_reached(context_, now)) {
    return {DpExecutionStatus::DEADLINE_EXPIRED, std::nullopt, std::nullopt, !use_working_matrix};
  }
  if (!use_working_matrix) {
    if (context_.baseline_dp_count > 0U) {
      if (context_.dp_solver_count >= context_.B_dp) {
        return {DpExecutionStatus::DP_BUDGET_EXHAUSTED, std::nullopt, std::nullopt, true};
      }
      ++context_.dp_solver_count;
    }
    const auto compute_start = std::chrono::steady_clock::now();
    auto competition = compute_first_target_competition(frozen.C_lower, frozen.horizon);
    annotate_competition(competition, frozen);
    auto result = DpExecutionResult{DpExecutionStatus::COMPUTED,
      std::move(competition), std::nullopt, true};
    context_.baseline_dp_compute_duration += std::chrono::steady_clock::now() - compute_start;
    cache_[key] = result; ++context_.baseline_dp_count;
    return result;
  }
  if (context_.dp_solver_count >= context_.B_dp) {
    return {DpExecutionStatus::DP_BUDGET_EXHAUSTED, std::nullopt, std::nullopt, false};
  }
  const auto compute_start = std::chrono::steady_clock::now();
  auto competition = compute_first_target_competition(frozen.C_work, frozen.horizon);
  annotate_competition(competition, frozen);
  auto result = DpExecutionResult{DpExecutionStatus::COMPUTED,
    std::move(competition), std::nullopt, false};
  context_.working_dp_compute_duration += std::chrono::steady_clock::now() - compute_start;
  ++context_.working_dp_compute_count;
  cache_[key] = result; ++context_.dp_solver_count;
  return result;
}

DpExecutionResult DpBudgetExecutor::evaluate_edge_sensitivity(
  FrozenDecisionContext & frozen, const Edge & edge, SteadyTimePoint now)
{
  if (frozen.hard_invalidated || frozen.edge_states.find(edge) == frozen.edge_states.end()) {
    return {frozen.hard_invalidated ? DpExecutionStatus::HARD_INVALID :
      DpExecutionStatus::INVALID_ARGUMENT, std::nullopt, std::nullopt, false};
  }
  if (!current_frozen_context(context_, frozen)) {
    return {DpExecutionStatus::INVALID_ARGUMENT, std::nullopt, std::nullopt, false};
  }
  const CacheKey key{frozen.source_identity.run_id, frozen.source_identity.decision_id,
    frozen.source_identity.freeze_id, frozen.matrix_revision, frozen.horizon,
    frozen.unified_cost, 0U, 2U, edge};
  const auto found = cache_.find(key);
  if (found != cache_.end()) {
    ++context_.sensitivity_cache_hit_count;
    return {DpExecutionStatus::CACHE_HIT, std::nullopt, found->second.sensitivity, false};
  }
  if (deadline_reached(context_, now)) {
    return {DpExecutionStatus::DEADLINE_EXPIRED, std::nullopt, std::nullopt, false};
  }
  if (context_.dp_solver_count >= context_.B_dp) {
    return {DpExecutionStatus::DP_BUDGET_EXHAUSTED, std::nullopt, std::nullopt, false};
  }
  const auto compute_start = std::chrono::steady_clock::now();
  auto result = DpExecutionResult{DpExecutionStatus::COMPUTED, std::nullopt,
    compute_edge_sensitivity(frozen.C_work, frozen.horizon, edge, frozen.unified_cost.epsilon), false};
  context_.sensitivity_compute_duration += std::chrono::steady_clock::now() - compute_start;
  ++context_.sensitivity_compute_count;
  cache_[key] = result; ++context_.dp_solver_count;
  return result;
}

DpExecutionResult DpBudgetExecutor::evaluate_competitor_structural_importance(
  FrozenDecisionContext & frozen, std::size_t competitor_first, const Edge & edge,
  SteadyTimePoint now)
{
  if (frozen.hard_invalidated || frozen.edge_states.find(edge) == frozen.edge_states.end() ||
    competitor_first == 0U || competitor_first > frozen.C_work.candidate_count()) {
    return {frozen.hard_invalidated ? DpExecutionStatus::HARD_INVALID :
      DpExecutionStatus::INVALID_ARGUMENT, std::nullopt, std::nullopt, false};
  }
  if (!current_frozen_context(context_, frozen)) {
    return {DpExecutionStatus::INVALID_ARGUMENT, std::nullopt, std::nullopt, false};
  }
  const CacheKey key{frozen.source_identity.run_id, frozen.source_identity.decision_id,
    frozen.source_identity.freeze_id, frozen.matrix_revision, frozen.horizon,
    frozen.unified_cost, competitor_first, 3U, edge};
  const auto found = cache_.find(key);
  if (found != cache_.end()) {
    return {DpExecutionStatus::CACHE_HIT, std::nullopt, std::nullopt, false,
      found->second.structural_importance, found->second.structural_has_finite_alternative};
  }
  if (deadline_reached(context_, now)) {
    return {DpExecutionStatus::DEADLINE_EXPIRED, std::nullopt, std::nullopt, false};
  }
  if (context_.dp_solver_count >= context_.B_dp) {
    return {DpExecutionStatus::DP_BUDGET_EXHAUSTED, std::nullopt, std::nullopt, false};
  }

  const auto compute_start = std::chrono::steady_clock::now();
  const double baseline = compute_fixed_first_cost_forward(
    frozen.C_work, frozen.horizon, competitor_first);
  CostMatrix without_edge = frozen.C_work;
  without_edge(edge.source, edge.target) = kInfinity;
  const double without = compute_fixed_first_cost_forward(
    without_edge, frozen.horizon, competitor_first);
  DpExecutionResult result{DpExecutionStatus::COMPUTED, std::nullopt, std::nullopt, false};
  if (std::isfinite(baseline) && std::isfinite(without)) {
    result.structural_importance = std::max(0.0, without - baseline);
    result.structural_has_finite_alternative = true;
  }
  context_.working_dp_compute_duration += std::chrono::steady_clock::now() - compute_start;
  ++context_.working_dp_compute_count;
  cache_[key] = result;
  ++context_.dp_solver_count;
  return result;
}

bool DpBudgetExecutor::has_edge_sensitivity_cache(
  const FrozenDecisionContext & frozen, const Edge & edge) const
{
  if (!current_frozen_context(context_, frozen) ||
    frozen.edge_states.find(edge) == frozen.edge_states.end()) {
    return false;
  }
  const CacheKey key{frozen.source_identity.run_id, frozen.source_identity.decision_id,
    frozen.source_identity.freeze_id, frozen.matrix_revision, frozen.horizon,
    frozen.unified_cost, 0U, 2U, edge};
  return cache_.find(key) != cache_.end();
}

std::optional<FirstTargetCompetition> DpBudgetExecutor::baseline_result(
  const FrozenDecisionContext & frozen) const
{
  if (!current_frozen_context(context_, frozen)) {return std::nullopt;}
  const CacheKey key{frozen.source_identity.run_id, frozen.source_identity.decision_id,
    frozen.source_identity.freeze_id, 0U, frozen.horizon, frozen.unified_cost, 0U, 0U, {}};
  const auto found = cache_.find(key);
  return found == cache_.end() ? std::nullopt : found->second.competition;
}

const char * to_string(DecisionOperationStatus value) noexcept
{
  switch (value) {
    case DecisionOperationStatus::ACCEPTED: return "ACCEPTED";
    case DecisionOperationStatus::REJECTED: return "REJECTED";
    case DecisionOperationStatus::BUDGET_EXHAUSTED: return "BUDGET_EXHAUSTED";
    case DecisionOperationStatus::DEADLINE_EXPIRED: return "DEADLINE_EXPIRED";
    case DecisionOperationStatus::INVALID_ARGUMENT: return "INVALID_ARGUMENT";
    case DecisionOperationStatus::HARD_INVALID: return "HARD_INVALID";
  }
  return "UNKNOWN";
}

const char * to_string(AdmissionKind value) noexcept
{
  switch (value) {
    case AdmissionKind::B3_CURRENT: return "B3_CURRENT";
    case AdmissionKind::ONLINE_ESTIMATE: return "ONLINE_ESTIMATE";
    case AdmissionKind::LIGHTWEIGHT_NONCERTIFIED_ESTIMATE: return "LIGHTWEIGHT_NONCERTIFIED_ESTIMATE";
    case AdmissionKind::DIAGNOSTIC_ONLY: return "DIAGNOSTIC_ONLY";
    case AdmissionKind::NO_RESULT: return "NO_RESULT";
  }
  return "UNKNOWN";
}

const char * to_string(DpExecutionStatus value) noexcept
{
  switch (value) {
    case DpExecutionStatus::COMPUTED: return "COMPUTED";
    case DpExecutionStatus::CACHE_HIT: return "CACHE_HIT";
    case DpExecutionStatus::DP_BUDGET_EXHAUSTED: return "DP_BUDGET_EXHAUSTED";
    case DpExecutionStatus::DEADLINE_EXPIRED: return "DEADLINE_EXPIRED";
    case DpExecutionStatus::INVALID_ARGUMENT: return "INVALID_ARGUMENT";
    case DpExecutionStatus::HARD_INVALID: return "HARD_INVALID";
  }
  return "UNKNOWN";
}
}  // namespace tag_ch2
