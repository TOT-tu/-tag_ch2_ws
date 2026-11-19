#pragma once

#include "tag_ch2_ros_adapter/tag_ch2_planner_action_executor.hpp"

#include <nlohmann/json.hpp>

namespace tag_ch2::ros_adapter
{

// Production serializer shared by the controlled probe and offline
// cross-language evidence tests.  It does not infer missing raw observations.
nlohmann::json serialize_planner_action_execution_result(
  const PlannerActionExecutionResult & value);

}  // namespace tag_ch2::ros_adapter
