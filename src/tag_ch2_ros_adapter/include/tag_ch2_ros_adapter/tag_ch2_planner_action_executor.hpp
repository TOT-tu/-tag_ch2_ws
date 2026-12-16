#pragma once

#include "tag_ch2_ros_adapter/tag_ch2_controlled_query.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_query_lifecycle.hpp"

#include <chrono>
#include <atomic>
#include <memory>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>

namespace rclcpp
{
class Node;
}

namespace tag_ch2::ros_adapter
{

enum class PlannerActionSubmission
{
  NOT_SUBMITTED,
  SUBMITTED,
  SUBMISSION_UNCERTAIN
};

enum class PlannerActionState
{
  NOT_SUBMITTED,
  SUBMITTED,
  TERMINAL,
  CLEANUP_UNCONFIRMED
};

enum class PlannerActionExecutorEventType
{
  SUBMISSION_ATTEMPT,
  COMPLETED
};

enum class PlannerActionRequestSource
{
  ONLINE_FROZEN,
  CONTROLLED_REFERENCE
};

struct PlannerActionExecutionResult
{
  std::uint64_t query_id{};
  std::shared_ptr<const PlannerQueryRequest> request;
  std::shared_ptr<const ControlledEdgeRequest> controlled_request;
  PlannerActionRequestSource source{PlannerActionRequestSource::ONLINE_FROZEN};
  PlannerActionSubmission submission{PlannerActionSubmission::NOT_SUBMITTED};
  PlannerActionState state{PlannerActionState::NOT_SUBMITTED};
  bool goal_sent{};
  // Null means no goal-response callback was observed before completion.
  std::optional<bool> goal_accepted;
  bool action_terminal_confirmed{};
  // These fields describe only an actually observed Action result callback.
  // They remain empty when the executor synthesized a timeout or no result
  // callback was received.
  std::optional<std::string> observed_action_terminal;
  std::optional<std::int32_t> observed_planner_error_code;
  bool timeout_locked{};
  PlannerQueryStatus status{PlannerQueryStatus::INVALID_REQUEST};
  PlannerExecutionResult execution;
  std::optional<PlannerQueryResult> query_result;
  std::optional<ControlledQueryResult> controlled_result;
  std::optional<QueryLifecycle::Clock::time_point> submitted_at;
  std::optional<QueryLifecycle::Clock::time_point> terminal_at;
  CleanupStatus cleanup{CleanupStatus::NOT_REQUIRED};
  bool cancel_requested{};
  bool cancel_response_received{};
  bool cancel_response_accepted{};
  bool budget_exhausted{};
  std::string reason;
};

struct PlannerActionExecutorEvent
{
  PlannerActionExecutorEventType type{PlannerActionExecutorEventType::COMPLETED};
  std::uint64_t query_id{};
  PlannerActionSubmission submission{PlannerActionSubmission::NOT_SUBMITTED};
  std::optional<QueryLifecycle::Clock::time_point> submitted_at;
  std::optional<PlannerActionExecutionResult> completion;
};

struct PlannerActionSubmissionDecision
{
  bool allow{true};
  PlannerQueryStatus rejection_status{PlannerQueryStatus::STALE};
  std::string reason;
  bool budget_exhausted{};
};

class PlannerActionTransport
{
public:
  using GoalResponseCallback = std::function<void(bool accepted)>;
  using ResultCallback = std::function<void(PlannerExecutionResult result)>;
  using CancelResponseCallback = std::function<void(bool accepted)>;

  virtual ~PlannerActionTransport() = default;
  virtual bool server_ready() const = 0;
  virtual void send_goal(
    std::shared_ptr<const PlannerQueryRequest> request, std::uint64_t query_id,
    GoalResponseCallback goal_response, ResultCallback result) = 0;
  // The default deliberately fails closed: only a transport which explicitly
  // supports the C2 source may send a controlled reference request.
  virtual void send_controlled_goal(
    std::shared_ptr<const ControlledEdgeRequest>, std::uint64_t,
    GoalResponseCallback, ResultCallback)
  {throw std::logic_error("transport does not support controlled reference requests");}
  virtual void cancel_goal(std::uint64_t query_id, CancelResponseCallback response) = 0;
};

struct PlannerActionExecutorConfig
{
  double server_wait_seconds{5.0};
  double query_seconds{10.0};
  double cleanup_seconds{5.0};
  std::shared_ptr<std::atomic<std::size_t>> submission_counter;
  std::size_t submission_limit{static_cast<std::size_t>(-1)};
};

struct PlannerActionExecutorCallbacks
{
  std::function<PlannerActionSubmissionDecision(
    const PlannerQueryRequest &, QueryLifecycle::Clock::time_point)> before_submit;
  std::function<PlannerActionSubmissionDecision(
    const ControlledEdgeRequest &, QueryLifecycle::Clock::time_point)> before_submit_controlled;
  std::function<void(const PlannerActionExecutorEvent &)> event;
};

struct PlannerActionStartResult
{
  bool accepted{};
  std::string reason;
};

class PlannerActionExecutor final
{
public:
  using Clock = QueryLifecycle::Clock;

  PlannerActionExecutor(
    PlannerActionExecutorConfig config,
    std::shared_ptr<PlannerActionTransport> transport,
    PlannerActionExecutorCallbacks callbacks = {});
  ~PlannerActionExecutor();

  PlannerActionStartResult start(
    std::uint64_t query_id,
    std::shared_ptr<const PlannerQueryRequest> request,
    Clock::time_point now);
  PlannerActionStartResult start_controlled(
    std::uint64_t query_id,
    std::shared_ptr<const ControlledEdgeRequest> request,
    Clock::time_point now);
  void tick(Clock::time_point now);
  void request_stop(Clock::time_point now);

  bool can_start_next() const noexcept;
  bool has_active_query() const noexcept {return active_;}
  QueryPhase phase() const noexcept;
  CleanupStatus cleanup() const noexcept;

private:
  struct CallbackState
  {
    PlannerActionExecutor * owner{};
  };

  void dispatch_goal(Clock::time_point now);
  void on_goal_response(std::uint64_t query_id, bool accepted);
  void on_result(std::uint64_t query_id, PlannerExecutionResult result);
  void on_cancel_response(std::uint64_t query_id, bool accepted);
  void request_cancel();
  void handle_lifecycle_event(const LifecycleEvent & event, Clock::time_point now);
  void complete_without_action(PlannerQueryStatus status, const std::string & reason);
  void complete_with_execution(
    PlannerExecutionResult execution, std::optional<PlannerQueryResult> query_result,
    std::optional<ControlledQueryResult> controlled_result,
    const std::string & reason);
  void emit_submission();
  void emit_completion(PlannerActionExecutionResult result);
  bool is_current(std::uint64_t query_id) const noexcept;
  double elapsed_since_submission() const;

  PlannerActionExecutorConfig config_;
  std::shared_ptr<PlannerActionTransport> transport_;
  PlannerActionExecutorCallbacks callbacks_;
  std::shared_ptr<CallbackState> callback_state_;
  std::unique_ptr<QueryLifecycle> lifecycle_;
  std::shared_ptr<const PlannerQueryRequest> request_;
  std::shared_ptr<const ControlledEdgeRequest> controlled_request_;
  PlannerActionRequestSource source_{PlannerActionRequestSource::ONLINE_FROZEN};
  std::uint64_t query_id_{};
  PlannerActionSubmission submission_{PlannerActionSubmission::NOT_SUBMITTED};
  std::optional<Clock::time_point> submitted_at_;
  std::optional<bool> goal_accepted_;
  bool active_{};
  bool cancel_requested_{};
  bool cancel_response_received_{};
  bool cancel_response_accepted_{};
  bool result_received_{};
  std::optional<std::string> observed_action_terminal_;
  std::optional<std::int32_t> observed_planner_error_code_;
  bool timeout_locked_{};
};

std::shared_ptr<PlannerActionTransport> make_rclcpp_planner_action_transport(
  rclcpp::Node * node, const std::string & action_name);

const char * to_string(PlannerActionSubmission value) noexcept;
const char * to_string(PlannerActionState value) noexcept;
const char * to_string(PlannerActionExecutorEventType value) noexcept;
const char * to_string(PlannerActionRequestSource value) noexcept;

}  // namespace tag_ch2::ros_adapter
