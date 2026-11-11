#pragma once

#include "tag_ch2_ros_adapter/tag_ch2_planner_action_executor.hpp"

namespace tag_ch2::ros_adapter
{

// This is the B3 timer-side transition after the batch deadline.  It never
// clears an active query: request_stop() initiates the existing cleanup and
// tick() continues driving its deadline until the executor reports terminal.
bool drive_b3_total_deadline_cleanup(
  PlannerActionExecutor & executor, PlannerActionExecutor::Clock::time_point now);

}  // namespace tag_ch2::ros_adapter
