#include "tag_ch2_ros_adapter/tag_ch2_b3_action_scheduler.hpp"

namespace tag_ch2::ros_adapter
{

bool drive_b3_total_deadline_cleanup(
  PlannerActionExecutor & executor, PlannerActionExecutor::Clock::time_point now)
{
  executor.request_stop(now);
  executor.tick(now);
  return !executor.has_active_query();
}

}  // namespace tag_ch2::ros_adapter
