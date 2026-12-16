#include "tag_ch2_ros_adapter/tag_ch2_decision_ros_bridge.hpp"

#include <algorithm>
#include <cmath>

namespace tag_ch2::ros_adapter
{
namespace
{
PlannerIdentity planner_identity(const PlannerConfigurationIdentity & value)
{
  return {value.action_name, value.planner_id, value.use_start,
    value.relevant_configuration_identity, value.configuration_source,
    value.configuration_version};
}

bool valid_planner(const PlannerConfigurationIdentity & value)
{
  return !value.action_name.empty() && !value.planner_id.empty() &&
    !value.relevant_configuration_identity.empty() &&
    !value.configuration_source.empty() && value.configuration_version != 0U;
}

bool geometry_reentry_compatible(const FullCurrencyObservation & observation) noexcept
{
  const auto compatible = [](const auto & frozen, const auto & current) {
      return frozen.has_value() && current.has_value() &&
        frozen->frame_id == current->frame_id &&
        frozen->resolution == current->resolution && frozen->yaw == current->yaw;
    };
  return compatible(observation.frozen_occupancy_geometry,
      observation.current_occupancy_geometry) &&
    compatible(observation.frozen_cost_geometry, observation.current_cost_geometry);
}

bool same_point(const Point2d & left, const Point2d & right)
{
  return left.x == right.x && left.y == right.y;
}

bool identity_matches_snapshot(
  const FrozenSourceIdentity & identity, const JointDecisionSnapshot & snapshot)
{
  if (!snapshot.maps() || !snapshot.batch() || !snapshot.candidate_pool()) {return false;}
  const auto & maps = *snapshot.maps();
  const auto & batch = *snapshot.batch();
  const auto & pool = *snapshot.candidate_pool();
  return identity.joint_snapshot_id == snapshot.snapshot_id() &&
    identity.candidate_pool_snapshot_id == pool.snapshot_id() &&
    identity.map_snapshot_id == maps.snapshot_id && identity.map_epoch == maps.epoch &&
    identity.occupancy_content_version == maps.occupancy->content_version &&
    identity.cost_content_version == maps.cost->content_version &&
    identity.candidate_session_id == batch.metadata.session_id &&
    identity.candidate_batch_id == batch.metadata.batch_id &&
    identity.source_revision == batch.metadata.source_revision &&
    identity.explorer_parameter_fingerprint == batch.metadata.parameter_fingerprint &&
    identity.local_parameter_version == snapshot.local_parameter_version();
}

const JointRelationRisk * find_risk(const JointDecisionSnapshot & snapshot, const Edge & edge)
{
  const auto found = std::find_if(snapshot.relation_risks().begin(),
    snapshot.relation_risks().end(), [&edge](const JointRelationRisk & value) {
      return value.relation.source_node_id == edge.source &&
             value.relation.target_node_id == edge.target;
    });
  return found == snapshot.relation_risks().end() ? nullptr : &*found;
}

FrozenDecisionIdentity risk_identity(
  const RosFrozenDecisionBundle & bundle, const JointRelationRisk & risk)
{
  FrozenDecisionIdentity result;
  const auto & source = bundle.source_identity;
  result.run_id = source.run_id;
  result.decision_id = source.decision_id;
  result.freeze_id = source.freeze_id;
  result.joint_snapshot_id = source.joint_snapshot_id;
  result.candidate_pool_snapshot_id = source.candidate_pool_snapshot_id;
  result.map_snapshot_id = source.map_snapshot_id;
  result.map_epoch = source.map_epoch;
  result.occupancy_content_version = source.occupancy_content_version;
  result.cost_content_version = source.cost_content_version;
  result.candidate_session_id = source.candidate_session_id;
  result.candidate_batch_id = source.candidate_batch_id;
  result.source_revision = source.source_revision;
  result.explorer_parameter_fingerprint = source.explorer_parameter_fingerprint;
  result.local_parameter_version = source.local_parameter_version;
  result.source_node_id = risk.relation.source_node_id;
  result.target_node_id = risk.relation.target_node_id;
  result.start = risk.relation.source_position;
  result.goal = risk.relation.target_position;
  result.frame_id = bundle.joint_snapshot->candidate_pool()->map_frame_id();
  result.planner = bundle.planner_configuration;
  return result;
}

RiskEligibilityStatus unavailable_status(const RiskAdmissionResult & admission)
{
  const auto contains = [&admission](const char * value) {
      return std::find(admission.reasons.begin(), admission.reasons.end(), value) !=
             admission.reasons.end();
    };
  if (contains("age_expired")) {return RiskEligibilityStatus::EXPIRED;}
  if (contains("frozen_identity_mismatch")) {return RiskEligibilityStatus::IDENTITY_MISMATCH;}
  if (contains("risk_invalid")) {return RiskEligibilityStatus::INVALID;}
  return RiskEligibilityStatus::MISSING;
}

LowerCostSummary summarize(const CostMatrix & matrix)
{
  LowerCostSummary result;
  for (std::size_t source = 0U; source < matrix.node_count(); ++source) {
    for (std::size_t target = 0U; target < matrix.node_count(); ++target) {
      if (source == target || !std::isfinite(matrix(source, target))) {continue;}
      result.minimum = std::min(result.minimum, matrix(source, target));
      result.maximum = std::max(result.maximum, matrix(source, target));
      ++result.finite_edge_count;
    }
  }
  return result;
}
}  // namespace

RosFrozenDecisionBuildResult build_ros_frozen_decision_bundle(
  const RosFrozenDecisionRequest & request)
{
  if (!request.joint_snapshot || !request.joint_snapshot->maps() ||
    !request.joint_snapshot->batch() || !request.joint_snapshot->candidate_pool() ||
    request.run_id == 0U || request.decision_id == 0U || request.freeze_id == 0U ||
    request.planning_horizon == 0U || !valid_planner(request.planner))
  {
    return {RosDecisionBridgeStatus::INVALID_ARGUMENT, std::nullopt,
      "complete joint snapshot, lifecycle identity, horizon, and planner identity are required"};
  }
  const auto & snapshot = *request.joint_snapshot;
  const auto & maps = *snapshot.maps();
  const auto & batch = *snapshot.batch();
  const auto & pool = *snapshot.candidate_pool();
  if (pool.candidates().empty()) {
    return {RosDecisionBridgeStatus::EMPTY_CANDIDATE_POOL, std::nullopt,
      "empty candidate pool cannot form an exact-K baseline preview"};
  }
  FrozenSourceIdentity identity;
  identity.run_id = request.run_id;
  identity.decision_id = request.decision_id;
  identity.freeze_id = request.freeze_id;
  identity.joint_snapshot_id = snapshot.snapshot_id();
  identity.candidate_pool_snapshot_id = pool.snapshot_id();
  identity.map_snapshot_id = maps.snapshot_id;
  identity.map_epoch = maps.epoch;
  identity.occupancy_content_version = maps.occupancy->content_version;
  identity.cost_content_version = maps.cost->content_version;
  identity.candidate_session_id = batch.metadata.session_id;
  identity.candidate_batch_id = batch.metadata.batch_id;
  identity.source_revision = batch.metadata.source_revision;
  identity.explorer_parameter_fingerprint = batch.metadata.parameter_fingerprint;
  identity.local_parameter_version = snapshot.local_parameter_version();
  identity.planner = planner_identity(request.planner);

  RosFrozenDecisionBundle bundle;
  bundle.joint_snapshot = request.joint_snapshot;
  bundle.source_identity = std::move(identity);
  bundle.planner_configuration = request.planner;
  bundle.frozen_at = request.frozen_at;
  bundle.candidate_count = pool.candidates().size();
  bundle.configured_horizon = request.planning_horizon;
  bundle.effective_horizon = std::min(request.planning_horizon, bundle.candidate_count);
  bundle.strict_map_association_verified =
    snapshot.map_association().status == SourceAssociationStatus::VERIFIED;
  if (!bundle.strict_map_association_verified) {
    bundle.diagnostics.emplace_back("strict_map_association_not_verified");
  }
  if (!identity_matches_snapshot(bundle.source_identity, snapshot)) {
    return {RosDecisionBridgeStatus::IDENTITY_MISMATCH, std::nullopt,
      "constructed frozen identity does not match the joint snapshot"};
  }
  return {RosDecisionBridgeStatus::VALID, std::move(bundle),
    "read-only ROS frozen decision bundle constructed"};
}

RosCurrencyBridgeResult convert_full_currency(const FullCurrencyObservation & observation,
  bool lightweight_raw_cost_currency_enabled,
  bool rolling_planner_matrix_enabled,
  bool full_plancost_rolling_decision_enabled)
{
  RosCurrencyBridgeResult result;
  result.full = observation;
  result.reasons = observation.reasons;
  result.current = observation.status == FullCurrencyStatus::CURRENT;
  result.risk_observation_usable = observation.status != FullCurrencyStatus::INDETERMINATE;
  result.decision.occupancy_changed = observation.occupancy_changed;
  result.decision.raw_cost_changed = observation.raw_cost_changed;
  result.decision.lightweight_currency_enabled = lightweight_raw_cost_currency_enabled;
  result.decision.lightweight_raw_cost_eligible = lightweight_raw_cost_currency_enabled &&
    lightweight_raw_only_eligible(observation);
  result.decision.rolling_matrix_eligible =
    (rolling_planner_matrix_enabled && rolling_planner_matrix_eligible(observation)) ||
    (full_plancost_rolling_decision_enabled &&
    full_plancost_rolling_content_eligible(observation));
  result.decision.candidate_changed = observation.candidate_changed;
  result.decision.epoch_changed = observation.epoch_changed;
  result.decision.geometry_incompatible = observation.geometry_incompatible;
  result.decision.geometry_reentry_compatible =
    !observation.geometry_incompatible || geometry_reentry_compatible(observation);
  result.decision.endpoints_changed = observation.endpoints_changed;
  result.decision.parameter_changed = observation.explorer_params_changed ||
    observation.local_params_changed;
  result.decision.planner_config_changed = observation.planner_config_changed;
  // D-Fix-2 has no distinct indeterminate/fence dimension. Conservatively
  // block use rather than interpreting an unstable observation as CURRENT.
  result.decision.source_missing = observation.source_missing ||
    observation.status == FullCurrencyStatus::INDETERMINATE || observation.fence_changed;
  if (observation.status == FullCurrencyStatus::INDETERMINATE) {
    result.reasons.emplace_back("indeterminate_not_current");
  }
  return result;
}

bool fresh_input_reentry_eligible(const FullCurrencyObservation & observation) noexcept
{
  const bool formal_map_or_cost_change = observation.occupancy_changed ||
    observation.raw_cost_changed || observation.geometry_incompatible;
  const bool geometry_safe = !observation.geometry_incompatible ||
    geometry_reentry_compatible(observation);
  return observation.status == FullCurrencyStatus::STALE && formal_map_or_cost_change &&
    geometry_safe && !observation.result_invalid && !observation.fence_changed &&
    !observation.epoch_changed && !observation.candidate_changed &&
    !observation.endpoints_changed && !observation.explorer_params_changed &&
    !observation.local_params_changed && !observation.planner_config_changed &&
    !observation.source_missing;
}

bool baseline_currency_eligible(const FullCurrencyObservation & observation) noexcept
{
  return observation.status != FullCurrencyStatus::INDETERMINATE &&
    !observation.occupancy_changed && !observation.epoch_changed &&
    !observation.geometry_incompatible && !observation.candidate_changed &&
    !observation.endpoints_changed && !observation.explorer_params_changed &&
    !observation.local_params_changed && !observation.planner_config_changed &&
    !observation.source_missing && !observation.fence_changed;
}

RosCurrencyBridgeResult observe_ros_decision_currency(
  const RosFrozenDecisionBundle & bundle, const MapSnapshotStore & maps,
  const FrontierBatchStore & candidates, std::uint64_t current_local_parameter_version,
  const PlannerConfigurationIdentity & current_planner)
{
  if (!bundle.joint_snapshot) {
    FullCurrencyObservation missing;
    missing.status = FullCurrencyStatus::INDETERMINATE;
    missing.source_missing = true;
    missing.reasons.emplace_back("missing_frozen_joint_snapshot");
    return convert_full_currency(missing);
  }
  return convert_full_currency(observe_full_currency(*bundle.joint_snapshot, maps, candidates,
    current_local_parameter_version, bundle.planner_configuration, current_planner));
}

RosRiskEligibilityResult build_risk_eligibility(
  const RosFrozenDecisionBundle & bundle, const FullCurrencyObservation & observation,
  SteadyTimePoint use_time, RiskAdmissionConfig config)
{
  RosRiskEligibilityResult result;
  if (!bundle.joint_snapshot || !bundle.joint_snapshot->maps()) {return result;}
  const auto checked_at = std::min(
    bundle.joint_snapshot->maps()->occupancy->received_steady_time,
    bundle.joint_snapshot->maps()->cost->received_steady_time);
  for (const auto & risk : bundle.joint_snapshot->relation_risks()) {
    const Edge edge{risk.relation.source_node_id, risk.relation.target_node_id};
    const auto source = risk_identity(bundle, risk);
    const auto admitted = admit_risk(
      *bundle.joint_snapshot, risk, source, observation, use_time, config);
    RiskEligibility eligibility;
    eligibility.source_identity = bundle.source_identity;
    eligibility.checked_at = checked_at;
    eligibility.max_age = config.max_age;
    if ((admitted.admission == RiskAdmission::ONLINE_ADMISSIBLE ||
      admitted.admission == RiskAdmission::LIGHTWEIGHT_FROZEN_RISK) &&
      admitted.online_risk_score) {
      eligibility.status = RiskEligibilityStatus::VALID;
      eligibility.score = admitted.online_risk_score;
      ++result.valid_count;
    } else {
      eligibility.status = unavailable_status(admitted);
      ++result.unavailable_count;
    }
    result.eligible.emplace(edge, eligibility);
    result.diagnostics.push_back(RosRiskEligibilityDiagnostic{edge, eligibility,
      admitted.admission, admitted.occupancy_age, admitted.costmap_age, admitted.reasons});
  }
  return result;
}

PlannerQueryBuildResult build_frozen_planner_query(
  const RosFrozenDecisionBundle & bundle, const FrozenSourceIdentity & requested_identity,
  const Edge & edge)
{
  if (!bundle.joint_snapshot ||
    !same_frozen_source_identity(bundle.source_identity, requested_identity)) {
    return {PlannerQueryStatus::INVALID_REQUEST, std::nullopt,
      "requested edge identity does not match the frozen bundle"};
  }
  const auto risk = find_risk(*bundle.joint_snapshot, edge);
  if (!risk) {
    return {PlannerQueryStatus::INVALID_REQUEST, std::nullopt,
      "requested directed edge is absent from the frozen joint snapshot"};
  }
  auto result = build_planner_query_request(bundle.joint_snapshot, edge.source, edge.target,
      bundle.planner_configuration.action_name, bundle.planner_configuration.planner_id,
      bundle.planner_configuration.use_start);
  if (result.request &&
    (result.request->action_name != bundle.planner_configuration.action_name ||
    result.request->planner_id != bundle.planner_configuration.planner_id ||
    result.request->use_start != bundle.planner_configuration.use_start ||
    !same_point(result.request->start.position, risk->relation.source_position) ||
    !same_point(result.request->goal.position, risk->relation.target_position)))
  {
    return {PlannerQueryStatus::INVALID_REQUEST, std::nullopt,
      "frozen planner identity or endpoints differ from the query contract"};
  }
  return result;
}

BaselinePreviewResult solve_baseline_preview(
  const RosFrozenDecisionBundle & bundle, const BaselinePreviewConfig & config,
  SteadyTimePoint now)
{
  BaselinePreviewResult result;
  if (!bundle.joint_snapshot || !bundle.joint_snapshot->candidate_pool() ||
    bundle.effective_horizon == 0U ||
    !identity_matches_snapshot(bundle.source_identity, *bundle.joint_snapshot)) {
    result.status = RosDecisionBridgeStatus::IDENTITY_MISMATCH;
    result.reason = "bundle identity or effective horizon is invalid";
    return result;
  }
  DecisionContext context;
  try {
    context = make_decision_context(bundle.source_identity.run_id,
      bundle.source_identity.decision_id, config.query_budget, config.dp_budget,
      config.phase1_alpha, bundle.effective_horizon, config.max_refreezes,
      config.prepare_duration, config.cycle_duration, now);
  } catch (const std::exception & error) {
    result.reason = error.what();
    return result;
  }
  const auto freeze_started = std::chrono::steady_clock::now();
  auto freeze = freeze_decision(context, bundle.source_identity,
    *bundle.joint_snapshot->candidate_pool(), bundle.effective_horizon, now);
  result.freeze_duration = std::chrono::steady_clock::now() - freeze_started;
  if (freeze.status != DecisionOperationStatus::ACCEPTED || !freeze.frozen) {
    result.status = RosDecisionBridgeStatus::FREEZE_REJECTED;
    result.reason = freeze.reason;
    return result;
  }
  DpBudgetExecutor executor(context);
  const auto started = std::chrono::steady_clock::now();
  auto dp = executor.solve_first_target(*freeze.frozen, false, now);
  result.dp_duration = std::chrono::steady_clock::now() - started;
  result.lower_summary = summarize(freeze.frozen->C_lower);
  result.submitted_q = context.submitted_q;
  result.dp_solver_count = context.dp_solver_count;
  result.baseline_dp_count = context.baseline_dp_count;
  result.frozen = std::move(freeze.frozen);
  result.competition = dp.competition;
  if (!dp.competition || !dp.competition->has_exact_k_sequence ||
    dp.competition->selected_sequence.empty()) {
    result.status = RosDecisionBridgeStatus::NO_EXACT_K_SEQUENCE;
    result.reason = "baseline C_lower has no exact-K sequence";
    return result;
  }
  const auto selected = dp.competition->selected_first;
  if (selected >= dp.competition->costs.size() ||
    !std::isfinite(dp.competition->costs[selected])) {
    result.status = RosDecisionBridgeStatus::NO_EXACT_K_SEQUENCE;
    result.reason = "baseline selected objective is not finite";
    return result;
  }
  result.objective = dp.competition->costs[selected];
  result.status = RosDecisionBridgeStatus::VALID;
  result.reason = "BASELINE_PREVIEW_ONLY exact-K result computed from C_lower";
  return result;
}

const char * to_string(RosDecisionBridgeStatus status) noexcept
{
  switch (status) {
    case RosDecisionBridgeStatus::VALID: return "VALID";
    case RosDecisionBridgeStatus::EMPTY_CANDIDATE_POOL: return "EMPTY_CANDIDATE_POOL";
    case RosDecisionBridgeStatus::INVALID_ARGUMENT: return "INVALID_ARGUMENT";
    case RosDecisionBridgeStatus::IDENTITY_MISMATCH: return "IDENTITY_MISMATCH";
    case RosDecisionBridgeStatus::FREEZE_REJECTED: return "FREEZE_REJECTED";
    case RosDecisionBridgeStatus::NO_EXACT_K_SEQUENCE: return "NO_EXACT_K_SEQUENCE";
  }
  return "UNKNOWN";
}

}  // namespace tag_ch2::ros_adapter
