#pragma once
#include "tag_ch2_ros_adapter/tag_ch2_planner_query_contract.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace tag_ch2::ros_adapter
{

enum class QueryPhase {READY, WAITING_FOR_SERVER, GOAL_PENDING, ACTIVE, CLEANUP, TERMINAL};
enum class CleanupStatus {
  NOT_REQUIRED, CANCEL_PENDING_HANDLE, CANCEL_REQUESTED, CONFIRMED, UNCONFIRMED
};
enum class LifecycleCommand {NONE, SEND_GOAL, CANCEL_GOAL, STOP_BATCH};

struct LifecycleEvent
{
  LifecycleCommand command{LifecycleCommand::NONE};
  bool result_locked{};
  PlannerQueryStatus status{PlannerQueryStatus::INVALID_REQUEST};
};

class QueryLifecycle
{
public:
  using Clock = std::chrono::steady_clock;
  QueryLifecycle(double server_wait_seconds, double query_seconds, double cleanup_seconds);
  void begin_waiting(Clock::time_point now);
  LifecycleEvent observe_server(bool available, Clock::time_point now);
  void goal_submitted(std::uint64_t query_id, Clock::time_point now);
  LifecycleEvent goal_response(bool accepted, Clock::time_point now);
  LifecycleEvent observe_deadlines(Clock::time_point now);
  LifecycleEvent request_timeout(Clock::time_point now);
  LifecycleEvent terminal_without_action(PlannerQueryStatus status);
  LifecycleEvent submission_uncertain(Clock::time_point now);
  LifecycleEvent result(PlannerQueryStatus status);
  void cancel_response(bool accepted);
  QueryPhase phase() const noexcept {return phase_;}
  CleanupStatus cleanup() const noexcept {return cleanup_;}
  PlannerQueryStatus locked_status() const noexcept {return locked_status_;}
  bool terminal() const noexcept {return phase_ == QueryPhase::TERMINAL;}
  bool can_start_next() const noexcept;
  std::uint64_t query_id() const noexcept {return query_id_;}

private:
  double server_wait_seconds_, query_seconds_, cleanup_seconds_;
  QueryPhase phase_{QueryPhase::READY};
  CleanupStatus cleanup_{CleanupStatus::NOT_REQUIRED};
  PlannerQueryStatus locked_status_{PlannerQueryStatus::INVALID_REQUEST};
  Clock::time_point phase_start_{};
  std::uint64_t query_id_{};
  bool handle_{};
};

struct QueryBudget
{
  std::size_t maximum{5};
  std::size_t submitted{};
  bool can_submit() const noexcept {return submitted < maximum;}
  bool record_submission() noexcept;
  std::size_t remaining() const noexcept {return maximum - submitted;}
};

struct CurrencyGatedPlannerResult
{
  PlannerQueryResult result;
  std::optional<double> diagnostic_refined_cost;
  std::optional<double> current_refined_cost;
  bool refined{};
};

CurrencyGatedPlannerResult gate_planner_result_by_currency(
  PlannerQueryResult result,
  JointSnapshotCurrencyStatus pre_query,
  JointSnapshotCurrencyStatus post_query,
  bool allow_rolling_planner_matrix = false);

const char * to_string(QueryPhase) noexcept;
const char * to_string(CleanupStatus) noexcept;

}  // namespace tag_ch2::ros_adapter
