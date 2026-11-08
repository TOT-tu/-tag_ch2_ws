#include "tag_ch2_ros_adapter/tag_ch2_online_admission.hpp"

#include <cassert>
#include <chrono>
#include <iostream>

using namespace tag_ch2::ros_adapter;

namespace
{
PlannerObservation valid_observation()
{
  PlannerObservation p;
  const auto t = std::chrono::steady_clock::now();
  p.original_status = PlannerQueryStatus::STALE;
  p.action_status = PlannerExecutionStatus::SUCCESS;
  p.nav2_error_code = 0;
  p.diagnostic_refined_cost = 4.5;
  p.submitted_at = t;
  p.completed_at = t + std::chrono::milliseconds(10);
  p.used_at = t + std::chrono::milliseconds(20);
  p.valid_path = true;
  p.identity_compatible = true;
  p.action_cleanup_confirmed = true;
  p.cleanup = CleanupStatus::CONFIRMED;
  p.planner = {"/compute_path_to_pose", "GridBased", true, "cfg-hash", "test", 1};
  p.at_submit.status = FullCurrencyStatus::CURRENT;
  p.at_complete.status = FullCurrencyStatus::CURRENT;
  p.at_use.status = FullCurrencyStatus::STALE;
  p.at_use.occupancy_changed = true;
  return p;
}
}

int main()
{
  auto online = admit_cost(valid_observation());
  assert(online.admission == CostAdmission::ONLINE_ESTIMATE);
  assert(online.online_usable_cost && *online.online_usable_cost == 4.5);

  auto hard = valid_observation();
  hard.at_use.raw_cost_changed = true;
  assert(admit_cost(hard).admission == CostAdmission::DIAGNOSTIC_ONLY);

  auto identity = valid_observation();
  identity.identity_compatible = false;
  assert(admit_cost(identity).admission == CostAdmission::NO_RESULT);

  auto expired = valid_observation();
  expired.used_at = expired.completed_at + std::chrono::seconds(6);
  assert(admit_cost(expired).admission == CostAdmission::DIAGNOSTIC_ONLY);

  auto failed = valid_observation();
  failed.action_status = PlannerExecutionStatus::TIMEOUT;
  assert(admit_cost(failed).admission == CostAdmission::NO_RESULT);

  FrozenDecisionIdentity a;
  a.run_id = 1; a.decision_id = 2; a.freeze_id = 3;
  const auto json = frozen_identity_json(a);
  assert(json.find("\"run_id\":\"1\"") != std::string::npos);
  assert(json.find("\"freeze_id\":\"3\"") != std::string::npos);
  std::cout << "D-Fix-1 online admission synthetic tests passed\n";
}
