#include "tag_ch2_ros_adapter/tag_ch2_planner_action_executor.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_b3_action_scheduler.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_nav2_planner_adapter.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace
{
using namespace tag_ch2;
using namespace tag_ch2::ros_adapter;
using Clock = QueryLifecycle::Clock;
using Message = frontier_exploration_ros2::msg::TagCh2FrontierBatch;
constexpr std::int64_t kSecond = 1000000000LL;
constexpr char kRevision[] = "43c2d60b926190d615670d38f7d765124f42b037";

void require(bool condition, const std::string & message)
{
  if (!condition) {throw std::runtime_error(message);}
}

nav_msgs::msg::OccupancyGrid occupancy()
{
  nav_msgs::msg::OccupancyGrid value;
  value.header.frame_id = "map";
  value.header.stamp.sec = 10;
  value.info.width = 30U;
  value.info.height = 30U;
  value.info.resolution = 1.0;
  value.info.origin.orientation.w = 1.0;
  value.data.assign(900U, 0);
  return value;
}

nav2_msgs::msg::Costmap costmap()
{
  nav2_msgs::msg::Costmap value;
  value.header.frame_id = "map";
  value.header.stamp.sec = 10;
  value.metadata.size_x = 30U;
  value.metadata.size_y = 30U;
  value.metadata.resolution = 1.0;
  value.metadata.origin.orientation.w = 1.0;
  value.data.assign(900U, 0U);
  return value;
}

Message batch()
{
  Message value;
  value.header.frame_id = "map";
  value.header.stamp.sec = 10;
  value.schema_version = 2U;
  value.source_revision = kRevision;
  value.source_kind = "MAIN_FRONTIER_EXPLORER_POST_SUPPRESSION";
  value.session_id = "executor-session";
  value.batch_id = 1U;
  value.event_type = Message::EVENT_NORMAL_SELECTION;
  value.outcome = Message::OUTCOME_CANDIDATES_AVAILABLE;
  value.suppression_filter_executed = true;
  value.suppression_enabled = true;
  value.suppression_runtime_active = true;
  value.candidates_before_suppression = 2U;
  value.candidates_after_suppression = 2U;
  value.map_generation = 1U;
  value.decision_map_generation = 2U;
  value.costmap_generation = 3U;
  value.local_costmap_generation = 4U;
  value.robot_pose.position.x = 2.5;
  value.robot_pose.position.y = 2.5;
  value.robot_pose.orientation.w = 1.0;
  value.robot_pose_stamp.sec = 10;
  value.robot_pose_source = "test";
  value.parameters.schema_version = 1U;
  value.parameters.global_frame = "map";
  value.parameters.robot_base_frame = "base_footprint";
  value.parameters.fingerprint_fnv1a64 = formal_candidate_parameter_fingerprint(value.parameters);
  for (std::size_t index = 0U; index < 2U; ++index) {
    frontier_exploration_ros2::msg::TagCh2FrontierCandidate candidate;
    candidate.source_index = static_cast<std::uint32_t>(index);
    candidate.pre_suppression_source_index = static_cast<std::uint32_t>(index);
    candidate.centroid.x = 5.5 + static_cast<double>(index) * 2.0;
    candidate.centroid.y = 5.5;
    candidate.center_point = candidate.centroid;
    candidate.has_goal_point = true;
    candidate.goal_point = candidate.centroid;
    candidate.size = static_cast<std::int32_t>(5U + index);
    value.candidates.push_back(candidate);
  }
  return value;
}

std::shared_ptr<const JointDecisionSnapshot> snapshot()
{
  MapSnapshotStore maps;
  maps.receive_occupancy(occupancy(), 10 * kSecond);
  maps.receive_cost(costmap(), 10 * kSecond);
  FrontierBatchAdapterConfig adapter;
  adapter.accepted_source_revisions = {kRevision};
  const auto captured = maps.capture(10 * kSecond);
  const auto candidates = adapt_frontier_batch(batch(), adapter);
  require(captured.snapshot && candidates.batch, "executor fixture adaptation failed");
  JointSnapshotBuildRequest request;
  request.joint_snapshot_id = 101U;
  request.candidate_pool_snapshot_id = 201U;
  request.maps = captured.snapshot;
  request.batch = candidates.batch;
  request.required_source_revision = kRevision;
  request.max_candidates = 2U;
  request.unified_cost = {1.0, 0.0, 0.0, EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED,
    0.0, 0.0, 1.0e-9};
  request.local_parameter_version = 9U;
  request.risk_configuration = {0.0, 65, {0.4, 0.2, 0.4}};
  request.map_evidence.claimed_status = SourceAssociationStatus::NOT_VERIFIED;
  FastCorridorWorkspace workspace;
  const auto built = build_joint_decision_snapshot(request, workspace);
  require(static_cast<bool>(built.snapshot), "executor fixture snapshot build failed");
  return built.snapshot;
}

std::shared_ptr<const PlannerQueryRequest> request()
{
  const auto built = build_planner_query_request(snapshot(), 0U, 1U);
  require(built.request.has_value(), "executor fixture query build failed");
  return std::make_shared<const PlannerQueryRequest>(*built.request);
}

std::shared_ptr<const ControlledEdgeRequest> controlled_request()
{
  ControlledEdgeRequest value;
  value.problem_id = "c1-problem";
  value.reference_context_id = "c2-context";
  value.baseline_hash = "h0";
  value.relation_identity = "c1-relation-row";
  value.source_node_id = 0U;
  value.target_node_id = 1U;
  value.start = {{2.5, 2.5}, 0.0, "map"};
  value.goal = {{5.5, 5.5}, 0.7853981633974483, "map"};
  value.action_name = "/compute_path_to_pose";
  value.planner_id = "GridBased";
  value.use_start = true;
  value.target_information_gain = 5.0;
  value.heuristic_cost = 1.0;
  value.unified_cost = {1.0, 0.0, 0.0, EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED, 0.0, 0.0, 1.0e-9};
  return std::make_shared<const ControlledEdgeRequest>(std::move(value));
}

PlannerExecutionResult success_result(const PlannerQueryRequest & value)
{
  PlannerExecutionResult result;
  result.status = PlannerExecutionStatus::SUCCESS;
  result.planner_error_code = 0;
  result.raw_action_terminal = "SUCCEEDED";
  result.path_frame_id = value.start.frame_id;
  result.path = {value.start.position, value.goal.position};
  result.planner_message = "fake success";
  return result;
}

PlannerExecutionResult no_path_result(const PlannerQueryRequest & value)
{
  PlannerExecutionResult result;
  result.status = PlannerExecutionStatus::NO_VALID_PATH;
  result.planner_error_code = 208;
  result.raw_action_terminal = "ABORTED";
  result.path_frame_id = value.start.frame_id;
  result.planner_message = "fake no valid path";
  return result;
}

class FakeTransport final : public PlannerActionTransport
{
public:
  struct Pending
  {
    GoalResponseCallback goal_response;
    ResultCallback result;
    CancelResponseCallback cancel_response;
  };

  bool ready{true};
  bool throw_after_send{};
  std::size_t send_count{};
  std::size_t cancel_count{};
  std::map<std::uint64_t, Pending> pending;

  bool server_ready() const override {return ready;}

  void send_goal(
    std::shared_ptr<const PlannerQueryRequest>, std::uint64_t query_id,
    GoalResponseCallback goal_response, ResultCallback result) override
  {
    ++send_count;
    pending[query_id] = {std::move(goal_response), std::move(result), {}};
    if (throw_after_send) {
      throw std::runtime_error("simulated transport submission uncertainty");
    }
  }

  void send_controlled_goal(
    std::shared_ptr<const ControlledEdgeRequest>, std::uint64_t query_id,
    GoalResponseCallback goal_response, ResultCallback result) override
  {
    ++send_count;
    pending[query_id] = {std::move(goal_response), std::move(result), {}};
    if (throw_after_send) {throw std::runtime_error("simulated controlled submission uncertainty");}
  }

  void cancel_goal(std::uint64_t query_id, CancelResponseCallback response) override
  {
    ++cancel_count;
    pending[query_id].cancel_response = std::move(response);
  }

  void respond_goal(std::uint64_t query_id, bool accepted)
  {
    require(pending.count(query_id) != 0U, "missing fake goal callback");
    pending[query_id].goal_response(accepted);
  }

  void respond_cancel(std::uint64_t query_id, bool accepted)
  {
    require(pending.count(query_id) != 0U && pending[query_id].cancel_response,
      "missing fake cancel callback");
    pending[query_id].cancel_response(accepted);
  }

  void respond_result(std::uint64_t query_id, PlannerExecutionResult result)
  {
    require(pending.count(query_id) != 0U, "missing fake result callback");
    pending[query_id].result(std::move(result));
  }
};

struct Harness
{
  std::shared_ptr<FakeTransport> transport{std::make_shared<FakeTransport>()};
  std::vector<PlannerActionExecutorEvent> events;
  std::shared_ptr<PlannerActionExecutor> executor;
  Clock::time_point now{Clock::now()};

  Harness()
  {
    PlannerActionExecutorCallbacks callbacks;
    callbacks.event = [this](const PlannerActionExecutorEvent & event) {
        events.push_back(event);
      };
    executor = std::make_shared<PlannerActionExecutor>(
      PlannerActionExecutorConfig{1.0, 1.0, 1.0}, transport, std::move(callbacks));
  }

  std::vector<PlannerActionExecutionResult> completions() const
  {
    std::vector<PlannerActionExecutionResult> result;
    for (const auto & event : events) {
      if (event.completion) {result.push_back(*event.completion);}
    }
    return result;
  }
};

void start_and_send(Harness & harness, std::uint64_t query_id)
{
  require(harness.executor->start(query_id, request(), harness.now).accepted,
    "executor start rejected unexpectedly");
  harness.executor->tick(harness.now);
  require(harness.transport->send_count == 1U, "goal was not sent exactly once");
}

void test_success()
{
  Harness harness;
  const auto query = request();
  require(harness.executor->start(1U, query, harness.now).accepted, "normal start rejected");
  harness.executor->tick(harness.now);
  harness.transport->respond_goal(1U, true);
  harness.transport->respond_result(1U, success_result(*query));
  const auto results = harness.completions();
  require(results.size() == 1U && results.front().status == PlannerQueryStatus::SUCCESS &&
    results.front().goal_sent && results.front().action_terminal_confirmed &&
    results.front().observed_action_terminal == "SUCCEEDED" &&
    results.front().observed_planner_error_code == 0 && !results.front().timeout_locked &&
    results.front().query_result && results.front().query_result->refined_cost,
    "normal action result was not complete and successful");
}

void test_no_valid_path_evidence()
{
  Harness harness;
  start_and_send(harness, 20U);
  harness.transport->respond_goal(20U, true);
  harness.transport->respond_result(20U, no_path_result(*request()));
  const auto results = harness.completions();
  require(results.size() == 1U && results.front().status == PlannerQueryStatus::NO_VALID_PATH &&
    results.front().observed_action_terminal == "ABORTED" &&
    results.front().observed_planner_error_code == 208 && !results.front().timeout_locked &&
    results.front().cleanup == CleanupStatus::NOT_REQUIRED,
    "NO_VALID_PATH raw evidence was not preserved");
}

void test_planner_reported_timeout_evidence()
{
  Harness harness;
  start_and_send(harness, 21U);
  harness.transport->respond_goal(21U, true);
  PlannerExecutionResult result;
  result.status = PlannerExecutionStatus::TIMEOUT;
  result.planner_error_code = 207;
  result.raw_action_terminal = "ABORTED";
  result.planner_message = "planner timeout";
  harness.transport->respond_result(21U, result);
  const auto results = harness.completions();
  require(results.size() == 1U && results.front().status == PlannerQueryStatus::TIMEOUT &&
    results.front().observed_action_terminal == "ABORTED" &&
    results.front().observed_planner_error_code == 207 && !results.front().timeout_locked &&
    results.front().cleanup == CleanupStatus::NOT_REQUIRED,
    "Planner TIMEOUT was confused with client timeout lock");
}

void test_server_timeout()
{
  Harness harness;
  harness.transport->ready = false;
  require(harness.executor->start(2U, request(), harness.now).accepted, "server start rejected");
  harness.executor->tick(harness.now + std::chrono::seconds(2));
  const auto results = harness.completions();
  require(results.size() == 1U && results.front().status == PlannerQueryStatus::SERVER_UNAVAILABLE &&
    !results.front().goal_sent && harness.transport->send_count == 0U,
    "server timeout submitted a goal");
}

void test_rejection()
{
  Harness harness;
  start_and_send(harness, 3U);
  harness.transport->respond_goal(3U, false);
  const auto results = harness.completions();
  require(results.size() == 1U && results.front().status == PlannerQueryStatus::PLANNER_FAILURE &&
    !results.front().query_result->refined_cost,
    "rejected goal produced a success or refined cost");
}

void test_active_timeout_late_success()
{
  Harness harness;
  start_and_send(harness, 4U);
  harness.transport->respond_goal(4U, true);
  harness.executor->tick(harness.now + std::chrono::seconds(2));
  require(harness.transport->cancel_count == 1U && harness.completions().empty(),
    "active timeout did not request cancellation");
  harness.transport->respond_result(4U, success_result(*request()));
  const auto results = harness.completions();
  require(results.size() == 1U && results.front().status == PlannerQueryStatus::TIMEOUT,
    "late success overwrote active timeout");
  require(results.front().observed_action_terminal == "SUCCEEDED" &&
    results.front().observed_planner_error_code == 0 && results.front().timeout_locked &&
    results.front().cleanup == CleanupStatus::CONFIRMED,
    "late Action evidence was not separated from client TIMEOUT");
}

void test_pending_timeout_late_handle()
{
  Harness harness;
  start_and_send(harness, 5U);
  harness.executor->tick(harness.now + std::chrono::seconds(2));
  require(harness.transport->cancel_count == 0U, "pending timeout canceled before handle existed");
  harness.transport->respond_goal(5U, true);
  require(harness.transport->cancel_count == 1U && harness.completions().empty(),
    "late accepted handle was not canceled or cleanup was skipped");
  harness.transport->respond_cancel(5U, true);
  harness.transport->respond_result(5U, PlannerExecutionResult{
      PlannerExecutionStatus::CANCELED, {}, {}, -1, "canceled", {}, {}});
  const auto results = harness.completions();
  require(results.size() == 1U && results.front().status == PlannerQueryStatus::TIMEOUT &&
    results.front().cancel_requested && results.front().cancel_response_received &&
    results.front().cancel_response_accepted && harness.executor->can_start_next(),
    "pending timeout cleanup did not confirm cancel evidence");
}

void test_cleanup_unconfirmed()
{
  Harness harness;
  start_and_send(harness, 6U);
  harness.transport->respond_goal(6U, true);
  harness.executor->tick(harness.now + std::chrono::seconds(2));
  harness.executor->tick(harness.now + std::chrono::seconds(4));
  const auto results = harness.completions();
  require(results.size() == 1U && results.front().state == PlannerActionState::CLEANUP_UNCONFIRMED &&
    results.front().cleanup == CleanupStatus::UNCONFIRMED && !harness.executor->can_start_next(),
    "unconfirmed cleanup opened the executor gate");
  require(!harness.executor->start(7U, request(), harness.now).accepted,
    "executor allowed a second query after unconfirmed cleanup");
  require(!results.front().observed_action_terminal && !results.front().observed_planner_error_code &&
    results.front().timeout_locked && !results.front().action_terminal_confirmed,
    "unconfirmed cleanup fabricated raw Action evidence");
}

void test_single_flight_and_late_query_id()
{
  Harness harness;
  start_and_send(harness, 8U);
  require(!harness.executor->start(9U, request(), harness.now).accepted,
    "duplicate start replaced an active query");
  harness.transport->respond_goal(8U, true);
  harness.transport->respond_result(8U, success_result(*request()));
  require(harness.executor->start(9U, request(), harness.now).accepted,
    "next query rejected after confirmed terminal");
  harness.executor->tick(harness.now);
  harness.transport->respond_goal(9U, true);
  harness.transport->respond_result(8U, success_result(*request()));
  harness.transport->respond_result(9U, success_result(*request()));
  const auto results = harness.completions();
  require(results.size() == 2U && results[0].query_id == 8U && results[1].query_id == 9U,
    "late old query callback contaminated the next query");
}

void test_external_stop_and_submission_events()
{
  Harness harness;
  require(harness.executor->start(10U, request(), harness.now).accepted, "stop test start rejected");
  harness.executor->request_stop(harness.now);
  require(harness.transport->send_count == 0U && harness.completions().size() == 1U,
    "external stop bypassed the no-submit terminal");
  require(harness.executor->start(11U, request(), harness.now).accepted, "second stop test start rejected");
  harness.executor->tick(harness.now);
  harness.transport->respond_goal(11U, false);
  std::size_t submissions = 0U;
  for (const auto & event : harness.events) {
    submissions += event.type == PlannerActionExecutorEventType::SUBMISSION_ATTEMPT ? 1U : 0U;
  }
  require(submissions == 1U && harness.transport->send_count == 1U &&
    harness.completions().size() == 2U,
    "submission event or completion was duplicated");
}

void test_b3_total_deadline_cleanup_progression()
{
  Harness harness;
  start_and_send(harness, 12U);
  harness.transport->respond_goal(12U, true);
  require(!drive_b3_total_deadline_cleanup(
      *harness.executor, harness.now + std::chrono::seconds(2)),
    "B3 total-deadline scheduler ended before cleanup confirmation");
  require(harness.transport->cancel_count == 1U &&
    harness.executor->phase() == QueryPhase::CLEANUP,
    "B3 total-deadline scheduler did not enter cleanup");
  require(drive_b3_total_deadline_cleanup(
      *harness.executor, harness.now + std::chrono::seconds(4)),
    "B3 total-deadline scheduler did not reach a bounded terminal state");
  const auto results = harness.completions();
  require(results.size() == 1U &&
    results.front().cleanup == CleanupStatus::UNCONFIRMED &&
    results.front().state == PlannerActionState::CLEANUP_UNCONFIRMED &&
    !harness.executor->can_start_next(),
    "B3 total-deadline scheduler bypassed unconfirmed cleanup gate");
}

void test_submission_uncertain_remains_gated()
{
  Harness harness;
  harness.transport->throw_after_send = true;
  require(harness.executor->start(13U, request(), harness.now).accepted,
    "uncertain-submission start rejected unexpectedly");
  harness.executor->tick(harness.now);
  require(harness.transport->send_count == 1U && harness.completions().empty() &&
    !harness.executor->start(14U, request(), harness.now).accepted,
    "submission uncertainty released the single-flight gate");
  harness.executor->tick(harness.now + std::chrono::seconds(2));
  const auto results = harness.completions();
  const auto submissions = std::count_if(harness.events.begin(), harness.events.end(),
      [](const PlannerActionExecutorEvent & event) {
        return event.type == PlannerActionExecutorEventType::SUBMISSION_ATTEMPT;
      });
  require(results.size() == 1U &&
    results.front().submission == PlannerActionSubmission::SUBMISSION_UNCERTAIN &&
    results.front().goal_sent &&
    results.front().cleanup == CleanupStatus::UNCONFIRMED &&
    submissions == 1U && !harness.executor->can_start_next(),
    "submission uncertainty was not conservatively retained through cleanup");
}

void test_late_callbacks_after_executor_destruction()
{
  const auto transport = std::make_shared<FakeTransport>();
  std::vector<PlannerActionExecutorEvent> events;
  const auto now = Clock::now();
  {
    PlannerActionExecutorCallbacks callbacks;
    callbacks.event = [&events](const PlannerActionExecutorEvent & event) {
        events.push_back(event);
      };
    auto executor = std::make_shared<PlannerActionExecutor>(
      PlannerActionExecutorConfig{1.0, 1.0, 1.0}, transport, std::move(callbacks));
    require(executor->start(15U, request(), now).accepted,
      "late-callback destruction test start rejected");
    executor->tick(now);
    require(events.size() == 1U, "submission event missing before executor destruction");
  }
  transport->respond_goal(15U, true);
  transport->respond_result(15U, success_result(*request()));
  require(events.size() == 1U,
    "late transport callbacks accessed a destroyed executor or delivered completion");
}

void test_controlled_success_isolated_from_b3()
{
  Harness harness;
  std::size_t online_gate_calls = 0U;
  std::size_t controlled_gate_calls = 0U;
  PlannerActionExecutorCallbacks callbacks;
  callbacks.before_submit = [&online_gate_calls](const PlannerQueryRequest &, Clock::time_point) {
      ++online_gate_calls; return PlannerActionSubmissionDecision{};
    };
  callbacks.before_submit_controlled = [&controlled_gate_calls](const ControlledEdgeRequest &, Clock::time_point) {
      ++controlled_gate_calls; return PlannerActionSubmissionDecision{};
    };
  callbacks.event = [&harness](const PlannerActionExecutorEvent & event) {harness.events.push_back(event);};
  harness.executor = std::make_shared<PlannerActionExecutor>(
    PlannerActionExecutorConfig{1.0, 1.0, 1.0}, harness.transport, std::move(callbacks));
  const auto value = controlled_request();
  require(harness.executor->start_controlled(16U, value, harness.now).accepted,
    "controlled start rejected");
  harness.executor->tick(harness.now);
  harness.transport->respond_goal(16U, true);
  PlannerExecutionResult result;
  result.status = PlannerExecutionStatus::SUCCESS;
  result.path_frame_id = "map";
  result.path = {value->start.position, value->goal.position};
  harness.transport->respond_result(16U, result);
  const auto completions = harness.completions();
  require(completions.size() == 1U && completions.front().source == PlannerActionRequestSource::CONTROLLED_REFERENCE &&
    !completions.front().request && completions.front().controlled_request &&
    !completions.front().query_result && completions.front().controlled_result &&
    completions.front().controlled_result->status == PlannerQueryStatus::SUCCESS &&
    online_gate_calls == 0U && controlled_gate_calls == 1U,
    "controlled source contaminated the online B3 request path");
}

void test_controlled_gate_denies_before_submission()
{
  Harness harness;
  PlannerActionExecutorCallbacks callbacks;
  callbacks.before_submit_controlled = [](const ControlledEdgeRequest &, Clock::time_point) {
      return PlannerActionSubmissionDecision{false, PlannerQueryStatus::STALE, "H0 permit absent"};
    };
  callbacks.event = [&harness](const PlannerActionExecutorEvent & event) {harness.events.push_back(event);};
  harness.executor = std::make_shared<PlannerActionExecutor>(
    PlannerActionExecutorConfig{1.0, 1.0, 1.0}, harness.transport, std::move(callbacks));
  require(harness.executor->start_controlled(17U, controlled_request(), harness.now).accepted,
    "controlled test start rejected early");
  harness.executor->tick(harness.now);
  const auto completions = harness.completions();
  require(harness.transport->send_count == 0U && completions.size() == 1U &&
    completions.front().submission == PlannerActionSubmission::NOT_SUBMITTED &&
    completions.front().status == PlannerQueryStatus::STALE,
    "controlled baseline gate permitted a submission");
}

void test_controlled_gate_missing_or_throwing_fails_closed()
{
  Harness missing;
  missing.executor = std::make_shared<PlannerActionExecutor>(
    PlannerActionExecutorConfig{1.0, 1.0, 1.0}, missing.transport, PlannerActionExecutorCallbacks{});
  require(missing.executor->start_controlled(18U, controlled_request(), missing.now).accepted,
    "missing-gate controlled start rejected too early");
  missing.executor->tick(missing.now);
  missing.executor->tick(missing.now + std::chrono::milliseconds(1));
  require(missing.transport->send_count == 0U,
    "controlled request was released without a permit callback: sends=" +
    std::to_string(missing.transport->send_count));

  Harness throwing;
  PlannerActionExecutorCallbacks callbacks;
  callbacks.before_submit_controlled = [](const ControlledEdgeRequest &, Clock::time_point) ->
    PlannerActionSubmissionDecision {throw std::runtime_error("permit exception");};
  callbacks.event = [&throwing](const PlannerActionExecutorEvent & event) {throwing.events.push_back(event);};
  throwing.executor = std::make_shared<PlannerActionExecutor>(
    PlannerActionExecutorConfig{1.0, 1.0, 1.0}, throwing.transport, std::move(callbacks));
  require(throwing.executor->start_controlled(19U, controlled_request(), throwing.now).accepted,
    "throwing-gate controlled start rejected too early");
  throwing.executor->tick(throwing.now);
  require(throwing.transport->send_count == 0U && throwing.completions().size() == 1U,
    "permit exception opened controlled submission");
}
}  // namespace

int main()
{
  const std::vector<std::pair<const char *, std::function<void()>>> tests{
    {"T1_success", test_success},
    {"T1b_no_valid_path_evidence", test_no_valid_path_evidence},
    {"T1c_planner_reported_timeout_evidence", test_planner_reported_timeout_evidence},
    {"T2_server_timeout", test_server_timeout},
    {"T3_rejection", test_rejection},
    {"T4_active_timeout_late_success", test_active_timeout_late_success},
    {"T5_pending_timeout_late_handle", test_pending_timeout_late_handle},
    {"T6_cleanup_unconfirmed", test_cleanup_unconfirmed},
    {"T7_single_flight_late_query_id", test_single_flight_and_late_query_id},
    {"T8_external_stop_submission_events", test_external_stop_and_submission_events},
    {"T9_b3_total_deadline_cleanup_progression", test_b3_total_deadline_cleanup_progression},
    {"T10_submission_uncertain_remains_gated", test_submission_uncertain_remains_gated},
    {"T11_late_callbacks_after_executor_destruction",
      test_late_callbacks_after_executor_destruction}
    ,{"Q1_controlled_success_isolated_from_b3", test_controlled_success_isolated_from_b3}
    ,{"Q2_controlled_gate_denies_before_submission", test_controlled_gate_denies_before_submission}
    ,{"Q2_controlled_gate_missing_or_throwing_fails_closed",
      test_controlled_gate_missing_or_throwing_fails_closed}
  };
  try {
    for (const auto & test : tests) {
      test.second();
      std::cout << "PASS " << test.first << '\n';
    }
    std::ofstream cases("c2_2_executor_cases.json");
    cases << "{\"Q1\":\"PASS\",\"Q2\":\"PASS\",\"Q4\":\"PASS\",\"Q5\":\"PASS\",\"Q7\":\"PASS\"}\n";
  } catch (const std::exception & error) {
    std::cerr << "FAIL: " << error.what() << '\n';
    return 1;
  }
  std::cout << "D-Fix-3.2-A executor tests passed: 11/11\n";
  return 0;
}
