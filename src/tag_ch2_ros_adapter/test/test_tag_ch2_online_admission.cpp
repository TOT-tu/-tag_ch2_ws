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
  p.evidence_bound = true;
  p.query_identity_complete = true;
  p.action_cleanup_confirmed = true;
  p.cleanup = CleanupStatus::CONFIRMED;
  p.planner = {"/compute_path_to_pose", "GridBased", true, "cfg-hash", "test", 1};
  p.at_submit.status = FullCurrencyStatus::CURRENT;
  p.at_complete.status = FullCurrencyStatus::CURRENT;
  p.at_use.status = FullCurrencyStatus::STALE;
  p.at_use.occupancy_changed = true;
  p.source_identity.joint_snapshot_id = 1;
  p.source_identity.candidate_pool_snapshot_id = 2;
  p.source_identity.map_snapshot_id = 3;
  p.source_identity.map_epoch = 0;
  p.source_identity.occupancy_content_version = 5;
  p.source_identity.cost_content_version = 6;
  p.source_identity.candidate_session_id = "session";
  p.source_identity.candidate_batch_id = 7;
  p.source_identity.source_revision = "revision";
  p.source_identity.explorer_parameter_fingerprint = 8;
  p.source_identity.local_parameter_version = 9;
  p.source_identity.source_node_id = 0;
  p.source_identity.target_node_id = 1;
  p.query_identity.joint_snapshot_id = 1;
  p.query_identity.candidate_pool_snapshot_id = 2;
  p.query_identity.map_snapshot_id = 3;
  p.query_identity.map_epoch = 0;
  p.query_identity.occupancy_content_version = 5;
  p.query_identity.cost_content_version = 6;
  p.query_identity.candidate_session_id = "session";
  p.query_identity.candidate_batch_id = 7;
  p.query_identity.source_revision = "revision";
  p.query_identity.parameter_fingerprint = 8;
  p.query_identity.local_parameter_version = 9;
  p.query_identity.source_node_id = 0;
  p.query_identity.target_node_id = 1;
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

  auto missing_query_identity = valid_observation();
  missing_query_identity.query_identity.joint_snapshot_id = 0;
  assert(admit_cost(missing_query_identity).admission == CostAdmission::NO_RESULT);

  auto complete_hard_failure = valid_observation();
  complete_hard_failure.at_complete.raw_cost_changed = true;
  assert(admit_cost(complete_hard_failure).admission == CostAdmission::DIAGNOSTIC_ONLY);

  auto expired = valid_observation();
  expired.used_at = expired.completed_at + std::chrono::seconds(6);
  assert(admit_cost(expired).admission == CostAdmission::DIAGNOSTIC_ONLY);

  auto failed = valid_observation();
  failed.action_status = PlannerExecutionStatus::TIMEOUT;
  assert(admit_cost(failed).admission == CostAdmission::NO_RESULT);

  FrozenDecisionIdentity a;
  a.run_id = 9007199254740993ULL; a.decision_id = 2; a.freeze_id = 3;
  a.candidate_session_id = "quote\\slash";
  const auto json = frozen_identity_json(a);
  assert(json.find("\"run_id\":\"9007199254740993\"") != std::string::npos);
  assert(json.find("\"freeze_id\":\"3\"") != std::string::npos);
  assert(json.find("quote\\\\slash") != std::string::npos);
  std::cout << "D-Fix-1 online admission synthetic tests passed\n";
}
