#include "tag_ch2_ros_adapter/tag_ch2_online_admission.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <sstream>

namespace tag_ch2::ros_adapter
{
namespace
{
CurrencyGeometryObservation geometry_observation(
  const MapMetadata & metadata, const GridGeometry & geometry)
{
  return CurrencyGeometryObservation{
    metadata.frame_id, geometry.width, geometry.height, geometry.resolution,
    geometry.origin.x, geometry.origin.y, geometry.yaw};
}

void reason(FullCurrencyObservation & o, const char * value) {o.reasons.emplace_back(value);}
void reason(std::vector<std::string> & values, const char * value) {values.emplace_back(value);}

bool same_point(const Point2d & a, const Point2d & b) noexcept
{
  return a.x == b.x && a.y == b.y;
}

bool planner_equal(const PlannerConfigurationIdentity & a,
  const PlannerConfigurationIdentity & b) noexcept
{
  return a.action_name == b.action_name && a.planner_id == b.planner_id &&
         a.use_start == b.use_start &&
         a.relevant_configuration_identity == b.relevant_configuration_identity &&
         a.configuration_source == b.configuration_source &&
         a.configuration_version == b.configuration_version;
}

bool valid_planner_source(const PlannerConfigurationIdentity & p) noexcept
{
  return !p.action_name.empty() && !p.planner_id.empty() &&
         !p.relevant_configuration_identity.empty() && !p.configuration_source.empty() &&
         p.configuration_version != 0U;
}

bool same_query_identity(const PlannerQueryIdentity & a,
  const PlannerQueryIdentity & b) noexcept
{
  return a.joint_snapshot_id != 0U && a.candidate_pool_snapshot_id != 0U &&
    a.map_snapshot_id != 0U && a.occupancy_content_version != 0U &&
    a.cost_content_version != 0U && !a.candidate_session_id.empty() && a.candidate_batch_id != 0U &&
    !a.source_revision.empty() && a.parameter_fingerprint != 0U && a.local_parameter_version != 0U &&
    a.source_node_id == b.source_node_id && a.target_node_id == b.target_node_id &&
    a.joint_snapshot_id == b.joint_snapshot_id &&
    a.candidate_pool_snapshot_id == b.candidate_pool_snapshot_id &&
    a.map_snapshot_id == b.map_snapshot_id && a.map_epoch == b.map_epoch &&
    a.occupancy_content_version == b.occupancy_content_version &&
    a.cost_content_version == b.cost_content_version &&
    a.candidate_session_id == b.candidate_session_id && a.candidate_batch_id == b.candidate_batch_id &&
    a.source_revision == b.source_revision && a.parameter_fingerprint == b.parameter_fingerprint &&
    a.local_parameter_version == b.local_parameter_version;
}

bool identity_matches_snapshot(const FrozenDecisionIdentity & identity,
  const JointDecisionSnapshot & snapshot, const JointRelationRisk & relation) noexcept
{
  if (!snapshot.maps() || !snapshot.batch() || !snapshot.candidate_pool()) return false;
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
    identity.local_parameter_version == snapshot.local_parameter_version() &&
    identity.source_node_id == relation.relation.source_node_id &&
    identity.target_node_id == relation.relation.target_node_id &&
    same_point(identity.start, relation.relation.source_position) &&
    same_point(identity.goal, relation.relation.target_position) &&
    identity.frame_id == pool.map_frame_id();
}

void compare_fence(FullCurrencyObservation & o, const MapStoreObservation & before,
  const MapStoreObservation & after, const FrontierBatchObservation & before_candidates,
  const FrontierBatchObservation & after_candidates)
{
  o.before_epoch = before.versions.epoch; o.after_epoch = after.versions.epoch;
  o.before_occupancy_receive = before.versions.occupancy_receive;
  o.after_occupancy_receive = after.versions.occupancy_receive;
  o.before_occupancy_content = before.versions.occupancy_content;
  o.after_occupancy_content = after.versions.occupancy_content;
  o.before_cost_receive = before.versions.cost_receive;
  o.after_cost_receive = after.versions.cost_receive;
  o.before_cost_content = before.versions.cost_content;
  o.after_cost_content = after.versions.cost_content;
  o.before_candidate_receive = before_candidates.receive_count;
  o.after_candidate_receive = after_candidates.receive_count;
  o.fence_changed = o.before_epoch != o.after_epoch ||
    o.before_occupancy_receive != o.after_occupancy_receive ||
    o.before_occupancy_content != o.after_occupancy_content ||
    o.before_cost_receive != o.after_cost_receive ||
    o.before_cost_content != o.after_cost_content ||
    o.before_candidate_receive != o.after_candidate_receive;
}
}  // namespace

FullCurrencyObservation observe_full_currency(
  const JointDecisionSnapshot & snapshot, const MapStoreObservation & before_maps,
  const MapStoreObservation & after_maps, const FrontierBatchObservation & before_candidates,
  const FrontierBatchObservation & after_candidates, std::uint64_t local_version,
  const PlannerConfigurationIdentity & frozen_planner,
  const PlannerConfigurationIdentity & current_planner)
{
  FullCurrencyObservation o;
  compare_fence(o, before_maps, after_maps, before_candidates, after_candidates);
  const auto frozen_maps = snapshot.maps();
  const auto frozen_batch = snapshot.batch();
  const auto current_batch = after_candidates.latest;
  if (!frozen_maps || !frozen_batch || !current_batch || !after_maps.occupancy || !after_maps.cost) {
    o.source_missing = true; reason(o, "source_missing");
  } else {
    o.frozen_cost_record = frozen_maps->cost;
    o.current_cost_record = after_maps.cost;
    if (frozen_maps->occupancy) {
      o.frozen_occupancy_geometry = geometry_observation(
        frozen_maps->occupancy->metadata, frozen_maps->occupancy->grid->geometry());
    }
    if (frozen_maps->cost) {
      o.frozen_cost_geometry = geometry_observation(
        frozen_maps->cost->metadata, frozen_maps->cost->grid->geometry());
    }
    o.current_occupancy_geometry = geometry_observation(
      after_maps.occupancy->metadata, after_maps.occupancy->grid->geometry());
    o.current_cost_geometry = geometry_observation(
      after_maps.cost->metadata, after_maps.cost->grid->geometry());
    o.occupancy_changed = frozen_maps->occupancy->content_version !=
      after_maps.occupancy->content_version;
    o.raw_cost_changed = frozen_maps->cost->content_version != after_maps.cost->content_version;
    o.epoch_changed = frozen_maps->epoch != after_maps.versions.epoch;
    o.frozen_epoch = frozen_maps->epoch;
    o.frozen_occupancy_content = frozen_maps->occupancy->content_version;
    o.current_occupancy_content = after_maps.occupancy->content_version;
    o.frozen_cost_content = frozen_maps->cost->content_version;
    o.current_cost_content = after_maps.cost->content_version;
    o.frame_incompatible = frozen_maps->occupancy->metadata.frame_id !=
      after_maps.occupancy->metadata.frame_id ||
      frozen_maps->cost->metadata.frame_id != after_maps.cost->metadata.frame_id;
    o.geometry_incompatible = o.frame_incompatible ||
      !grid_geometry_exactly_equal(frozen_maps->occupancy->grid->geometry(),
        after_maps.occupancy->grid->geometry()) ||
      !grid_geometry_exactly_equal(frozen_maps->cost->grid->geometry(),
        after_maps.cost->grid->geometry());
    const auto & a = frozen_batch->metadata; const auto & b = current_batch->metadata;
    o.candidate_changed = a.session_id != b.session_id || a.batch_id != b.batch_id ||
      a.source_revision != b.source_revision || a.source_version.candidate_set_version !=
      b.source_version.candidate_set_version || a.source_version.map_generation !=
      b.source_version.map_generation || a.source_version.costmap_generation !=
      b.source_version.costmap_generation || a.source_version.decision_map_generation !=
      b.source_version.decision_map_generation || a.source_version.local_costmap_generation !=
      b.source_version.local_costmap_generation || a.source_version.source_timestamp_ns !=
      b.source_version.source_timestamp_ns;
    o.explorer_params_changed = a.parameter_fingerprint != b.parameter_fingerprint;
    o.local_params_changed = snapshot.local_parameter_version() != local_version;
    o.planner_config_changed = !planner_equal(frozen_planner, current_planner);
    o.endpoints_changed = frozen_batch->robot_pose.frame_id != current_batch->robot_pose.frame_id;
    // A formal session/batch/source-generation identity is the immutability
    // boundary established by the candidate contract.  Once it matches, the
    // frozen CandidatePoolSnapshot remains the source of normalized endpoints;
    // do not re-select goal/center points from a later message or map.
  }
  if (o.occupancy_changed) reason(o, "occupancy_changed");
  if (o.raw_cost_changed) reason(o, "raw_cost_changed");
  if (o.epoch_changed) reason(o, "epoch_changed");
  if (o.geometry_incompatible) reason(o, "geometry_incompatible");
  if (o.candidate_changed) reason(o, "candidate_changed");
  if (o.endpoints_changed) reason(o, "endpoints_changed");
  if (o.explorer_params_changed) reason(o, "explorer_params_changed");
  if (o.local_params_changed) reason(o, "local_params_changed");
  if (o.planner_config_changed) reason(o, "planner_config_changed");
  if (!valid_planner_source(current_planner)) {o.source_missing = true; reason(o, "source_missing");}
  if (o.fence_changed) reason(o, "version_fence_changed");
  o.status = o.fence_changed ? FullCurrencyStatus::INDETERMINATE :
    (o.occupancy_changed || o.raw_cost_changed || o.epoch_changed || o.geometry_incompatible ||
    o.candidate_changed || o.endpoints_changed || o.explorer_params_changed ||
    o.local_params_changed || o.planner_config_changed || o.source_missing ?
    FullCurrencyStatus::STALE : FullCurrencyStatus::CURRENT);
  return o;
}

FullCurrencyObservation observe_full_currency(
  const JointDecisionSnapshot & snapshot, const MapSnapshotStore & maps,
  const FrontierBatchStore & candidates, std::uint64_t local_version,
  const PlannerConfigurationIdentity & frozen_planner,
  const PlannerConfigurationIdentity & current_planner)
{
  const auto before_maps = maps.observe(); const auto before_candidates = candidates.observe();
  const auto after_maps = maps.observe(); const auto after_candidates = candidates.observe();
  return observe_full_currency(snapshot, before_maps, after_maps, before_candidates,
    after_candidates, local_version, frozen_planner, current_planner);
}

bool lightweight_raw_only_eligible(const FullCurrencyObservation & o) noexcept
{
  return o.status == FullCurrencyStatus::STALE && o.raw_cost_changed &&
    !o.occupancy_changed && !o.epoch_changed && !o.geometry_incompatible &&
    !o.candidate_changed && !o.endpoints_changed && !o.explorer_params_changed &&
    !o.local_params_changed && !o.planner_config_changed && !o.age_expired &&
    !o.result_invalid && !o.source_missing && !o.fence_changed;
}

bool rolling_planner_matrix_eligible(const FullCurrencyObservation & o) noexcept
{
  // The V3 rolling contract is deliberately narrower than a generic map
  // refresh: only a raw Costmap content update may keep a successful planner
  // result as an ONLINE_ESTIMATE.  Occupancy, epoch and all identity changes
  // remain outside this qualification.
  return o.status == FullCurrencyStatus::STALE && o.raw_cost_changed &&
    !o.occupancy_changed &&
    !o.epoch_changed && !o.geometry_incompatible && !o.candidate_changed &&
    !o.endpoints_changed && !o.explorer_params_changed && !o.local_params_changed &&
    !o.planner_config_changed && !o.age_expired && !o.result_invalid &&
    !o.source_missing && !o.fence_changed;
}

bool full_plancost_rolling_content_eligible(const FullCurrencyObservation & o) noexcept
{
  const bool content_changed = o.occupancy_changed || o.raw_cost_changed;
  return o.status == FullCurrencyStatus::STALE && content_changed &&
    !o.epoch_changed && !o.geometry_incompatible && !o.candidate_changed &&
    !o.endpoints_changed && !o.explorer_params_changed && !o.local_params_changed &&
    !o.planner_config_changed && !o.age_expired && !o.result_invalid &&
    !o.source_missing && !o.fence_changed;
}

RiskAdmissionResult admit_risk(const JointDecisionSnapshot & snapshot,
  const JointRelationRisk & relation, const FrozenDecisionIdentity & identity,
  const FullCurrencyObservation & o, std::chrono::steady_clock::time_point use,
  RiskAdmissionConfig config)
{
  RiskAdmissionResult out; out.source_identity = identity; out.occupancy_changed = o.occupancy_changed;
  if (snapshot.maps() && snapshot.maps()->occupancy && snapshot.maps()->cost) {
    out.occupancy_age = use - snapshot.maps()->occupancy->received_steady_time;
    out.costmap_age = use - snapshot.maps()->cost->received_steady_time;
  }
  const bool age_ok = out.occupancy_age >= decltype(out.occupancy_age)::zero() &&
    out.costmap_age >= decltype(out.costmap_age)::zero() && out.occupancy_age <= config.max_age &&
    out.costmap_age <= config.max_age;
  if (!snapshot.maps() || !snapshot.maps()->occupancy || !snapshot.maps()->cost)
    reason(out.reasons, "source_missing");
  if (relation.features.status != RiskFeatureStatus::VALID || !relation.features.risk_score ||
    !std::isfinite(*relation.features.risk_score) || *relation.features.risk_score < 0.0 ||
    *relation.features.risk_score > 1.0) reason(out.reasons, "risk_invalid");
  if (!identity_matches_snapshot(identity, snapshot, relation))
    reason(out.reasons, "frozen_identity_mismatch");
  if (!snapshot.batch() || snapshot.batch()->metadata.processing_mode != CandidateProcessingMode::NORMAL ||
    snapshot.batch()->metadata.suppression_status != SuppressionFilterStatus::CONFIRMED_FILTERED ||
    snapshot.batch()->source_trust != FormalCandidateSourceTrustStatus::VERIFIED_MAIN_EXPLORER)
    reason(out.reasons, "candidate_source_not_formal_normal");
  if (o.status == FullCurrencyStatus::INDETERMINATE) reason(out.reasons, "indeterminate_observation");
  if (config.lightweight_raw_cost_currency_enabled && (o.occupancy_changed || o.fence_changed))
    reason(out.reasons, "lightweight_hard_map_or_fence_invalidation");
  const bool lightweight = config.lightweight_raw_cost_currency_enabled &&
    lightweight_raw_only_eligible(o);
  if ((o.raw_cost_changed && !lightweight) || o.candidate_changed || o.epoch_changed || o.geometry_incompatible ||
    o.endpoints_changed || o.explorer_params_changed || o.local_params_changed ||
    o.planner_config_changed || o.source_missing) reason(out.reasons, "hard_invalidation");
  if (!age_ok) reason(out.reasons, "age_expired");
  if (out.reasons.empty()) {
    out.admission = lightweight ? RiskAdmission::LIGHTWEIGHT_FROZEN_RISK : RiskAdmission::ONLINE_ADMISSIBLE;
    out.online_risk_score = relation.features.risk_score;
  }
  return out;
}

CostAdmissionResult admit_cost(const PlannerObservation & p, CostAdmissionConfig config)
{
  const auto acceptable = [](const FullCurrencyObservation & o) {
    return (o.status == FullCurrencyStatus::CURRENT && !o.occupancy_changed &&
      !o.fence_changed && !o.raw_cost_changed && !o.result_invalid && !o.source_missing) ||
      lightweight_raw_only_eligible(o);
  };
  const bool raw_seen = p.at_submit.raw_cost_changed || p.at_complete.raw_cost_changed || p.at_use.raw_cost_changed;
  const bool content_seen = p.at_submit.occupancy_changed || p.at_complete.occupancy_changed ||
    p.at_use.occupancy_changed || raw_seen;
  const bool lightweight = config.lightweight_raw_cost_currency_enabled && raw_seen &&
    acceptable(p.at_submit) && acceptable(p.at_complete) && acceptable(p.at_use);
  const auto rolling_observation_compatible = [](const FullCurrencyObservation & o) {
    return (o.status == FullCurrencyStatus::CURRENT && !o.occupancy_changed &&
      !o.raw_cost_changed && !o.epoch_changed && !o.geometry_incompatible &&
      !o.candidate_changed && !o.endpoints_changed && !o.explorer_params_changed &&
      !o.local_params_changed && !o.planner_config_changed && !o.age_expired &&
      !o.result_invalid && !o.source_missing && !o.fence_changed) ||
      rolling_planner_matrix_eligible(o);
  };
  const bool rolling = config.rolling_planner_matrix_enabled && raw_seen &&
    rolling_observation_compatible(p.at_submit) &&
    rolling_observation_compatible(p.at_complete) &&
    rolling_observation_compatible(p.at_use);
  const auto full_plancost_observation_compatible = [](const FullCurrencyObservation & o) {
    return (o.status == FullCurrencyStatus::CURRENT && !o.occupancy_changed &&
      !o.raw_cost_changed && !o.epoch_changed && !o.geometry_incompatible &&
      !o.candidate_changed && !o.endpoints_changed && !o.explorer_params_changed &&
      !o.local_params_changed && !o.planner_config_changed && !o.age_expired &&
      !o.result_invalid && !o.source_missing && !o.fence_changed) ||
      full_plancost_rolling_content_eligible(o);
  };
  const bool full_plancost_rolling = config.full_plancost_rolling_decision_enabled &&
    content_seen && full_plancost_observation_compatible(p.at_submit) &&
    full_plancost_observation_compatible(p.at_complete) &&
    full_plancost_observation_compatible(p.at_use);
  CostAdmissionResult out; out.source_identity = p.source_identity;
  if (config.lightweight_raw_cost_currency_enabled &&
    (p.at_submit.occupancy_changed || p.at_complete.occupancy_changed || p.at_use.occupancy_changed)) {
    out.admission = CostAdmission::DIAGNOSTIC_ONLY;
    out.reasons.emplace_back("occupancy_changed");
    return out;
  }
  if (!p.evidence_bound || !p.query_identity_complete || !p.diagnostic_refined_cost ||
    !std::isfinite(*p.diagnostic_refined_cost) ||
    *p.diagnostic_refined_cost < 0.0 || p.action_status != PlannerExecutionStatus::SUCCESS ||
    p.nav2_error_code != 0 || !p.valid_path || !p.identity_compatible) {
    reason(out.reasons, "no_valid_action_result");
    out.reasons.insert(out.reasons.end(), p.evidence_reasons.begin(), p.evidence_reasons.end());
    return out;
  }
  PlannerQueryIdentity expected = p.query_identity;
  expected.joint_snapshot_id = p.source_identity.joint_snapshot_id;
  expected.candidate_pool_snapshot_id = p.source_identity.candidate_pool_snapshot_id;
  expected.map_snapshot_id = p.source_identity.map_snapshot_id;
  expected.map_epoch = p.source_identity.map_epoch;
  expected.occupancy_content_version = p.source_identity.occupancy_content_version;
  expected.cost_content_version = p.source_identity.cost_content_version;
  expected.candidate_session_id = p.source_identity.candidate_session_id;
  expected.candidate_batch_id = p.source_identity.candidate_batch_id;
  expected.source_revision = p.source_identity.source_revision;
  expected.parameter_fingerprint = p.source_identity.explorer_parameter_fingerprint;
  expected.local_parameter_version = p.source_identity.local_parameter_version;
  expected.source_node_id = p.source_identity.source_node_id;
  expected.target_node_id = p.source_identity.target_node_id;
  if (!same_query_identity(p.query_identity, expected)) {
    reason(out.reasons, "frozen_identity_mismatch");
    out.admission = CostAdmission::NO_RESULT;
    return out;
  }
  auto check_time_observation = [&out, lightweight, rolling, full_plancost_rolling,
    full_plancost_mode = config.full_plancost_rolling_decision_enabled](const FullCurrencyObservation & value,
    const char * label) {
    if (value.status == FullCurrencyStatus::INDETERMINATE) {
      out.reasons.emplace_back(std::string(label) + ":indeterminate_observation");
    }
    if ((value.raw_cost_changed && !lightweight && !rolling && !full_plancost_rolling) ||
      (full_plancost_mode && value.occupancy_changed && !full_plancost_rolling) ||
      value.epoch_changed || value.geometry_incompatible ||
      value.candidate_changed || value.endpoints_changed || value.explorer_params_changed ||
      value.local_params_changed || value.planner_config_changed || value.source_missing ||
      value.result_invalid) {
      out.reasons.emplace_back(std::string(label) + ":hard_invalidation");
    }
  };
  check_time_observation(p.at_submit, "submit");
  check_time_observation(p.at_complete, "complete");
  check_time_observation(p.at_use, "use");
  if (p.completed_at < p.submitted_at || p.used_at < p.completed_at) {
    reason(out.reasons, "invalid_action_times"); return out;
  }
  out.cost_age = p.used_at - p.completed_at;
  const bool age_ok = out.cost_age <= config.max_age;
  if (!age_ok) reason(out.reasons, "age_expired");
  if (config.decision_deadline && p.used_at > *config.decision_deadline)
    reason(out.reasons, "decision_deadline_expired");
  if (!p.action_cleanup_confirmed || p.cleanup == CleanupStatus::UNCONFIRMED)
    reason(out.reasons, "action_cleanup_unconfirmed");
  if (!valid_planner_source(p.planner)) reason(out.reasons, "source_missing");
  if (p.at_use.status == FullCurrencyStatus::INDETERMINATE) reason(out.reasons, "indeterminate_observation");
  if ((p.at_use.raw_cost_changed && !lightweight && !rolling && !full_plancost_rolling) ||
    (config.full_plancost_rolling_decision_enabled && p.at_use.occupancy_changed && !full_plancost_rolling) ||
    p.at_use.candidate_changed || p.at_use.epoch_changed ||
    p.at_use.geometry_incompatible || p.at_use.endpoints_changed || p.at_use.explorer_params_changed ||
    p.at_use.local_params_changed || p.at_use.planner_config_changed || p.at_use.source_missing)
    reason(out.reasons, "hard_invalidation");
  if (!out.reasons.empty()) {
    out.admission = CostAdmission::DIAGNOSTIC_ONLY;
    return out;
  }
  out.online_usable_cost = p.diagnostic_refined_cost;
  if (lightweight) {
    out.admission = CostAdmission::LIGHTWEIGHT_NONCERTIFIED_ESTIMATE;
    out.reasons.emplace_back("LIGHTWEIGHT_NONCERTIFIED_ESTIMATE:frozen_path_cost_not_current_map_certified");
    return out;
  }
  if (rolling) {
    out.admission = CostAdmission::ONLINE_ESTIMATE;
    out.reasons.emplace_back("ROLLING_PLANNER_MATRIX:content_only_map_update");
    return out;
  }
  if (full_plancost_rolling) {
    out.admission = CostAdmission::ONLINE_ESTIMATE;
    out.reasons.emplace_back(
      "FULL_PLANCOST_ROLLING_ESTIMATE:content_changed_without_strict_current_map_certification");
    return out;
  }
  out.admission = p.original_status == PlannerQueryStatus::SUCCESS &&
    p.at_submit.status == FullCurrencyStatus::CURRENT && p.at_complete.status == FullCurrencyStatus::CURRENT &&
    p.at_use.status == FullCurrencyStatus::CURRENT ? CostAdmission::B3_CURRENT : CostAdmission::ONLINE_ESTIMATE;
  return out;
}

PlannerObservation build_planner_observation(
  const PlannerQueryRequest & request,
  const PlannerExecutionResult & execution,
  const CurrencyGatedPlannerResult & gated,
  std::chrono::steady_clock::time_point submitted_at,
  std::chrono::steady_clock::time_point completed_at,
  std::chrono::steady_clock::time_point used_at,
  const FrozenDecisionIdentity & source_identity,
  const PlannerConfigurationIdentity & planner,
  const FullCurrencyObservation & at_submit,
  const FullCurrencyObservation & at_complete,
  const FullCurrencyObservation & at_use,
  CleanupStatus cleanup,
  bool action_cleanup_confirmed)
{
  PlannerObservation output;
  output.source_identity = source_identity;
  output.query_identity = request.identity;
  output.original_status = gated.result.status;
  output.action_status = execution.status;
  output.nav2_error_code = execution.planner_error_code;
  output.diagnostic_refined_cost = gated.diagnostic_refined_cost;
  output.path_length = gated.result.path_polyline_length;
  output.path_start = gated.result.path_start;
  output.path_goal = gated.result.path_goal;
  output.path_frame_id = request.start.frame_id;
  output.submitted_at = submitted_at;
  output.completed_at = completed_at;
  output.used_at = used_at;
  output.at_submit = at_submit;
  output.at_complete = at_complete;
  output.at_use = at_use;
  output.planner = planner;
  output.cleanup = cleanup;
  output.action_cleanup_confirmed = action_cleanup_confirmed;

  const auto endpoint_matches = [](const PlannerPose & request_pose,
    const Point2d & frozen_position, const std::string & frozen_frame) {
    return same_point(request_pose.position, frozen_position) &&
           request_pose.frame_id == frozen_frame;
  };
  if (!endpoint_matches(request.start, source_identity.start, source_identity.frame_id)) {
    output.evidence_reasons.emplace_back("request_start_endpoint_mismatch");
  }
  if (!endpoint_matches(request.goal, source_identity.goal, source_identity.frame_id)) {
    output.evidence_reasons.emplace_back("request_goal_endpoint_mismatch");
  }
  if (request.start.frame_id != request.goal.frame_id ||
    request.start.frame_id != source_identity.frame_id) {
    output.evidence_reasons.emplace_back("request_frame_mismatch");
  }
  const PlannerConfigurationIdentity & frozen_planner = source_identity.planner;
  if (request.action_name != frozen_planner.action_name ||
    request.planner_id != frozen_planner.planner_id ||
    request.use_start != frozen_planner.use_start) {
    output.evidence_reasons.emplace_back("request_planner_identity_mismatch");
  }
  if (!planner_equal(planner, frozen_planner)) {
    output.evidence_reasons.emplace_back("planner_configuration_mismatch");
  }

  const bool identity_complete =
    request.identity.joint_snapshot_id != 0U &&
    request.identity.candidate_pool_snapshot_id != 0U &&
    request.identity.map_snapshot_id != 0U &&
    request.identity.occupancy_content_version != 0U &&
    request.identity.cost_content_version != 0U &&
    !request.identity.candidate_session_id.empty() &&
    request.identity.candidate_batch_id != 0U &&
    !request.identity.source_revision.empty() &&
    request.identity.parameter_fingerprint != 0U &&
    request.identity.local_parameter_version != 0U &&
    source_identity.run_id != 0U && source_identity.decision_id != 0U &&
    source_identity.freeze_id != 0U && same_query_identity(request.identity, PlannerQueryIdentity{
      source_identity.joint_snapshot_id, source_identity.candidate_pool_snapshot_id,
      source_identity.map_snapshot_id, source_identity.map_epoch,
      source_identity.occupancy_content_version, source_identity.cost_content_version,
      source_identity.candidate_session_id, source_identity.candidate_batch_id,
      source_identity.source_revision, source_identity.explorer_parameter_fingerprint,
      source_identity.local_parameter_version, source_identity.source_node_id,
      source_identity.target_node_id});
  output.query_identity_complete = identity_complete;

  const PlannerQueryResult adapted = adapt_planner_execution_result(request, execution);
  const bool gated_status_valid = gated.result.status == PlannerQueryStatus::SUCCESS ||
    gated.result.status == PlannerQueryStatus::STALE;
  const bool raw_success = execution.status == PlannerExecutionStatus::SUCCESS &&
    execution.planner_error_code == 0;
  const bool diagnostic_matches = gated.diagnostic_refined_cost &&
    adapted.refined_cost && *gated.diagnostic_refined_cost == *adapted.refined_cost;
  const auto same_optional_point = [](const std::optional<Point2d> & left,
    const std::optional<Point2d> & right) {
    return left.has_value() == right.has_value() &&
      (!left || same_point(*left, *right));
  };
  const bool result_matches = same_query_identity(gated.result.identity, request.identity) &&
    gated.result.identity.joint_snapshot_id == adapted.identity.joint_snapshot_id &&
    gated.result.identity.candidate_pool_snapshot_id == adapted.identity.candidate_pool_snapshot_id &&
    gated.result.identity.map_snapshot_id == adapted.identity.map_snapshot_id &&
    same_optional_point(gated.result.path_start, adapted.path_start) &&
    same_optional_point(gated.result.path_goal, adapted.path_goal) &&
    gated.result.path_polyline_length == adapted.path_polyline_length &&
    gated.result.unified_cost.has_value() && adapted.unified_cost.has_value() &&
    gated.result.unified_cost->valid_path == adapted.unified_cost->valid_path &&
    gated.result.unified_cost->lower_bound_verified == adapted.unified_cost->lower_bound_verified &&
    gated.result.unified_cost->refined_cost == adapted.unified_cost->refined_cost;
  output.valid_path = raw_success && gated_status_valid && adapted.status == PlannerQueryStatus::SUCCESS &&
    adapted.unified_cost && adapted.unified_cost->valid_path &&
    adapted.unified_cost->lower_bound_verified && diagnostic_matches && result_matches;
  output.identity_compatible = identity_complete && same_query_identity(request.identity,
    PlannerQueryIdentity{
      source_identity.joint_snapshot_id, source_identity.candidate_pool_snapshot_id,
      source_identity.map_snapshot_id, source_identity.map_epoch,
      source_identity.occupancy_content_version, source_identity.cost_content_version,
      source_identity.candidate_session_id, source_identity.candidate_batch_id,
      source_identity.source_revision, source_identity.explorer_parameter_fingerprint,
      source_identity.local_parameter_version, source_identity.source_node_id,
      source_identity.target_node_id}) && output.evidence_reasons.empty();
  output.evidence_bound = output.valid_path && output.identity_compatible &&
    valid_planner_source(planner) && gated.diagnostic_refined_cost.has_value();
  return output;
}

bool same_frozen_identity(const FrozenDecisionIdentity & a, const FrozenDecisionIdentity & b) noexcept
{
  return a.run_id == b.run_id && a.decision_id == b.decision_id && a.freeze_id == b.freeze_id &&
    a.joint_snapshot_id == b.joint_snapshot_id && a.candidate_pool_snapshot_id == b.candidate_pool_snapshot_id &&
    a.map_snapshot_id == b.map_snapshot_id && a.map_epoch == b.map_epoch &&
    a.occupancy_content_version == b.occupancy_content_version && a.cost_content_version == b.cost_content_version &&
    a.candidate_session_id == b.candidate_session_id && a.candidate_batch_id == b.candidate_batch_id &&
    a.source_revision == b.source_revision && a.explorer_parameter_fingerprint == b.explorer_parameter_fingerprint &&
    a.local_parameter_version == b.local_parameter_version && a.source_node_id == b.source_node_id &&
    a.target_node_id == b.target_node_id && same_point(a.start, b.start) && same_point(a.goal, b.goal) &&
    a.frame_id == b.frame_id && planner_equal(a.planner, b.planner);
}

std::string frozen_identity_json(const FrozenDecisionIdentity & i)
{
  auto q = [](const std::string & s) {
    std::ostringstream o; o << '"';
    for (const char c : s) {
      if (c == '"' || c == '\\') {o << '\\';}
      o << c;
    }
    o << '"'; return o.str();
  };
  std::ostringstream o; o << "{\"run_id\":" << q(std::to_string(i.run_id))
    << ",\"decision_id\":" << q(std::to_string(i.decision_id))
    << ",\"freeze_id\":" << q(std::to_string(i.freeze_id))
    << ",\"joint_snapshot_id\":" << q(std::to_string(i.joint_snapshot_id))
    << ",\"candidate_pool_snapshot_id\":" << q(std::to_string(i.candidate_pool_snapshot_id))
    << ",\"map_snapshot_id\":" << q(std::to_string(i.map_snapshot_id))
    << ",\"map_epoch\":" << q(std::to_string(i.map_epoch))
    << ",\"occupancy_content_version\":" << q(std::to_string(i.occupancy_content_version))
    << ",\"cost_content_version\":" << q(std::to_string(i.cost_content_version))
    << ",\"candidate_session_id\":" << q(i.candidate_session_id)
    << ",\"candidate_batch_id\":" << q(std::to_string(i.candidate_batch_id))
    << ",\"source_revision\":" << q(i.source_revision)
    << ",\"explorer_parameter_fingerprint\":" << q(std::to_string(i.explorer_parameter_fingerprint))
    << ",\"local_parameter_version\":" << q(std::to_string(i.local_parameter_version))
    << ",\"source_node_id\":" << q(std::to_string(i.source_node_id))
    << ",\"target_node_id\":" << q(std::to_string(i.target_node_id))
    << ",\"frame_id\":" << q(i.frame_id)
    << ",\"planner\":{\"action_name\":" << q(i.planner.action_name)
    << ",\"planner_id\":" << q(i.planner.planner_id)
    << ",\"use_start\":" << (i.planner.use_start ? "true" : "false")
    << ",\"relevant_configuration_identity\":" << q(i.planner.relevant_configuration_identity)
    << ",\"configuration_source\":" << q(i.planner.configuration_source)
    << ",\"configuration_version\":" << q(std::to_string(i.planner.configuration_version)) << "}}";
  return o.str();
}

std::string full_currency_status_string(FullCurrencyStatus v) noexcept
{return v == FullCurrencyStatus::CURRENT ? "CURRENT" : v == FullCurrencyStatus::STALE ? "STALE" : "INDETERMINATE";}
std::string risk_admission_string(RiskAdmission v) noexcept
{return v == RiskAdmission::LIGHTWEIGHT_FROZEN_RISK ? "LIGHTWEIGHT_FROZEN_RISK" : v == RiskAdmission::ONLINE_ADMISSIBLE ? "ONLINE_ADMISSIBLE" : v == RiskAdmission::STRICT_VERIFIED ? "STRICT_VERIFIED" : "UNAVAILABLE";}
std::string cost_admission_string(CostAdmission v) noexcept
{switch (v) {case CostAdmission::LIGHTWEIGHT_NONCERTIFIED_ESTIMATE: return "LIGHTWEIGHT_NONCERTIFIED_ESTIMATE"; case CostAdmission::B3_CURRENT: return "B3_CURRENT"; case CostAdmission::ONLINE_ESTIMATE: return "ONLINE_ESTIMATE"; case CostAdmission::DIAGNOSTIC_ONLY: return "DIAGNOSTIC_ONLY"; case CostAdmission::NO_RESULT: return "NO_RESULT";} return "UNKNOWN";}
}  // namespace tag_ch2::ros_adapter
