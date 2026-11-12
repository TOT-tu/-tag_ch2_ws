#pragma once

#include "tag_ch2_ros_adapter/tag_ch2_decision_ros_bridge.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_real_decision_oracle.hpp"

#include <functional>
#include <exception>
#include <optional>
#include <string>
#include <vector>
#include <sstream>

namespace tag_ch2::ros_adapter
{
inline std::string serialize_currency_diagnostics_json(
  const std::vector<RealRosCurrencyDiagnostic> & records, bool truncated,
  std::uint64_t dropped)
{
  auto quote = [](const std::string & value) {
      std::ostringstream out; out << '"';
      for (const char ch : value) {if (ch == '"' || ch == '\\') {out << '\\';} out << ch;}
      out << '"'; return out.str();
    };
  std::ostringstream out; out << "{\"currency_diagnostics\":[";
  for (std::size_t i = 0; i < records.size(); ++i) {
    if (i) {out << ',';} const auto & item = records[i];
    out << "{\"observation_sequence\":" << item.observation_sequence
      << ",\"full_currency_observed\":" << (item.full ? "true" : "false")
      << ",\"full_currency_status\":";
    if (item.full) {out << quote(full_currency_status_string(item.full->status));} else {out << "null";}
    out << ",\"decision_hard_invalid\":" << (item.decision.hard_invalid() ? "true" : "false") << '}';
  }
  out << "],\"currency_diagnostics_truncated\":" << (truncated ? "true" : "false")
    << ",\"dropped_currency_observation_count\":" << dropped << '}';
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
