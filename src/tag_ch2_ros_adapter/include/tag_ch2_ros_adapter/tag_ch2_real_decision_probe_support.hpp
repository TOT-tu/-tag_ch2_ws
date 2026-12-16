#pragma once

#include "tag_ch2_ros_adapter/tag_ch2_decision_ros_bridge.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_real_decision_oracle.hpp"

#include <functional>
#include <algorithm>
#include <exception>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>
#include <sstream>
#include <ostream>
#include <cmath>

namespace tag_ch2::ros_adapter
{
struct ResolvedOnlineCandidate
{
  std::size_t candidate_id{};
  std::size_t source_index{};
  std::size_t request_sequence_index{};
};

template<typename IndexT>
inline std::optional<ResolvedOnlineCandidate> resolve_online_candidate(
  const CandidatePoolSnapshot & pool, std::size_t selected_candidate_id,
  const std::vector<IndexT> & request_source_indices)
{
  const auto entry = std::find_if(pool.candidates().begin(), pool.candidates().end(),
    [selected_candidate_id](const auto & item) {return item.candidate_id == selected_candidate_id;});
  if (entry == pool.candidates().end()) {return std::nullopt;}
  const auto source_index = entry->candidate.source.source_index;
  const auto request_index = std::find(request_source_indices.begin(), request_source_indices.end(), source_index);
  if (request_index == request_source_indices.end()) {return std::nullopt;}
  return ResolvedOnlineCandidate{selected_candidate_id, source_index,
    static_cast<std::size_t>(std::distance(request_source_indices.begin(), request_index))};
}

inline bool decision_result_has_confirmed_no_valid_path(const DecisionResult & result)
{
  for (std::size_t i = 0; i < result.selected_sequence.size(); ++i) {
    const auto source = i == 0U ? 0U : result.selected_sequence[i - 1U];
    const auto target = result.selected_sequence[i];
    for (const auto & trace : result.query_trace) {
      if (trace.edge.source == source && trace.edge.target == target && trace.submitted &&
        trace.original_b3_status == OracleB3Status::FAILURE &&
        trace.stop_or_failure_reason.find("NO_VALID_PATH") != std::string::npos) {return true;}
    }
  }
  return false;
}

inline void write_currency_json_string(std::ostream & out, const std::string & value);

inline const char * finite_json_status(double value) noexcept
{
  return std::isfinite(value) ? "FINITE" : "NONFINITE";
}

inline void write_finite_json(std::ostream & out, double value)
{
  if (std::isfinite(value)) {out << value;} else {out << "null";}
}

template<typename T>
inline const char * optional_finite_json_status(const std::optional<T> & value) noexcept
{
  if (!value) {return "NOT_EVALUATED";}
  return std::isfinite(static_cast<double>(*value)) ? "FINITE" : "NONFINITE";
}

template<typename T>
inline void write_optional_finite_json(std::ostream & out, const std::optional<T> & value)
{
  if (!value || !std::isfinite(static_cast<double>(*value))) {out << "null";}
  else {out << *value;}
}

inline void write_optional_steady_offset_json(
  std::ostream & out, const std::optional<SteadyTimePoint> & value,
  SteadyTimePoint decision_started)
{
  if (!value) {
    out << "null";
    return;
  }
  out << std::chrono::duration_cast<std::chrono::nanoseconds>(
    *value - decision_started).count();
}

inline void write_query_trace_json(
  std::ostream & out, const std::vector<QueryTraceEntry> & traces,
  SteadyTimePoint decision_started)
{
  out << "\"query_trace\":[";
  for (std::size_t i = 0; i < traces.size(); ++i) {
    const auto & q = traces[i]; if (i) {out << ',';}
    out << "{\"decision_id\":" << q.decision_id
      << ",\"freeze_id\":" << q.freeze_id
      << ",\"phase\":\"" << to_string(q.phase)
      << "\",\"selection_basis\":\"" << to_string(q.selection_basis)
      << "\",\"source\":" << q.edge.source << ",\"target\":" << q.edge.target
      << ",\"submitted\":" << (q.submitted ? "true" : "false")
      << ",\"original_b3_status\":";
    const char * b3 = q.original_b3_status == OracleB3Status::SUCCESS ? "SUCCESS" :
      q.original_b3_status == OracleB3Status::STALE ? "STALE" :
      q.original_b3_status == OracleB3Status::TIMEOUT ? "TIMEOUT" :
      q.original_b3_status == OracleB3Status::NOT_RUN ? "NOT_RUN" : "FAILURE";
    write_currency_json_string(out, b3);
    out << ",\"failure_kind\":\"" << to_string(q.failure_kind)
      << "\",\"admission_kind\":\"" << to_string(q.admission_kind)
      << "\",\"admission_accepted\":" << (q.admission_accepted ? "true" : "false")
      << ",\"cost_before\":";
    write_finite_json(out, q.cost_before);
    out << ",\"cost_before_status\":";
    write_currency_json_string(out, finite_json_status(q.cost_before));
    out << ",\"cost_after\":";
    write_optional_finite_json(out, q.cost_after);
    out << ",\"cost_after_status\":";
    write_currency_json_string(out, optional_finite_json_status(q.cost_after));
    out << ",\"physical_path_length_m\":";
    write_optional_finite_json(out, q.physical_path_length_m);
    out << ",\"physical_path_length_m_status\":";
    write_currency_json_string(out, optional_finite_json_status(q.physical_path_length_m));
    out << ",\"matrix_revision\":" << q.matrix_revision
      << ",\"submitted_at_offset_ns\":";
    write_optional_steady_offset_json(out, q.submitted_at, decision_started);
    out << ",\"completed_at_offset_ns\":";
    write_optional_steady_offset_json(out, q.completed_at, decision_started);
    out << ",\"used_at_offset_ns\":";
    write_optional_steady_offset_json(out, q.used_at, decision_started);
    out << ",\"stop_or_failure_reason\":";
    write_currency_json_string(out, q.stop_or_failure_reason);
    out << '}';
  }
  out << ']';
}

inline void write_revocation_trace_json(
  std::ostream & out, const std::vector<RevocationTraceEntry> & traces)
{
  out << "\"revocation_trace\":[";
  for (std::size_t i = 0; i < traces.size(); ++i) {
    const auto & item = traces[i]; if (i) {out << ',';}
    out << "{\"freeze_id\":" << item.freeze_id
      << ",\"source\":" << item.edge.source << ",\"target\":" << item.edge.target
      << ",\"old_cost\":"; write_finite_json(out, item.old_cost);
    out << ",\"old_cost_status\":"; write_currency_json_string(out, finite_json_status(item.old_cost));
    out << ",\"new_cost\":"; write_finite_json(out, item.new_cost);
    out << ",\"new_cost_status\":"; write_currency_json_string(out, finite_json_status(item.new_cost));
    out << ",\"matrix_revision\":" << item.matrix_revision << ",\"reason\":";
    write_currency_json_string(out, item.reason);
    out << '}';
  }
  out << ']';
}

inline void write_cost_update_trace_json(
  std::ostream & out, const std::vector<CostUpdateTraceEntry> & traces)
{
  out << "\"cost_update_trace\":[";
  for (std::size_t i = 0; i < traces.size(); ++i) {
    const auto & item = traces[i]; if (i) {out << ',';}
    out << "{\"freeze_id\":" << item.freeze_id
      << ",\"source\":" << item.edge.source << ",\"target\":" << item.edge.target
      << ",\"cost_before\":";
    write_finite_json(out, item.cost_before);
    out << ",\"cost_before_status\":";
    write_currency_json_string(out, finite_json_status(item.cost_before));
    out << ",\"cost_after\":";
    write_finite_json(out, item.cost_after);
    out << ",\"cost_after_status\":";
    write_currency_json_string(out, finite_json_status(item.cost_after));
    out << ",\"matrix_revision\":" << item.matrix_revision << ",\"reason\":";
    write_currency_json_string(out, item.reason);
    out << '}';
  }
  out << ']';
}

inline void write_action_identity_fields(
  std::ostream & out, const RealRosQueryDiagnostic & diagnostic)
{
  out << "\"query_id\":" << diagnostic.query_id
    << ",\"freeze_id\":" << diagnostic.source_identity.freeze_id
    << ",\"joint_snapshot_id\":" << diagnostic.source_identity.joint_snapshot_id
    << ",\"candidate_pool_snapshot_id\":"
    << diagnostic.source_identity.candidate_pool_snapshot_id
    << ",\"map_snapshot_id\":" << diagnostic.source_identity.map_snapshot_id
    << ",\"candidate_batch_id\":" << diagnostic.source_identity.candidate_batch_id
    << ",\"source\":" << diagnostic.edge.source
    << ",\"target\":" << diagnostic.edge.target;
}

inline void write_action_identity_json(
  std::ostream & out, const RealRosQueryDiagnostic & diagnostic)
{
  out << '{';
  write_action_identity_fields(out, diagnostic);
  out << '}';
}

inline void write_selection_trace_json(
  std::ostream & out, const std::vector<SelectionTraceEntry> & traces)
{
  out << "\"selection_trace\":[";
  for (std::size_t i = 0; i < traces.size(); ++i) {
    const auto & s = traces[i]; if (i) {out << ',';}
    out << "{\"decision_id\":" << s.decision_id
      << ",\"freeze_id\":" << s.freeze_id
      << ",\"matrix_revision_before\":" << s.matrix_revision_before
      << ",\"phase\":\"" << to_string(s.phase)
      << "\",\"mode\":\"" << to_string(s.mode)
      << "\",\"basis\":\"" << to_string(s.basis)
      << "\",\"status\":\"" << to_string(s.status)
      << "\",\"submitted_q_before\":" << s.submitted_q_before
      << ",\"dp_solver_count_after_selection\":" << s.dp_solver_count_after_selection
      << ",\"sensitivity_partial\":" << (s.sensitivity_partial ? "true" : "false")
      << ",\"current_first_target\":";
    if (s.current_first_target) {out << *s.current_first_target;} else {out << "null";}
    out << ",\"current_selected_sequence\":[";
    for (std::size_t j = 0; j < s.current_selected_sequence.size(); ++j) {
      if (j) {out << ',';} out << s.current_selected_sequence[j];
    }
    out << ']'
      << ",\"selected_edge\":";
    if (s.selected_edge) {
      out << "{\"source\":" << s.selected_edge->source << ",\"target\":" << s.selected_edge->target << '}';
    } else {out << "null";}
    out << ",\"risk_score\":"; write_optional_finite_json(out, s.risk_score);
    out << ",\"sensitivity_state\":";
    if (s.sensitivity_state) {out << '"' << to_string(*s.sensitivity_state) << '"';} else {out << "null";}
    out << ",\"sensitivity_score\":"; write_optional_finite_json(out, s.sensitivity_score);
    out << ",\"critical_delta\":"; write_optional_finite_json(out, s.critical_delta);
    out << ",\"phase2_candidates\":[";
    for (std::size_t j = 0; j < s.phase2_candidates.size(); ++j) {
      const auto & c = s.phase2_candidates[j]; if (j) {out << ',';}
      out << "{\"source\":" << c.edge.source << ",\"target\":" << c.edge.target
        << ",\"risk_valid\":" << (c.risk_valid ? "true" : "false")
        << ",\"risk_score\":";
      write_optional_finite_json(out, c.risk_score);
      out << ",\"sensitivity_evaluated\":" << (c.sensitivity_evaluated ? "true" : "false")
        << ",\"sensitivity_state\":";
      if (c.sensitivity_state) {out << '"' << to_string(*c.sensitivity_state) << '"';} else {out << "null";}
      out << ",\"sensitivity_score\":"; write_optional_finite_json(out, c.sensitivity_score);
      out << ",\"critical_delta\":"; write_optional_finite_json(out, c.critical_delta);
      out << ",\"priority_tier\":";
      if (c.priority_tier) {out << *c.priority_tier;} else {out << "null";}
      out << ",\"priority_score\":"; write_optional_finite_json(out, c.priority_score);
      out
        << ",\"selected\":" << (c.selected ? "true" : "false")
        << ",\"not_evaluated\":" << (c.not_evaluated ? "true" : "false") << '}';
    }
    out << "]}";
  }
  out << ']';
}

inline std::int64_t steady_time_ns(SteadyTimePoint value)
{
  return std::chrono::duration_cast<std::chrono::nanoseconds>(
    value.time_since_epoch()).count();
}

inline void write_refreeze_trace_json(
  std::ostream & out, const std::vector<RefreezeTraceEntry> & traces)
{
  out << "\"refreeze_trace\":[";
  for (std::size_t i = 0; i < traces.size(); ++i) {
    const auto & item = traces[i]; if (i) {out << ',';}
    out << "{\"decision_id\":" << item.decision_id
      << ",\"old_freeze_id\":" << item.old_freeze_id << ",\"new_freeze_id\":";
    if (item.new_freeze_id) {out << *item.new_freeze_id;} else {out << "null";}
    out << ",\"trigger_stage\":\"" << to_string(item.trigger_stage)
      << "\",\"trigger_reason\":"; write_currency_json_string(out, item.trigger_reason);
    out << ",\"old_session_id\":"; write_currency_json_string(out, item.old_session_id);
    out << ",\"old_batch_id\":" << item.old_batch_id << ",\"new_session_id\":";
    if (item.new_session_id) {write_currency_json_string(out, *item.new_session_id);} else {out << "null";}
    out << ",\"new_batch_id\":";
    if (item.new_batch_id) {out << *item.new_batch_id;} else {out << "null";}
    out << ",\"submitted_q_before\":" << item.submitted_q_before
      << ",\"submitted_q_after\":" << item.submitted_q_after
      << ",\"dp_count_before\":" << item.dp_count_before
      << ",\"dp_count_after\":" << item.dp_count_after
      << ",\"phase1_used_before\":" << item.phase1_used_before
      << ",\"phase1_used_after\":" << item.phase1_used_after
      << ",\"requested_at_steady_ns\":" << steady_time_ns(item.requested_at)
      << ",\"completed_at_steady_ns\":" << steady_time_ns(item.completed_at)
      << ",\"result\":\"" << to_string(item.acquire_status)
      << "\",\"activation_result\":";
    if (item.activation_status) {out << '"' << to_string(*item.activation_status) << '"';}
    else {out << "null";}
    out << ",\"reason\":"; write_currency_json_string(out, item.reason); out << '}';
  }
  out << ']';
}

inline void write_currency_json_string(std::ostream & out, const std::string & value)
{
  out << '"';
  for (const unsigned char ch : value) {
    if (ch == '\\' || ch == '"') {out << '\\' << static_cast<char>(ch);}
    else if (ch == '\n') {out << "\\n";}
    else if (ch == '\r') {out << "\\r";}
    else if (ch == '\t') {out << "\\t";}
    else if (ch < 0x20U) {
      static constexpr char hex[] = "0123456789abcdef";
      out << "\\u00" << hex[(ch >> 4U) & 0x0fU] << hex[ch & 0x0fU];
    } else {out << static_cast<char>(ch);}
  }
  out << '"';
}

inline std::int64_t currency_duration_ns(SteadyDuration value)
{
  return std::chrono::duration_cast<std::chrono::nanoseconds>(value).count();
}

inline const char * currency_diagnostic_event_string(RealRosCurrencyDiagnosticEvent event)
{
  switch (event) {
    case RealRosCurrencyDiagnosticEvent::INITIAL_FREEZE_CURRENCY:
      return "INITIAL_FREEZE_CURRENCY";
    case RealRosCurrencyDiagnosticEvent::DECISION_CURRENCY_OBSERVATION:
      return "DECISION_CURRENCY_OBSERVATION";
    case RealRosCurrencyDiagnosticEvent::PRE_SUBMIT_CURRENCY:
      return "PRE_SUBMIT_CURRENCY";
    case RealRosCurrencyDiagnosticEvent::QUERY_RESULT_CURRENCY:
      return "QUERY_RESULT_CURRENCY";
    case RealRosCurrencyDiagnosticEvent::CURRENCY_IDENTITY_MISMATCH:
      return "CURRENCY_IDENTITY_MISMATCH";
  }
  return "UNKNOWN";
}

inline void write_currency_geometry_json(
  std::ostream & out, const std::optional<CurrencyGeometryObservation> & geometry)
{
  if (!geometry) {out << "null"; return;}
  out << "{\"frame_id\":";
  write_currency_json_string(out, geometry->frame_id);
  out << ",\"width\":" << geometry->width
    << ",\"height\":" << geometry->height
    << ",\"resolution\":"; write_finite_json(out, geometry->resolution);
  out << ",\"resolution_status\":"; write_currency_json_string(out, finite_json_status(geometry->resolution));
  out << ",\"origin_x\":"; write_finite_json(out, geometry->origin_x);
  out << ",\"origin_x_status\":"; write_currency_json_string(out, finite_json_status(geometry->origin_x));
  out << ",\"origin_y\":"; write_finite_json(out, geometry->origin_y);
  out << ",\"origin_y_status\":"; write_currency_json_string(out, finite_json_status(geometry->origin_y));
  out << ",\"yaw\":"; write_finite_json(out, geometry->yaw);
  out << ",\"yaw_status\":"; write_currency_json_string(out, finite_json_status(geometry->yaw));
  out << '}';
}

// This is the canonical complete currency diagnostics serialization.  It is
// deliberately emitted without surrounding braces so production audit JSON
// can embed it alongside the other audit fields; callers that need a complete
// standalone document should wrap the result in braces.
inline void write_currency_diagnostics_json(
  std::ostream & out, const std::vector<RealRosCurrencyDiagnostic> & records,
  bool truncated, std::uint64_t dropped)
{
  out << "\"currency_diagnostics\":[";
  for (std::size_t i = 0; i < records.size(); ++i) {
    if (i) {out << ',';}
    const auto & item = records[i];
    out << "{\"observation_sequence\":" << item.observation_sequence
      << ",\"event\":";
    write_currency_json_string(out, currency_diagnostic_event_string(item.event));
    out << ",\"session_id\":";
    write_currency_json_string(out, item.session_id);
    out << ",\"batch_id\":" << item.batch_id
      << ",\"decision_id\":" << item.decision_id
      << ",\"freeze_id\":" << item.freeze_id;
    out << ",\"steady_offset_from_freeze_ns\":"
      << currency_duration_ns(item.steady_offset_from_freeze)
      << ",\"full_currency_observed\":" << (item.full ? "true" : "false")
      << ",\"full_currency_status\":";
    if (item.full) {
      write_currency_json_string(out, full_currency_status_string(item.full->status));
    } else {
      out << "null";
    }
    out << ",\"decision_hard_invalid\":"
      << (item.decision.hard_invalid() ? "true" : "false");
    out << ",\"rolling_matrix_eligible\":"
      << (item.decision.rolling_matrix_eligible ? "true" : "false");
    out << ",\"fresh_input_reentry_eligible\":"
      << (item.fresh_input_reentry_eligible ? "true" : "false")
      << ",\"recovery_classification\":";
    write_currency_json_string(out, item.recovery_classification);
    out << ",\"initial_freeze_failure_kind\":";
    write_currency_json_string(out, item.initial_freeze_failure_kind);
    if (item.full) {
      const auto & full = *item.full;
      out << ",\"occupancy_changed\":" << (full.occupancy_changed ? "true" : "false")
        << ",\"raw_cost_changed\":" << (full.raw_cost_changed ? "true" : "false")
        << ",\"candidate_changed\":" << (full.candidate_changed ? "true" : "false")
        << ",\"epoch_changed\":" << (full.epoch_changed ? "true" : "false")
        << ",\"geometry_incompatible\":" << (full.geometry_incompatible ? "true" : "false")
        << ",\"endpoints_changed\":" << (full.endpoints_changed ? "true" : "false")
        << ",\"explorer_params_changed\":" << (full.explorer_params_changed ? "true" : "false")
        << ",\"local_params_changed\":" << (full.local_params_changed ? "true" : "false")
        << ",\"planner_config_changed\":" << (full.planner_config_changed ? "true" : "false")
        << ",\"fence_changed\":" << (full.fence_changed ? "true" : "false")
        << ",\"source_missing\":" << (full.source_missing ? "true" : "false")
        << ",\"before_epoch\":" << full.before_epoch << ",\"after_epoch\":" << full.after_epoch
        << ",\"before_occupancy_receive\":" << full.before_occupancy_receive
        << ",\"after_occupancy_receive\":" << full.after_occupancy_receive
        << ",\"before_occupancy_content\":" << full.before_occupancy_content
        << ",\"after_occupancy_content\":" << full.after_occupancy_content
        << ",\"before_cost_receive\":" << full.before_cost_receive
        << ",\"after_cost_receive\":" << full.after_cost_receive
        << ",\"before_cost_content\":" << full.before_cost_content
        << ",\"after_cost_content\":" << full.after_cost_content
        << ",\"before_candidate_receive\":" << full.before_candidate_receive
        << ",\"after_candidate_receive\":" << full.after_candidate_receive
        << ",\"frozen_occupancy_geometry\":";
      write_currency_geometry_json(out, full.frozen_occupancy_geometry);
      out << ",\"current_occupancy_geometry\":";
      write_currency_geometry_json(out, full.current_occupancy_geometry);
      out << ",\"frozen_cost_geometry\":";
      write_currency_geometry_json(out, full.frozen_cost_geometry);
      out << ",\"current_cost_geometry\":";
      write_currency_geometry_json(out, full.current_cost_geometry);
      out << ",\"reasons\":[";
      for (std::size_t j = 0; j < full.reasons.size(); ++j) {
        if (j) {out << ',';}
        write_currency_json_string(out, full.reasons[j]);
      }
      out << ']';
    }
    out << '}';
  }
  out << "],\"currency_diagnostics_truncated\":" << (truncated ? "true" : "false")
    << ",\"dropped_currency_observation_count\":" << dropped
    << ",\"currency_observability_bounds\":{\"max_record_bytes\":"
    << kCurrencyObservationMaxRecordBytes
    << ",\"max_episode_bytes\":" << kCurrencyObservationMaxEpisodeBytes
    << ",\"payload_mode\":\"METADATA_ONLY\",\"payload_truncated\":false}";
}

inline std::string serialize_currency_diagnostics_json(
  const std::vector<RealRosCurrencyDiagnostic> & records, bool truncated,
  std::uint64_t dropped)
{
  std::ostringstream out;
  out << '{';
  write_currency_diagnostics_json(out, records, truncated, dropped);
  out << '}';
  return out.str();
}
struct RealProbeWorkerOutcome
{
  std::optional<DecisionResult> result;
  std::string exception_reason;
};

inline RealProbeWorkerOutcome run_real_probe_worker(
  const std::function<DecisionResult()> & operation) noexcept
{
  try {
    return {operation(), {}};
  } catch (const std::exception & error) {
    return {std::nullopt, error.what()};
  } catch (...) {
    return {std::nullopt, "unknown decision worker exception"};
  }
}

enum class RealProbeVerificationLevel {NOT_VERIFIED, LEVEL_1, LEVEL_2, LEVEL_3};

struct RealProbeEvidence
{
  std::string runtime_source;
  bool real_action_attempted{};
  bool real_action_completed{};
  bool real_admission_accepted{};
  bool real_cost_applied{};
  bool final_dp_completed{};
  RealProbeVerificationLevel achieved{RealProbeVerificationLevel::NOT_VERIFIED};
  std::string reason;
};

inline RealProbeEvidence classify_real_probe_evidence(
  bool real_transport, const std::optional<DecisionResult> & result,
  const std::vector<RealRosQueryDiagnostic> & diagnostics)
{
  RealProbeEvidence evidence;
  evidence.runtime_source = real_transport ? "REAL_RCLCPP_NAV2_TRANSPORT" : "SYNTHETIC_OR_DISABLED";
  if (!real_transport) {evidence.reason = "REAL_ACTION_NOT_REQUESTED"; return evidence;}
  for (const auto & item : diagnostics) {
    evidence.real_action_attempted = evidence.real_action_attempted || item.execution.goal_sent;
    evidence.real_action_completed = evidence.real_action_completed ||
      item.execution.action_terminal_confirmed;
  }
  if (!evidence.real_action_attempted) {evidence.reason = "REAL_ACTION_NOT_SUBMITTED"; return evidence;}
  if (!evidence.real_action_completed) {evidence.reason = "REAL_ACTION_NOT_COMPLETED"; return evidence;}
  evidence.achieved = RealProbeVerificationLevel::LEVEL_1;
  if (!result) {evidence.reason = "DECISION_WORKER_EXCEPTION"; return evidence;}
  for (const auto & trace : result->query_trace) {
    evidence.real_admission_accepted = evidence.real_admission_accepted || trace.admission_accepted;
  }
  evidence.real_cost_applied = !result->cost_update_trace.empty();
  if (!evidence.real_admission_accepted || !evidence.real_cost_applied) {
    evidence.reason = "REAL_ADMISSION_NOT_ACCEPTED"; return evidence;
  }
  evidence.achieved = RealProbeVerificationLevel::LEVEL_2;
  evidence.final_dp_completed = result->selection_status == DecisionSelectionStatus::ONLINE_SELECTED &&
    !result->selected_sequence.empty();
  if (!evidence.final_dp_completed) {evidence.reason = "FINAL_DP_NOT_COMPLETED"; return evidence;}
  evidence.achieved = RealProbeVerificationLevel::LEVEL_3;
  evidence.reason = "REAL_DECISION_CLOSED_LOOP_VERIFIED";
  return evidence;
}

inline DecisionCycleConfig with_effective_horizon(
  DecisionCycleConfig config, const RosFrozenDecisionBundle & bundle)
{
  config.horizon = bundle.effective_horizon;
  return config;
}

inline const char * to_string(RealProbeVerificationLevel value) noexcept
{
  switch (value) {
    case RealProbeVerificationLevel::NOT_VERIFIED: return "NOT_VERIFIED";
    case RealProbeVerificationLevel::LEVEL_1: return "LEVEL-1 REAL_ACTION_VERIFIED";
    case RealProbeVerificationLevel::LEVEL_2: return "LEVEL-2 REAL_ADMISSION_VERIFIED";
    case RealProbeVerificationLevel::LEVEL_3: return "LEVEL-3 REAL_DECISION_CLOSED_LOOP_VERIFIED";
  }
  return "NOT_VERIFIED";
}
}  // namespace tag_ch2::ros_adapter
