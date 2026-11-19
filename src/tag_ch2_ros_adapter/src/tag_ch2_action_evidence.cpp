#include "tag_ch2_ros_adapter/tag_ch2_action_evidence.hpp"

namespace tag_ch2::ros_adapter
{

nlohmann::json serialize_planner_action_execution_result(
  const PlannerActionExecutionResult & value)
{
  nlohmann::json goal_accepted = value.goal_accepted ? nlohmann::json(*value.goal_accepted) : nullptr;
  nlohmann::json observed_terminal = value.observed_action_terminal ?
    nlohmann::json(*value.observed_action_terminal) : nullptr;
  nlohmann::json observed_error = value.observed_planner_error_code ?
    nlohmann::json(*value.observed_planner_error_code) : nullptr;
  nlohmann::json raw_path = nlohmann::json::array();
  for (const auto & point : value.execution.path) {
    raw_path.push_back({{"x", point.x}, {"y", point.y}});
  }
  return nlohmann::json{
    {"submission", to_string(value.submission)},
    {"state", to_string(value.state)},
    {"source", to_string(value.source)},
    {"goal_sent", value.goal_sent},
    {"goal_accepted", goal_accepted},
    {"action_terminal_confirmed", value.action_terminal_confirmed},
    {"observed_action_terminal", observed_terminal},
    {"observed_planner_error_code", observed_error},
    {"timeout_locked", value.timeout_locked},
    {"status", to_string(value.status)},
    {"effective_query_status", to_string(value.status)},
    // Keep the historical C2 field names and values intact.
    {"raw_action_terminal", value.execution.raw_action_terminal},
    {"planner_error_code", value.execution.planner_error_code},
    {"planner_message", value.execution.planner_message},
    {"path_frame_id", value.execution.path_frame_id},
    {"path_point_count", value.execution.path.size()},
    {"raw_path", raw_path},
    {"cleanup", static_cast<int>(value.cleanup)},
    {"cleanup_status", static_cast<int>(value.cleanup)},
    {"cancel_requested", value.cancel_requested},
    {"cancel_response_received", value.cancel_response_received},
    {"cancel_response_accepted", value.cancel_response_accepted},
    {"reason", value.reason}};
}

}  // namespace tag_ch2::ros_adapter
