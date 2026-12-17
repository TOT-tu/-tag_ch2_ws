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

RollingGeometry to_rolling_geometry(const CurrencyGeometryObservation & geometry) noexcept
{
  return RollingGeometry{
    geometry.width, geometry.height, geometry.resolution,
    geometry.origin_x, geometry.origin_y, geometry.yaw, geometry.frame_id};
}

bool legacy_has_reason_token(const std::string & reason, const std::string & token)
{
  std::size_t offset = reason.find(token);
  while (offset != std::string::npos) {
    const bool left_boundary = offset == 0U || reason[offset - 1U] == ':' ||
      reason[offset - 1U] == '(' || reason[offset - 1U] == ' ';
    const std::size_t end = offset + token.size();
    const bool right_boundary = end == reason.size() || reason[end] == ':' ||
      reason[end] == ')' || reason[end] == ' ';
    if (left_boundary && right_boundary) {return true;}
    offset = reason.find(token, offset + 1U);
  }
  return false;
}

bool legacy_refresh_reason(const std::string & reason)
{
  return legacy_has_reason_token(reason, "INPUT_REFRESH_REQUIRED") ||
    legacy_has_reason_token(reason, "RECOVERABLE_RAW_COST_CHANGE") ||
    legacy_has_reason_token(reason, "INITIAL_CURRENCY_INPUT_REFRESH_REQUIRED");
}

std::uint8_t map_full_plancost_status_enum(FullPlancostDecisionStatus status) noexcept
{
  using ResultMsg = frontier_exploration_ros2::msg::TagCh2DecisionResult;
  switch (status) {
    case FullPlancostDecisionStatus::DECISION_SELECTED:
      return ResultMsg::FULL_STATUS_DECISION_SELECTED;
    case FullPlancostDecisionStatus::MAP_REBUILD_REQUIRED:
      return ResultMsg::FULL_STATUS_MAP_REBUILD_REQUIRED;
    case FullPlancostDecisionStatus::PLANNER_TEMPORARY_FAILURE:
      return ResultMsg::FULL_STATUS_PLANNER_TEMPORARY_FAILURE;
    case FullPlancostDecisionStatus::PARTIAL_MATRIX_UNUSABLE:
      return ResultMsg::FULL_STATUS_PARTIAL_MATRIX_UNUSABLE;
    case FullPlancostDecisionStatus::NO_SAFE_TARGET:
      return ResultMsg::FULL_STATUS_NO_SAFE_TARGET;
    case FullPlancostDecisionStatus::SAFETY_BLOCKED:
      return ResultMsg::FULL_STATUS_SAFETY_BLOCKED;
    case FullPlancostDecisionStatus::RESOURCE_EXHAUSTED:
      return ResultMsg::FULL_STATUS_RESOURCE_EXHAUSTED;
  }
  return ResultMsg::FULL_STATUS_SAFETY_BLOCKED;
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
  result.decision.frame_incompatible = observation.frame_incompatible;
  result.decision.geometry_incompatible = observation.geometry_incompatible;
  result.decision.geometry_reentry_compatible =
    !observation.geometry_incompatible || geometry_reentry_compatible(observation);
  result.decision.endpoints_changed = observation.endpoints_changed;
  result.decision.parameter_changed = observation.explorer_params_changed ||
    observation.local_params_changed;
  result.decision.planner_config_changed = observation.planner_config_changed;
  if (observation.frozen_occupancy_geometry) {
    result.decision.frozen_occupancy_geometry = to_rolling_geometry(*observation.frozen_occupancy_geometry);
  }
  if (observation.current_occupancy_geometry) {
    result.decision.current_occupancy_geometry = to_rolling_geometry(*observation.current_occupancy_geometry);
  }
  if (observation.frozen_cost_geometry) {
    result.decision.frozen_cost_geometry = to_rolling_geometry(*observation.frozen_cost_geometry);
  }
  if (observation.current_cost_geometry) {
    result.decision.current_cost_geometry = to_rolling_geometry(*observation.current_cost_geometry);
  }
  result.decision.frozen_occupancy_content_version = observation.frozen_occupancy_content;
  result.decision.current_occupancy_content_version = observation.current_occupancy_content;
  result.decision.frozen_cost_content_version = observation.frozen_cost_content;
  result.decision.current_cost_content_version = observation.current_cost_content;
  result.decision.frozen_epoch = observation.frozen_epoch;
  result.decision.current_epoch = observation.after_epoch;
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

RollingDecisionValidity to_rolling_decision_validity(
  const FullCurrencyObservation & observation) noexcept
{
  const auto converted = convert_full_currency(observation, false, true, true);
  RollingGeometry fallback;
  if (observation.frozen_occupancy_geometry) {
    fallback = to_rolling_geometry(*observation.frozen_occupancy_geometry);
  } else if (observation.frozen_cost_geometry) {
    fallback = to_rolling_geometry(*observation.frozen_cost_geometry);
  }
  auto validity = tag_ch2::to_rolling_decision_validity(
    converted.decision, fallback, observation.before_cost_content);
  validity.source_present = validity.source_present && !observation.fence_changed &&
    observation.status != FullCurrencyStatus::INDETERMINATE;
  return validity;
}

frontier_exploration_ros2::msg::TagCh2DecisionResult populate_tag_ch2_decision_result_message(
  const frontier_exploration_ros2::msg::TagCh2DecisionRequest & request,
  const std::optional<DecisionResult> & result,
  const std::string & worker_error,
  const std::optional<RosFrozenDecisionBundle> & active_bundle,
  bool oracle_idle,
  bool full_plancost_mode)
{
  using ResultMsg = frontier_exploration_ros2::msg::TagCh2DecisionResult;
  ResultMsg message;
  message.session_id = request.session_id;
  message.decision_id = request.decision_id;
  message.batch_id = request.batch_id;
  message.baseline_fallback = request.request_mode ==
    frontier_exploration_ros2::msg::TagCh2DecisionRequest::REQUEST_MODE_BASELINE_FALLBACK;
  message.query_cleanup_confirmed = result.has_value() &&
    result->selection_status != DecisionSelectionStatus::QUERY_CLEANUP_UNCONFIRMED &&
    oracle_idle;
  if (full_plancost_mode && message.baseline_fallback) {
    message.status = ResultMsg::STATUS_NO_VALID_DECISION;
    message.full_plancost_status = ResultMsg::FULL_STATUS_SAFETY_BLOCKED;
    message.reason = "BASELINE_FALLBACK_FORBIDDEN_IN_FULL_PLANCOST";
    return message;
  }
  if (!result) {
    message.status = ResultMsg::STATUS_NO_VALID_DECISION;
    message.full_plancost_status = full_plancost_mode ?
      ResultMsg::FULL_STATUS_SAFETY_BLOCKED : ResultMsg::FULL_STATUS_UNSPECIFIED;
    message.reason = worker_error.empty() ? "NO_VALID_DECISION" : worker_error;
    return message;
  }
  switch (result->selection_status) {
    case DecisionSelectionStatus::ONLINE_SELECTED: message.status = ResultMsg::STATUS_ONLINE_SELECTED; break;
    case DecisionSelectionStatus::FALLBACK_SELECTED: message.status = ResultMsg::STATUS_FALLBACK_SELECTED; break;
    case DecisionSelectionStatus::RESTART_REQUIRED: message.status = ResultMsg::STATUS_RESTART_REQUIRED; break;
    case DecisionSelectionStatus::QUERY_CLEANUP_UNCONFIRMED: message.status = ResultMsg::STATUS_QUERY_CLEANUP_UNCONFIRMED; break;
    default: message.status = ResultMsg::STATUS_NO_VALID_DECISION; break;
  }
  message.reason = std::string(to_string(result->stop_reason)) + ":" + to_string(result->terminal_stage) +
    (result->reason.empty() ? "" : (":" + result->reason));

  if (full_plancost_mode) {
    if (result->full_plancost_status) {
      message.full_plancost_status = map_full_plancost_status_enum(*result->full_plancost_status);
    } else {
      message.full_plancost_status = ResultMsg::FULL_STATUS_SAFETY_BLOCKED;
    }
    if (!message.query_cleanup_confirmed) {
      message.full_plancost_status = ResultMsg::FULL_STATUS_SAFETY_BLOCKED;
      message.decision_reason_code = ResultMsg::REASON_QUERY_CLEANUP_UNCONFIRMED;
    } else if (message.full_plancost_status == ResultMsg::FULL_STATUS_PARTIAL_MATRIX_UNUSABLE) {
      message.decision_reason_code = ResultMsg::REASON_PARTIAL_MATRIX_UNUSABLE;
    } else if (message.full_plancost_status == ResultMsg::FULL_STATUS_MAP_REBUILD_REQUIRED) {
      message.decision_reason_code = ResultMsg::REASON_CURRENCY_INPUT_REFRESH;
    }
  } else {
    if (result->matrix_query_status == "PARTIAL_MATRIX_UNUSABLE" ||
      result->reason.rfind("PARTIAL_MATRIX_UNUSABLE:", 0U) == 0U)
    {
      message.decision_reason_code = ResultMsg::REASON_PARTIAL_MATRIX_UNUSABLE;
    } else if (result->selection_status == DecisionSelectionStatus::QUERY_CLEANUP_UNCONFIRMED) {
      message.decision_reason_code = ResultMsg::REASON_QUERY_CLEANUP_UNCONFIRMED;
    } else if (legacy_refresh_reason(result->reason)) {
      message.decision_reason_code = ResultMsg::REASON_CURRENCY_INPUT_REFRESH;
    }
    message.recoverable_raw_cost_change = legacy_refresh_reason(result->reason);
  }
  if (full_plancost_mode) {
    message.recoverable_raw_cost_change =
      message.full_plancost_status == ResultMsg::FULL_STATUS_MAP_REBUILD_REQUIRED;
  }

  message.submitted_queries = result->submitted_q;
  message.lightweight_noncertified_estimate = result->lightweight_noncertified_output ||
    std::any_of(result->query_trace.begin(), result->query_trace.end(),
      [](const auto & update) {
        return update.admission_accepted &&
               update.admission_kind == AdmissionKind::LIGHTWEIGHT_NONCERTIFIED_ESTIMATE;
      });
  if (message.lightweight_noncertified_estimate) {
    message.reason += ":LIGHTWEIGHT_NONCERTIFIED_ESTIMATE";
  }
  message.matrix_revision = result->final_matrix_revision.value_or(0U);
  message.baseline_output_eligible = result->baseline_output_eligible;
  message.baseline_raw_cost_changed = result->baseline_raw_cost_changed;
  message.baseline_rejection_reason = result->baseline_rejection_reason;

  const auto invalidate_selected_goal = [&message, full_plancost_mode](
    std::uint8_t full_status, const std::string & suffix) {
      message.status = ResultMsg::STATUS_NO_VALID_DECISION;
      if (full_plancost_mode) {
        message.full_plancost_status = full_status;
      }
      message.selected_source_index = 0U;
      message.selected_sequence_index = 0U;
      message.selected_sequence.clear();
      message.selected_goal = geometry_msgs::msg::PoseStamped{};
      message.reason += suffix;
    };

  if (result->selected_first && active_bundle && active_bundle->joint_snapshot &&
    active_bundle->joint_snapshot->candidate_pool())
  {
    const bool identity_bound = !full_plancost_mode ||
      (result->decision_id == request.decision_id &&
      same_frozen_source_identity(result->source_identity, active_bundle->source_identity) &&
      active_bundle->source_identity.candidate_session_id == request.session_id &&
      active_bundle->source_identity.candidate_batch_id == request.batch_id &&
      active_bundle->source_identity.source_revision == request.source_revision);
    if (!identity_bound) {
      invalidate_selected_goal(
        ResultMsg::FULL_STATUS_SAFETY_BLOCKED, ":DECISION_OR_SNAPSHOT_IDENTITY_MISMATCH");
      return message;
    }
    const auto & pool = *active_bundle->joint_snapshot->candidate_pool();
    const auto endpoint_matches = [](
      const CandidatePoolEntry & pool_cand,
      const frontier_exploration_ros2::msg::TagCh2FrontierCandidate & msg_cand) {
        if (!msg_cand.has_goal_point || !std::isfinite(msg_cand.goal_point.x) ||
          !std::isfinite(msg_cand.goal_point.y)) {
          return false;
        }
        const Point2d expected_goal = pool_cand.candidate.source.goal_point.value_or(
          pool_cand.candidate.representative_position);
        return std::abs(expected_goal.x - msg_cand.goal_point.x) <= 1.0e-6 &&
               std::abs(expected_goal.y - msg_cand.goal_point.y) <= 1.0e-6;
      };
    const auto resolved = resolve_online_candidate(pool, *result->selected_first, request.source_indices);
    if (resolved) {
      const auto source_index = resolved->source_index;
      const auto pool_candidate = std::find_if(pool.candidates().begin(), pool.candidates().end(),
        [cid = *result->selected_first](const auto & item) {return item.candidate_id == cid;});
      const auto message_candidate = std::find_if(request.batch.candidates.begin(),
        request.batch.candidates.end(), [source_index](const auto & candidate) {
          return candidate.source_index == source_index;
        });
      message.selected_source_index = static_cast<std::uint32_t>(source_index);
      if (message_candidate != request.batch.candidates.end()) {
        message.selected_sequence_index = static_cast<std::uint32_t>(resolved->request_sequence_index);
      }
      if (pool_candidate != pool.candidates().end() &&
        message_candidate != request.batch.candidates.end() &&
        endpoint_matches(*pool_candidate, *message_candidate) &&
        !request.batch.header.frame_id.empty() &&
        pool.map_frame_id() == request.batch.header.frame_id)
      {
        const auto & selected = *message_candidate;
        message.selected_goal.header.frame_id = request.batch.header.frame_id;
        message.selected_goal.header.stamp = request.batch.header.stamp;
        message.selected_goal.pose.position = selected.goal_point;
        message.selected_goal.pose.orientation.w = 1.0;
        const std::size_t expected_batch_cap =
          std::min(active_bundle->configured_horizon, active_bundle->candidate_count);
        bool sequence_valid = !full_plancost_mode ||
          (!result->selected_sequence.empty() &&
           result->selected_sequence.front() == *result->selected_first &&
           result->effective_horizon >= 1U &&
           result->effective_horizon <= expected_batch_cap &&
           (!result->solved_horizon.has_value() ||
            *result->solved_horizon == result->effective_horizon) &&
           result->selected_sequence.size() == result->effective_horizon);
        std::set<std::size_t> seen_sequence_ids;
        for (const auto candidate_id : result->selected_sequence) {
          if (full_plancost_mode && !seen_sequence_ids.insert(candidate_id).second) {
            sequence_valid = false;
            break;
          }
          const auto seq_resolved = resolve_online_candidate(pool, candidate_id, request.source_indices);
          if (!seq_resolved) {
            if (full_plancost_mode) {
              sequence_valid = false;
              break;
            }
            continue;
          }
          const auto seq_pool = std::find_if(pool.candidates().begin(), pool.candidates().end(),
            [candidate_id](const auto & item) {return item.candidate_id == candidate_id;});
          const auto seq_msg = std::find_if(request.batch.candidates.begin(),
            request.batch.candidates.end(),
            [idx = seq_resolved->source_index](const auto & c) {return c.source_index == idx;});
          if (full_plancost_mode &&
            (seq_pool == pool.candidates().end() || seq_msg == request.batch.candidates.end() ||
             !endpoint_matches(*seq_pool, *seq_msg)))
          {
            sequence_valid = false;
            break;
          }
          message.selected_sequence.push_back(static_cast<std::uint32_t>(seq_resolved->source_index));
        }
        if (full_plancost_mode && !sequence_valid) {
          invalidate_selected_goal(
            ResultMsg::FULL_STATUS_SAFETY_BLOCKED, ":INVALID_FROZEN_SEQUENCE_ITEM");
        }
      } else {
        invalidate_selected_goal(ResultMsg::FULL_STATUS_SAFETY_BLOCKED, ":INVALID_FROZEN_NAV_ENDPOINT");
      }
    } else {
      invalidate_selected_goal(ResultMsg::FULL_STATUS_SAFETY_BLOCKED, ":SELECTED_CANDIDATE_NOT_IN_FROZEN_POOL");
    }
  } else if (full_plancost_mode &&
    (message.status == ResultMsg::STATUS_ONLINE_SELECTED ||
    message.full_plancost_status == ResultMsg::FULL_STATUS_DECISION_SELECTED))
  {
    invalidate_selected_goal(ResultMsg::FULL_STATUS_SAFETY_BLOCKED, ":MISSING_SELECTED_FIRST_OR_BUNDLE");
  }

  if (result && message.query_cleanup_confirmed && result->selected_first &&
    decision_result_has_confirmed_no_valid_path(*result))
  {
    invalidate_selected_goal(ResultMsg::FULL_STATUS_NO_SAFE_TARGET, ":CONSERVATIVE_NO_VALID_PATH_REJECTION");
  }
  return message;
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
