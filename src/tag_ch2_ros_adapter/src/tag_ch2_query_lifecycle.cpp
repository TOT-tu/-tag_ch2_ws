#include "tag_ch2_ros_adapter/tag_ch2_query_lifecycle.hpp"

#include <cmath>
#include <stdexcept>

namespace tag_ch2::ros_adapter
{

QueryLifecycle::QueryLifecycle(double server_wait_seconds, double query_seconds,
  double cleanup_seconds)
: server_wait_seconds_(server_wait_seconds),
  query_seconds_(query_seconds),
  cleanup_seconds_(cleanup_seconds)
{
  if (!std::isfinite(server_wait_seconds_) || !std::isfinite(query_seconds_) ||
    !std::isfinite(cleanup_seconds_) || server_wait_seconds_ <= 0.0 ||
    query_seconds_ <= 0.0 || cleanup_seconds_ <= 0.0)
  {
    throw std::invalid_argument("lifecycle deadlines must be finite and positive");
  }
}

void QueryLifecycle::begin_waiting(Clock::time_point now)
{
  if (phase_ != QueryPhase::READY) {
    throw std::logic_error("query lifecycle not ready");
  }
  phase_ = QueryPhase::WAITING_FOR_SERVER;
  phase_start_ = now;
}

LifecycleEvent QueryLifecycle::observe_server(bool available, Clock::time_point now)
{
  if (phase_ != QueryPhase::WAITING_FOR_SERVER) {
    return {};
  }
  if (available) {
    return {LifecycleCommand::SEND_GOAL, false, PlannerQueryStatus::INVALID_REQUEST};
  }
  if (std::chrono::duration<double>(now - phase_start_).count() >= server_wait_seconds_) {
    phase_ = QueryPhase::TERMINAL;
    locked_status_ = PlannerQueryStatus::SERVER_UNAVAILABLE;
    return {LifecycleCommand::STOP_BATCH, true, locked_status_};
  }
  return {};
}

void QueryLifecycle::goal_submitted(std::uint64_t query_id, Clock::time_point now)
{
  if (phase_ != QueryPhase::WAITING_FOR_SERVER || query_id == 0U) {
    throw std::logic_error("invalid goal submission");
  }
  query_id_ = query_id;
  phase_ = QueryPhase::GOAL_PENDING;
  phase_start_ = now;
}

LifecycleEvent QueryLifecycle::goal_response(bool accepted, Clock::time_point)
{
  if (phase_ == QueryPhase::CLEANUP && cleanup_ == CleanupStatus::CANCEL_PENDING_HANDLE) {
    if (accepted) {
      handle_ = true;
      cleanup_ = CleanupStatus::CANCEL_REQUESTED;
      return {LifecycleCommand::CANCEL_GOAL, true, locked_status_};
    }
    cleanup_ = CleanupStatus::CONFIRMED;
    phase_ = QueryPhase::TERMINAL;
    return {LifecycleCommand::NONE, true, locked_status_};
  }
  if (phase_ != QueryPhase::GOAL_PENDING) {
    return {};
  }
  if (!accepted) {
    locked_status_ = PlannerQueryStatus::PLANNER_FAILURE;
    phase_ = QueryPhase::TERMINAL;
    return {LifecycleCommand::NONE, true, locked_status_};
  }
  handle_ = true;
  phase_ = QueryPhase::ACTIVE;
  return {};
}

LifecycleEvent QueryLifecycle::observe_deadlines(Clock::time_point now)
{
  if ((phase_ == QueryPhase::GOAL_PENDING || phase_ == QueryPhase::ACTIVE) &&
    std::chrono::duration<double>(now - phase_start_).count() >= query_seconds_)
  {
    return request_timeout(now);
  }
  if (phase_ == QueryPhase::CLEANUP &&
    std::chrono::duration<double>(now - phase_start_).count() >= cleanup_seconds_)
  {
    cleanup_ = CleanupStatus::UNCONFIRMED;
    phase_ = QueryPhase::TERMINAL;
    return {LifecycleCommand::STOP_BATCH, true, locked_status_};
  }
  return {};
}

LifecycleEvent QueryLifecycle::request_timeout(Clock::time_point now)
{
  if (phase_ != QueryPhase::GOAL_PENDING && phase_ != QueryPhase::ACTIVE) {
    return {};
  }
  locked_status_ = PlannerQueryStatus::TIMEOUT;
  phase_ = QueryPhase::CLEANUP;
  phase_start_ = now;
  if (handle_) {
    cleanup_ = CleanupStatus::CANCEL_REQUESTED;
    return {LifecycleCommand::CANCEL_GOAL, true, locked_status_};
  }
  cleanup_ = CleanupStatus::CANCEL_PENDING_HANDLE;
  return {LifecycleCommand::NONE, true, locked_status_};
}

LifecycleEvent QueryLifecycle::terminal_without_action(PlannerQueryStatus status)
{
  if (phase_ != QueryPhase::WAITING_FOR_SERVER) {return {};}
  locked_status_ = status;
  cleanup_ = CleanupStatus::NOT_REQUIRED;
  phase_ = QueryPhase::TERMINAL;
  return {LifecycleCommand::NONE, true, locked_status_};
}

LifecycleEvent QueryLifecycle::submission_uncertain(Clock::time_point now)
{
  if (phase_ != QueryPhase::GOAL_PENDING && phase_ != QueryPhase::ACTIVE) {return {};}
  locked_status_ = PlannerQueryStatus::PLANNER_FAILURE;
  phase_ = QueryPhase::CLEANUP;
  phase_start_ = now;
  cleanup_ = handle_ ? CleanupStatus::CANCEL_REQUESTED : CleanupStatus::CANCEL_PENDING_HANDLE;
  return {LifecycleCommand::NONE, true, locked_status_};
}

LifecycleEvent QueryLifecycle::result(PlannerQueryStatus status)
{
  if (phase_ == QueryPhase::CLEANUP) {
    cleanup_ = CleanupStatus::CONFIRMED;
    phase_ = QueryPhase::TERMINAL;
    return {LifecycleCommand::NONE, true, locked_status_};
  }
  if (phase_ != QueryPhase::ACTIVE && phase_ != QueryPhase::GOAL_PENDING) {
    return {};
  }
  locked_status_ = status;
  cleanup_ = CleanupStatus::NOT_REQUIRED;
  phase_ = QueryPhase::TERMINAL;
  return {LifecycleCommand::NONE, true, status};
}

void QueryLifecycle::cancel_response(bool)
{
  // A cancel service response only acknowledges the request.  The action
  // result callback is the authoritative terminal confirmation.
}

bool QueryLifecycle::can_start_next() const noexcept
{
  return terminal() &&
         (cleanup_ == CleanupStatus::NOT_REQUIRED || cleanup_ == CleanupStatus::CONFIRMED);
}

bool QueryBudget::record_submission() noexcept
{
  if (!can_submit()) {
    return false;
  }
  ++submitted;
  return true;
}

CurrencyGatedPlannerResult gate_planner_result_by_currency(
  PlannerQueryResult result, JointSnapshotCurrencyStatus pre_query,
  JointSnapshotCurrencyStatus post_query,
  bool allow_rolling_planner_matrix)
{
  CurrencyGatedPlannerResult output;
  if (result.status == PlannerQueryStatus::SUCCESS && result.refined_cost) {
    output.diagnostic_refined_cost = result.refined_cost;
    if (pre_query == JointSnapshotCurrencyStatus::CURRENT &&
      post_query == JointSnapshotCurrencyStatus::CURRENT)
    {
      output.current_refined_cost = result.refined_cost;
      output.refined = true;
    } else if (allow_rolling_planner_matrix && result.status == PlannerQueryStatus::SUCCESS) {
      // Preserve a successful physical path as a rolling estimate. The
      // admission layer will still reject structural identity changes and
      // will label the result ONLINE_ESTIMATE rather than B3_CURRENT.
      output.current_refined_cost = result.refined_cost;
      output.refined = true;
    } else {
      result.status = PlannerQueryStatus::STALE;
      result.reason = "planner result is diagnostic-only because the frozen snapshot is stale";
      result.refined_cost.reset();
    }
  }
  output.result = std::move(result);
  return output;
}

const char * to_string(QueryPhase value) noexcept
{
  switch (value) {
    case QueryPhase::READY: return "READY";
    case QueryPhase::WAITING_FOR_SERVER: return "WAITING_FOR_SERVER";
    case QueryPhase::GOAL_PENDING: return "GOAL_PENDING";
    case QueryPhase::ACTIVE: return "ACTIVE";
    case QueryPhase::CLEANUP: return "CLEANUP";
    case QueryPhase::TERMINAL: return "TERMINAL";
  }
  return "UNKNOWN";
}

const char * to_string(CleanupStatus value) noexcept
{
  switch (value) {
    case CleanupStatus::NOT_REQUIRED: return "NOT_REQUIRED";
    case CleanupStatus::CANCEL_PENDING_HANDLE: return "CANCEL_PENDING_HANDLE";
    case CleanupStatus::CANCEL_REQUESTED: return "CANCEL_REQUESTED";
    case CleanupStatus::CONFIRMED: return "CONFIRMED";
    case CleanupStatus::UNCONFIRMED: return "UNCONFIRMED";
  }
  return "UNKNOWN";
}

}  // namespace tag_ch2::ros_adapter
