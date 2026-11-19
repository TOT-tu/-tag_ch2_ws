#pragma once

#include "tag_ch2_ros_adapter/tag_ch2_planner_query_contract.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace tag_ch2::ros_adapter
{

// C2 reference-planning input.  This is deliberately independent of the B3
// frozen-snapshot identity: callers must not manufacture an online request in
// order to use the controlled reference environment.
struct ControlledEdgeRequest
{
  static constexpr const char * C3_BINDING_SCHEMA = "tag_ch2_c3_attempt_binding_v1";
  std::string problem_id;
  std::string reference_context_id;
  std::string baseline_hash;
  std::size_t source_node_id{};
  std::size_t target_node_id{};
  PlannerPose start;
  PlannerPose goal;
  std::string action_name;
  std::string planner_id;
  bool use_start{true};
  double target_information_gain{};
  double heuristic_cost{};
  UnifiedCostConfig unified_cost;
  // SHA-256 of the exact C1 directed-relations row used to build this value.
  std::string relation_identity;
  // Optional C3-2.2 binding.  Absence preserves historical C2 request behavior.
  std::optional<std::string> c3_attempt_binding_schema;
  std::optional<std::string> batch_id;
  std::optional<std::size_t> relation_index;
  std::optional<std::size_t> attempt_sequence;
  std::optional<std::string> attempt_id;
};

struct ControlledQueryResult
{
  PlannerQueryStatus status{PlannerQueryStatus::INVALID_REQUEST};
  std::string problem_id;
  std::string reference_context_id;
  std::string baseline_hash;
  std::size_t source_node_id{};
  std::size_t target_node_id{};
  PlannerPose requested_start;
  PlannerPose requested_goal;
  std::int32_t planner_error_code{};
  std::string planner_message;
  std::optional<double> elapsed_seconds;
  std::optional<double> nav2_planning_seconds;
  std::optional<Point2d> path_start;
  std::optional<Point2d> path_goal;
  std::optional<double> path_polyline_length;
  std::optional<UnifiedEdgeCost> unified_cost;
  std::optional<double> refined_cost;
  std::string reason;
};

// Pure C2 result adaptation.  It intentionally has no B3 currency or
// Admission side effect; only the controlled request contract is checked.
ControlledQueryResult adapt_controlled_execution_result(
  const ControlledEdgeRequest & request, const PlannerExecutionResult & result);

bool controlled_request_is_valid(const ControlledEdgeRequest & request, std::string * reason = nullptr);

}  // namespace tag_ch2::ros_adapter
