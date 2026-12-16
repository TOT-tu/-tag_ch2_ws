#include "tag_ch2_ros_adapter/tag_ch2_planner_action_executor.hpp"

#include "tag_ch2_ros_adapter/tag_ch2_nav2_planner_adapter.hpp"

#include <nav2_msgs/action/compute_path_to_pose.hpp>
#include <rclcpp/rclcpp.hpp>
#include <rclcpp_action/rclcpp_action.hpp>

#include <cmath>
#include <mutex>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace tag_ch2::ros_adapter
{
namespace
{
using ComputePath = nav2_msgs::action::ComputePathToPose;
using GoalHandle = rclcpp_action::ClientGoalHandle<ComputePath>;

PlannerQueryStatus status_from_execution(PlannerExecutionStatus status)
{
  switch (status) {
    case PlannerExecutionStatus::SUCCESS: return PlannerQueryStatus::SUCCESS;
    case PlannerExecutionStatus::INVALID_ENDPOINT: return PlannerQueryStatus::INVALID_ENDPOINT;
    case PlannerExecutionStatus::NO_VALID_PATH: return PlannerQueryStatus::NO_VALID_PATH;
    case PlannerExecutionStatus::TIMEOUT: return PlannerQueryStatus::TIMEOUT;
    case PlannerExecutionStatus::SERVER_UNAVAILABLE: return PlannerQueryStatus::SERVER_UNAVAILABLE;
    case PlannerExecutionStatus::PLANNER_FAILURE: return PlannerQueryStatus::PLANNER_FAILURE;
    case PlannerExecutionStatus::CANCELED: return PlannerQueryStatus::CANCELED;
  }
  return PlannerQueryStatus::PLANNER_FAILURE;
}

Nav2ActionTerminal terminal_from_result(rclcpp_action::ResultCode code)
{
  if (code == rclcpp_action::ResultCode::SUCCEEDED) {
    return Nav2ActionTerminal::SUCCEEDED;
  }
  if (code == rclcpp_action::ResultCode::CANCELED) {
    return Nav2ActionTerminal::CANCELED;
  }
  return Nav2ActionTerminal::ABORTED;
}

class RclcppPlannerActionTransport final : public PlannerActionTransport
{
public:
  RclcppPlannerActionTransport(rclcpp::Node * node, std::string action_name)
  : node_(node), action_name_(std::move(action_name)), state_(std::make_shared<SharedState>())
  {
    if (!node_ || action_name_.empty()) {
      throw std::invalid_argument("valid ROS planner action transport is required");
    }
    client_ = rclcpp_action::create_client<ComputePath>(node_, action_name_);
    if (!client_) {throw std::invalid_argument("valid ROS planner action client is required");}
  }

  ~RclcppPlannerActionTransport() override
  {
    const std::lock_guard<std::mutex> lock(state_->mutex);
    state_->alive = false;
    state_->handles.clear();
    state_->goal_response_seen.clear();
    state_->result_before_goal.clear();
  }

  bool server_ready() const override
  {
    return client_->action_server_is_ready();
  }

  void send_goal(
    std::shared_ptr<const PlannerQueryRequest> request, std::uint64_t query_id,
    GoalResponseCallback goal_response, ResultCallback result) override
  {
    if (!request || request->action_name != action_name_) {
      throw std::invalid_argument("planner request action identity differs from transport");
    }
    const auto stamp_ns = node_->get_clock()->now().nanoseconds();
    const auto stamp_sec = static_cast<std::int32_t>(stamp_ns / 1000000000LL);
    const auto stamp_nanosec = static_cast<std::uint32_t>(stamp_ns % 1000000000LL);
    const auto goal = make_compute_path_goal(*request, stamp_sec, stamp_nanosec);
    rclcpp_action::Client<ComputePath>::SendGoalOptions options;
    const std::weak_ptr<SharedState> weak_state{state_};
    options.goal_response_callback = [weak_state, query_id, goal_response](GoalHandle::SharedPtr handle) {
        const auto state = weak_state.lock();
        if (!state) {return;}
        {
          const std::lock_guard<std::mutex> lock(state->mutex);
          if (!state->alive) {return;}
          state->goal_response_seen.insert(query_id);
          if (state->result_before_goal.erase(query_id) != 0U) {
            state->goal_response_seen.erase(query_id);
            return;
          }
          if (handle) {state->handles[query_id] = handle;}
        }
        goal_response(static_cast<bool>(handle));
      };
    options.result_callback = [weak_state, query_id, result](const GoalHandle::WrappedResult & wrapped) {
        const auto state = weak_state.lock();
        if (!state) {return;}
        const auto terminal = terminal_from_result(wrapped.code);
        std::optional<nav_msgs::msg::Path> path;
        std::optional<std::uint16_t> error_code;
        std::optional<double> planning_seconds;
        if (wrapped.result) {
          path = wrapped.result->path;
          error_code = wrapped.result->error_code;
          planning_seconds = wrapped.result->planning_time.sec +
            wrapped.result->planning_time.nanosec * 1.0e-9;
        }
        {
          const std::lock_guard<std::mutex> lock(state->mutex);
          if (!state->alive) {return;}
          state->handles.erase(query_id);
          if (state->goal_response_seen.erase(query_id) == 0U) {
            state->result_before_goal.insert(query_id);
          }
        }
        result(adapt_nav2_action_result(
          terminal, error_code, path, "Nav2 action terminal", planning_seconds));
      };
    client_->async_send_goal(goal, options);
  }

  void send_controlled_goal(
    std::shared_ptr<const ControlledEdgeRequest> request, std::uint64_t query_id,
    GoalResponseCallback goal_response, ResultCallback result) override
  {
    if (!request || request->action_name != action_name_) {
      throw std::invalid_argument("controlled planner request action identity differs from transport");
    }
    const auto stamp_ns = node_->get_clock()->now().nanoseconds();
    const auto stamp_sec = static_cast<std::int32_t>(stamp_ns / 1000000000LL);
    const auto stamp_nanosec = static_cast<std::uint32_t>(stamp_ns % 1000000000LL);
    const auto goal = make_compute_path_goal(
      request->start, request->goal, request->planner_id, request->use_start, stamp_sec, stamp_nanosec);
    rclcpp_action::Client<ComputePath>::SendGoalOptions options;
    const std::weak_ptr<SharedState> weak_state{state_};
    options.goal_response_callback = [weak_state, query_id, goal_response](GoalHandle::SharedPtr handle) {
        const auto state = weak_state.lock();
        if (!state) {return;}
        {
          const std::lock_guard<std::mutex> lock(state->mutex);
          if (!state->alive) {return;}
          state->goal_response_seen.insert(query_id);
          if (state->result_before_goal.erase(query_id) != 0U) {
            state->goal_response_seen.erase(query_id);
            return;
          }
          if (handle) {state->handles[query_id] = handle;}
        }
        goal_response(static_cast<bool>(handle));
      };
    options.result_callback = [weak_state, query_id, result](const GoalHandle::WrappedResult & wrapped) {
        const auto state = weak_state.lock();
        if (!state) {return;}
        const auto terminal = terminal_from_result(wrapped.code);
        std::optional<nav_msgs::msg::Path> path;
        std::optional<std::uint16_t> error_code;
        std::optional<double> planning_seconds;
        if (wrapped.result) {
          path = wrapped.result->path;
          error_code = wrapped.result->error_code;
          planning_seconds = wrapped.result->planning_time.sec +
            wrapped.result->planning_time.nanosec * 1.0e-9;
        }
        {
          const std::lock_guard<std::mutex> lock(state->mutex);
          if (!state->alive) {return;}
          state->handles.erase(query_id);
          if (state->goal_response_seen.erase(query_id) == 0U) {state->result_before_goal.insert(query_id);}
        }
        result(adapt_nav2_action_result(
          terminal, error_code, path, "Nav2 action terminal", planning_seconds));
      };
    client_->async_send_goal(goal, options);
  }

  void cancel_goal(std::uint64_t query_id, CancelResponseCallback response) override
  {
    GoalHandle::SharedPtr handle;
    bool alive = false;
    {
      const std::lock_guard<std::mutex> lock(state_->mutex);
      alive = state_->alive;
      if (alive) {
        const auto found = state_->handles.find(query_id);
        if (found != state_->handles.end()) {handle = found->second;}
      }
    }
    if (!alive || !handle) {
      response(false);
      return;
    }
    client_->async_cancel_goal(handle,
      [response](auto cancel_response) {
        response(cancel_response && cancel_response->return_code == 0);
      });
  }

private:
  struct SharedState
  {
    std::mutex mutex;
    bool alive{true};
    std::unordered_map<std::uint64_t, GoalHandle::SharedPtr> handles;
    std::unordered_set<std::uint64_t> goal_response_seen;
    std::unordered_set<std::uint64_t> result_before_goal;
  };

  rclcpp::Node * node_{};
  std::string action_name_;
  rclcpp_action::Client<ComputePath>::SharedPtr client_;
  std::shared_ptr<SharedState> state_;
};
}  // namespace

PlannerActionExecutor::PlannerActionExecutor(
  PlannerActionExecutorConfig config, std::shared_ptr<PlannerActionTransport> transport,
  PlannerActionExecutorCallbacks callbacks)
: config_(config), transport_(std::move(transport)), callbacks_(std::move(callbacks)),
  callback_state_(std::make_shared<CallbackState>())
{
  if (!transport_) {throw std::invalid_argument("planner action transport is required");}
  callback_state_->owner = this;
  QueryLifecycle validation(
    config_.server_wait_seconds, config_.query_seconds, config_.cleanup_seconds);
  (void)validation;
}

PlannerActionExecutor::~PlannerActionExecutor()
{
  if (callback_state_) {callback_state_->owner = nullptr;}
}

PlannerActionStartResult PlannerActionExecutor::start(
  std::uint64_t query_id, std::shared_ptr<const PlannerQueryRequest> request,
  Clock::time_point now)
{
  if (query_id == 0U || !request) {
    return {false, "query id and immutable planner request are required"};
  }
  if (!can_start_next()) {
    return {false, "planner action executor has an in-flight or unconfirmed query"};
  }
  query_id_ = query_id;
  request_ = std::move(request);
  controlled_request_.reset();
  source_ = PlannerActionRequestSource::ONLINE_FROZEN;
  submission_ = PlannerActionSubmission::NOT_SUBMITTED;
  submitted_at_.reset();
  goal_accepted_.reset();
  observed_action_terminal_.reset();
  observed_planner_error_code_.reset();
  timeout_locked_ = false;
  cancel_requested_ = false;
  cancel_response_received_ = false;
  cancel_response_accepted_ = false;
  result_received_ = false;
  lifecycle_ = std::make_unique<QueryLifecycle>(
    config_.server_wait_seconds, config_.query_seconds, config_.cleanup_seconds);
  lifecycle_->begin_waiting(now);
  active_ = true;
  return {true, "planner action query started"};
}

PlannerActionStartResult PlannerActionExecutor::start_controlled(
  std::uint64_t query_id, std::shared_ptr<const ControlledEdgeRequest> request, Clock::time_point now)
{
  if (query_id == 0U || !request) {
    return {false, "query id and immutable controlled planner request are required"};
  }
  std::string reason;
  if (!controlled_request_is_valid(*request, &reason)) {return {false, reason};}
  if (!can_start_next()) {
    return {false, "planner action executor has an in-flight or unconfirmed query"};
  }
  query_id_ = query_id;
  request_.reset();
  controlled_request_ = std::move(request);
  source_ = PlannerActionRequestSource::CONTROLLED_REFERENCE;
  submission_ = PlannerActionSubmission::NOT_SUBMITTED;
  submitted_at_.reset();
  goal_accepted_.reset();
  observed_action_terminal_.reset();
  observed_planner_error_code_.reset();
  timeout_locked_ = false;
  cancel_requested_ = false;
  cancel_response_received_ = false;
  cancel_response_accepted_ = false;
  result_received_ = false;
  lifecycle_ = std::make_unique<QueryLifecycle>(
    config_.server_wait_seconds, config_.query_seconds, config_.cleanup_seconds);
  lifecycle_->begin_waiting(now);
  active_ = true;
  return {true, "controlled planner action query started"};
}

void PlannerActionExecutor::tick(Clock::time_point now)
{
  if (!active_ || !lifecycle_) {return;}
  if (lifecycle_->phase() == QueryPhase::WAITING_FOR_SERVER) {
    bool ready = false;
    try {
      ready = transport_->server_ready();
    } catch (const std::exception & error) {
      complete_without_action(
        PlannerQueryStatus::SERVER_UNAVAILABLE,
        std::string("planner action server readiness failed: ") + error.what());
      return;
    }
    const auto event = lifecycle_->observe_server(ready, now);
    if (event.command == LifecycleCommand::SEND_GOAL) {
      dispatch_goal(now);
    } else if (event.status == PlannerQueryStatus::SERVER_UNAVAILABLE) {
      complete_without_action(
        PlannerQueryStatus::SERVER_UNAVAILABLE, "action server wait deadline exceeded");
    }
    return;
  }
  handle_lifecycle_event(lifecycle_->observe_deadlines(now), now);
}

void PlannerActionExecutor::request_stop(Clock::time_point now)
{
  if (!active_ || !lifecycle_) {return;}
  if (lifecycle_->phase() == QueryPhase::WAITING_FOR_SERVER) {
    lifecycle_->terminal_without_action(PlannerQueryStatus::TIMEOUT);
    complete_without_action(PlannerQueryStatus::TIMEOUT, "external stop before goal submission");
    return;
  }
  handle_lifecycle_event(lifecycle_->request_timeout(now), now);
}

bool PlannerActionExecutor::can_start_next() const noexcept
{
  return !active_ && (!lifecycle_ || lifecycle_->can_start_next());
}

QueryPhase PlannerActionExecutor::phase() const noexcept
{
  return lifecycle_ ? lifecycle_->phase() : QueryPhase::READY;
}

CleanupStatus PlannerActionExecutor::cleanup() const noexcept
{
  return lifecycle_ ? lifecycle_->cleanup() : CleanupStatus::NOT_REQUIRED;
}

void PlannerActionExecutor::dispatch_goal(Clock::time_point now)
{
  PlannerActionSubmissionDecision decision;
  try {
    if (source_ == PlannerActionRequestSource::ONLINE_FROZEN && callbacks_.before_submit) {
      decision = callbacks_.before_submit(*request_, now);
    }
    if (source_ == PlannerActionRequestSource::CONTROLLED_REFERENCE) {
      if (!callbacks_.before_submit_controlled) {
        decision.allow = false;
        decision.rejection_status = PlannerQueryStatus::STALE;
        decision.reason = "controlled submission permit callback is required";
      } else {
        decision = callbacks_.before_submit_controlled(*controlled_request_, now);
      }
    }
  } catch (const std::exception & error) {
    decision.allow = false;
    decision.rejection_status = PlannerQueryStatus::STALE;
    decision.reason = std::string("submission gate failed: ") + error.what();
  }
  if (!decision.allow) {
    lifecycle_->terminal_without_action(decision.rejection_status);
    PlannerActionExecutionResult output;
    output.query_id = query_id_;
    output.request = request_;
    output.controlled_request = controlled_request_;
    output.source = source_;
    output.submission = PlannerActionSubmission::NOT_SUBMITTED;
    output.state = PlannerActionState::NOT_SUBMITTED;
    output.status = decision.rejection_status;
    output.observed_action_terminal = observed_action_terminal_;
    output.observed_planner_error_code = observed_planner_error_code_;
    output.timeout_locked = timeout_locked_;
    output.cleanup = lifecycle_ ? lifecycle_->cleanup() : CleanupStatus::NOT_REQUIRED;
    output.terminal_at = Clock::now();
    output.cancel_requested = cancel_requested_;
    output.cancel_response_received = cancel_response_received_;
    output.cancel_response_accepted = cancel_response_accepted_;
    output.budget_exhausted = decision.budget_exhausted;
    output.reason = decision.reason.empty() ? "submission denied by caller" : decision.reason;
    active_ = false;
    emit_completion(std::move(output));
    return;
  }

  lifecycle_->goal_submitted(query_id_, now);
  submission_ = PlannerActionSubmission::SUBMITTED;
  submitted_at_ = now;
  emit_submission();
  const auto weak_state = std::weak_ptr<CallbackState>(callback_state_);
  try {
    const auto goal_response =
      [weak_state, query_id = query_id_](bool accepted) {
        const auto state = weak_state.lock();
        if (state && state->owner) {state->owner->on_goal_response(query_id, accepted);}
      };
    const auto result_response =
      [weak_state, query_id = query_id_](PlannerExecutionResult result) {
        const auto state = weak_state.lock();
        if (state && state->owner) {state->owner->on_result(query_id, std::move(result));}
      };
    if (source_ == PlannerActionRequestSource::ONLINE_FROZEN) {
      transport_->send_goal(request_, query_id_, goal_response, result_response);
    } else {
      transport_->send_controlled_goal(controlled_request_, query_id_, goal_response, result_response);
    }
  } catch (const std::exception &) {
    submission_ = PlannerActionSubmission::SUBMISSION_UNCERTAIN;
    lifecycle_->submission_uncertain(now);
  }
}

void PlannerActionExecutor::on_goal_response(std::uint64_t query_id, bool accepted)
{
  if (!is_current(query_id)) {return;}
  goal_accepted_ = accepted;
  const auto event = lifecycle_->goal_response(accepted, Clock::now());
  if (accepted) {
    if (event.command == LifecycleCommand::CANCEL_GOAL) {request_cancel();}
    return;
  }
  if (lifecycle_->locked_status() == PlannerQueryStatus::TIMEOUT) {
    complete_with_execution(
      PlannerExecutionResult{PlannerExecutionStatus::TIMEOUT, {}, {}, -1,
        "late goal response rejected after client timeout", elapsed_since_submission(), std::nullopt},
      std::nullopt, std::nullopt, "late goal response rejected after client timeout");
    return;
  }
  PlannerExecutionResult execution;
  execution.status = PlannerExecutionStatus::PLANNER_FAILURE;
  execution.planner_message = "action goal rejected";
  execution.elapsed_seconds = elapsed_since_submission();
  const auto query_result = source_ == PlannerActionRequestSource::ONLINE_FROZEN ?
    std::optional<PlannerQueryResult>(adapt_planner_execution_result(*request_, execution)) : std::nullopt;
  const auto controlled_result = source_ == PlannerActionRequestSource::CONTROLLED_REFERENCE ?
    std::optional<ControlledQueryResult>(adapt_controlled_execution_result(*controlled_request_, execution)) : std::nullopt;
  complete_with_execution(std::move(execution), query_result, controlled_result, "action goal rejected");
}

void PlannerActionExecutor::on_result(std::uint64_t query_id, PlannerExecutionResult result)
{
  if (!is_current(query_id)) {return;}
  result_received_ = true;
  if (!result.raw_action_terminal.empty()) {
    observed_action_terminal_ = result.raw_action_terminal;
  }
  if (result.planner_error_code != -1) {
    observed_planner_error_code_ = result.planner_error_code;
  }
  if (submitted_at_) {
    result.elapsed_seconds = std::chrono::duration<double>(Clock::now() - *submitted_at_).count();
  }
  const bool timed_out = timeout_locked_ && lifecycle_->phase() == QueryPhase::CLEANUP;
  const auto query_result = source_ == PlannerActionRequestSource::ONLINE_FROZEN ?
    std::optional<PlannerQueryResult>(adapt_planner_execution_result(*request_, result)) : std::nullopt;
  const auto controlled_result = source_ == PlannerActionRequestSource::CONTROLLED_REFERENCE ?
    std::optional<ControlledQueryResult>(adapt_controlled_execution_result(*controlled_request_, result)) : std::nullopt;
  lifecycle_->result(query_result ? query_result->status : controlled_result->status);
  if (timed_out) {
    PlannerExecutionResult timeout;
    timeout.status = PlannerExecutionStatus::TIMEOUT;
    timeout.planner_message = "late action terminal observed after client timeout";
    timeout.elapsed_seconds = result.elapsed_seconds;
    const auto timeout_result = source_ == PlannerActionRequestSource::ONLINE_FROZEN ?
      std::optional<PlannerQueryResult>(adapt_planner_execution_result(*request_, timeout)) : std::nullopt;
    const auto controlled_timeout_result = source_ == PlannerActionRequestSource::CONTROLLED_REFERENCE ?
      std::optional<ControlledQueryResult>(adapt_controlled_execution_result(*controlled_request_, timeout)) : std::nullopt;
    complete_with_execution(std::move(timeout), timeout_result, controlled_timeout_result,
      "late action terminal observed after client timeout");
    return;
  }
  complete_with_execution(std::move(result), query_result, controlled_result, "action terminal received");
}

void PlannerActionExecutor::on_cancel_response(std::uint64_t query_id, bool accepted)
{
  if (!is_current(query_id)) {return;}
  cancel_response_received_ = true;
  cancel_response_accepted_ = accepted;
  lifecycle_->cancel_response(accepted);
}

void PlannerActionExecutor::request_cancel()
{
  if (!active_ || cancel_requested_) {return;}
  cancel_requested_ = true;
  const auto weak_state = std::weak_ptr<CallbackState>(callback_state_);
  try {
    transport_->cancel_goal(query_id_,
      [weak_state, query_id = query_id_](bool accepted) {
        const auto state = weak_state.lock();
        if (state && state->owner) {state->owner->on_cancel_response(query_id, accepted);}
      });
  } catch (const std::exception &) {
    // The lifecycle remains CANCEL_REQUESTED and will become UNCONFIRMED at
    // the cleanup deadline.  A transport exception cannot unlock the query.
  }
}

void PlannerActionExecutor::handle_lifecycle_event(
  const LifecycleEvent & event, Clock::time_point)
{
  if (!active_ || !lifecycle_) {return;}
  if (event.status == PlannerQueryStatus::TIMEOUT && lifecycle_->phase() == QueryPhase::CLEANUP) {
    timeout_locked_ = true;
  }
  if (event.command == LifecycleCommand::CANCEL_GOAL) {
    request_cancel();
  } else if (event.command == LifecycleCommand::STOP_BATCH &&
    lifecycle_->cleanup() == CleanupStatus::UNCONFIRMED)
  {
    complete_with_execution(
      PlannerExecutionResult{PlannerExecutionStatus::TIMEOUT, {}, {}, -1,
        submission_ == PlannerActionSubmission::SUBMISSION_UNCERTAIN ?
        "planner action submission status remained uncertain at cleanup deadline" :
        "action cleanup remained unconfirmed at its deadline",
        elapsed_since_submission(), std::nullopt},
      std::nullopt, std::nullopt,
      submission_ == PlannerActionSubmission::SUBMISSION_UNCERTAIN ?
      "planner action submission status remained uncertain at cleanup deadline" :
      "action cleanup remained unconfirmed at its deadline");
  }
}

void PlannerActionExecutor::complete_without_action(
  PlannerQueryStatus status, const std::string & reason)
{
  if (!active_) {return;}
  PlannerActionExecutionResult output;
  output.query_id = query_id_;
  output.request = request_;
  output.controlled_request = controlled_request_;
  output.source = source_;
  output.submission = PlannerActionSubmission::NOT_SUBMITTED;
  output.state = PlannerActionState::NOT_SUBMITTED;
  output.status = status;
  output.observed_action_terminal = observed_action_terminal_;
  output.observed_planner_error_code = observed_planner_error_code_;
  output.timeout_locked = timeout_locked_;
  output.cleanup = lifecycle_ ? lifecycle_->cleanup() : CleanupStatus::NOT_REQUIRED;
  output.terminal_at = Clock::now();
  output.cancel_requested = cancel_requested_;
  output.cancel_response_received = cancel_response_received_;
  output.cancel_response_accepted = cancel_response_accepted_;
  output.reason = reason;
  active_ = false;
  emit_completion(std::move(output));
}

void PlannerActionExecutor::complete_with_execution(
  PlannerExecutionResult execution, std::optional<PlannerQueryResult> query_result,
  std::optional<ControlledQueryResult> controlled_result,
  const std::string & reason)
{
  if (!active_) {return;}
  PlannerActionExecutionResult output;
  output.query_id = query_id_;
  output.request = request_;
  output.controlled_request = controlled_request_;
  output.source = source_;
  output.submission = submission_;
  output.state = lifecycle_ && lifecycle_->cleanup() == CleanupStatus::UNCONFIRMED ?
    PlannerActionState::CLEANUP_UNCONFIRMED : PlannerActionState::TERMINAL;
  output.goal_sent = submission_ != PlannerActionSubmission::NOT_SUBMITTED;
  output.goal_accepted = goal_accepted_;
  output.action_terminal_confirmed = result_received_ && goal_accepted_.value_or(false) &&
    output.state != PlannerActionState::CLEANUP_UNCONFIRMED;
  output.observed_action_terminal = observed_action_terminal_;
  output.observed_planner_error_code = observed_planner_error_code_;
  output.timeout_locked = timeout_locked_;
  output.status = query_result ? query_result->status :
    (controlled_result ? controlled_result->status : status_from_execution(execution.status));
  output.execution = execution;
  output.query_result = std::move(query_result);
  output.controlled_result = std::move(controlled_result);
  output.submitted_at = submitted_at_;
  output.terminal_at = Clock::now();
  output.cleanup = lifecycle_ ? lifecycle_->cleanup() : CleanupStatus::NOT_REQUIRED;
  output.cancel_requested = cancel_requested_;
  output.cancel_response_received = cancel_response_received_;
  output.cancel_response_accepted = cancel_response_accepted_;
  output.reason = reason;
  active_ = false;
  emit_completion(std::move(output));
}

void PlannerActionExecutor::emit_submission()
{
  if (!callbacks_.event) {return;}
  PlannerActionExecutorEvent event;
  event.type = PlannerActionExecutorEventType::SUBMISSION_ATTEMPT;
  event.query_id = query_id_;
  event.submission = submission_;
  event.submitted_at = submitted_at_;
  callbacks_.event(event);
}

void PlannerActionExecutor::emit_completion(PlannerActionExecutionResult result)
{
  if (!callbacks_.event) {return;}
  PlannerActionExecutorEvent event;
  event.type = PlannerActionExecutorEventType::COMPLETED;
  event.query_id = result.query_id;
  event.submission = result.submission;
  event.submitted_at = result.submitted_at;
  event.completion = std::move(result);
  callbacks_.event(event);
}

bool PlannerActionExecutor::is_current(std::uint64_t query_id) const noexcept
{
  return active_ && query_id_ == query_id && lifecycle_ && (request_ || controlled_request_);
}

double PlannerActionExecutor::elapsed_since_submission() const
{
  if (!submitted_at_) {return 0.0;}
  return std::chrono::duration<double>(Clock::now() - *submitted_at_).count();
}

std::shared_ptr<PlannerActionTransport> make_rclcpp_planner_action_transport(
  rclcpp::Node * node, const std::string & action_name)
{
  return std::make_shared<RclcppPlannerActionTransport>(node, action_name);
}

const char * to_string(PlannerActionSubmission value) noexcept
{
  switch (value) {
    case PlannerActionSubmission::NOT_SUBMITTED: return "NOT_SUBMITTED";
    case PlannerActionSubmission::SUBMITTED: return "SUBMITTED";
    case PlannerActionSubmission::SUBMISSION_UNCERTAIN: return "SUBMISSION_UNCERTAIN";
  }
  return "UNKNOWN";
}

const char * to_string(PlannerActionState value) noexcept
{
  switch (value) {
    case PlannerActionState::NOT_SUBMITTED: return "NOT_SUBMITTED";
    case PlannerActionState::SUBMITTED: return "SUBMITTED";
    case PlannerActionState::TERMINAL: return "TERMINAL";
    case PlannerActionState::CLEANUP_UNCONFIRMED: return "CLEANUP_UNCONFIRMED";
  }
  return "UNKNOWN";
}

const char * to_string(PlannerActionExecutorEventType value) noexcept
{
  switch (value) {
    case PlannerActionExecutorEventType::SUBMISSION_ATTEMPT: return "SUBMISSION_ATTEMPT";
    case PlannerActionExecutorEventType::COMPLETED: return "COMPLETED";
  }
  return "UNKNOWN";
}

const char * to_string(PlannerActionRequestSource value) noexcept
{
  switch (value) {
    case PlannerActionRequestSource::ONLINE_FROZEN: return "ONLINE_FROZEN";
    case PlannerActionRequestSource::CONTROLLED_REFERENCE: return "CONTROLLED_REFERENCE";
  }
  return "UNKNOWN";
}

}  // namespace tag_ch2::ros_adapter
