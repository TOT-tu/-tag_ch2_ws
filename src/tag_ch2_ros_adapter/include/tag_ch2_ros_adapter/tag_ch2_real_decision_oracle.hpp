#pragma once

#include "tag_ch2_ros_adapter/tag_ch2_decision_ros_bridge.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_planner_action_executor.hpp"

#include <chrono>
#include <condition_variable>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

namespace tag_ch2::ros_adapter
{

// All methods named ros_* are owned by one ROS execution context.  The
// DecisionOracle methods are called by the decision worker and communicate
// through a bounded command/result channel; they never mutate the executor.
struct RealRosDecisionOracleConfig
{
  std::shared_ptr<MapSnapshotStore> maps;
  std::shared_ptr<FrontierBatchStore> candidates;
  RosFrozenDecisionBundle initial_bundle;
  PlannerConfigurationIdentity current_planner;
  std::uint64_t current_local_parameter_version{};
  std::string transport_action_name;
  std::shared_ptr<PlannerActionTransport> transport;
  PlannerActionExecutorConfig executor_config;
  CostAdmissionConfig cost_admission;
  RiskAdmissionConfig risk_admission;
  std::chrono::steady_clock::duration query_wait_timeout{std::chrono::seconds(5)};
  std::chrono::steady_clock::duration cleanup_wait_timeout{std::chrono::seconds(5)};
  // Deterministic integration-test seam.  It runs on the ROS context after
  // at_complete is captured and before the decision worker is notified.
  std::function<void()> before_result_delivery;
};

// Immutable, read-only audit material for a query that reached an executor
// completion event.  It deliberately reports the executor's facts and the
// admission decision without participating in either decision.
struct RealRosQueryDiagnostic
{
  std::uint64_t query_id{};
  PlannerActionExecutionResult execution;
  std::optional<FullCurrencyObservation> at_submit;
  std::optional<FullCurrencyObservation> at_complete;
  std::optional<FullCurrencyObservation> at_use;
  std::optional<CostAdmissionResult> admission;
  SteadyDuration admission_duration{};
};

enum class RealRosCurrencyDiagnosticEvent {INITIAL_FREEZE_CURRENCY,
  DECISION_CURRENCY_OBSERVATION, PRE_SUBMIT_CURRENCY, CURRENCY_IDENTITY_MISMATCH};
struct RealRosCurrencyDiagnostic
{
  std::uint64_t observation_sequence{};
  RealRosCurrencyDiagnosticEvent event{};
  SteadyDuration steady_offset_from_freeze{};
  std::optional<FullCurrencyObservation> full;
  OracleCurrencyObservation decision;
};

class RealRosDecisionOracle final : public DecisionOracle
{
public:
  explicit RealRosDecisionOracle(RealRosDecisionOracleConfig config);
  ~RealRosDecisionOracle() override;

  SteadyTimePoint now() const override;
  std::optional<DecisionFreezeInput> acquire_initial_freeze() override;
  std::optional<DecisionFreezeInput> acquire_refreeze(
    const FrozenSourceIdentity & invalidated_identity) override;
  OracleCurrencyObservation observe_currency(
    const FrozenSourceIdentity & identity, SteadyTimePoint at) override;
  std::map<Edge, RiskEligibility> observe_risks(
    const FrozenSourceIdentity & identity, SteadyTimePoint at) override;
  OracleQueryResponse submit_query(
    const Edge & edge, const FrozenSourceIdentity & identity, SteadyTimePoint at) override;

  // ROS-context-only lifecycle driver.  It is intentionally nonblocking.
  void ros_tick(SteadyTimePoint now);
  void ros_request_stop();
  void ros_shutdown();
  void ros_observe_simulation_time(std::int64_t simulation_time_ns);
  void ros_notify_time_reset();
  bool ros_idle() const;
  std::vector<RealRosQueryDiagnostic> query_diagnostics() const;
  std::vector<RealRosCurrencyDiagnostic> currency_diagnostics() const;
  bool currency_diagnostics_truncated() const;
  std::uint64_t dropped_currency_observation_count() const;

  // ROS-context-only data ingress.  Store access from the decision worker is
  // protected by the same data mutex used here.
  void ros_receive_occupancy(
    const nav_msgs::msg::OccupancyGrid & message, std::int64_t receive_time_ns,
    SteadyTimePoint received_at);
  void ros_receive_cost(
    const nav2_msgs::msg::Costmap & message, std::int64_t receive_time_ns,
    SteadyTimePoint received_at);
  void ros_receive_candidates(
    const frontier_exploration_ros2::msg::TagCh2FrontierBatch & message);

private:
  struct QueryExchange;
  struct ActiveQuery;

  FullCurrencyObservation observe_full_currency_locked() const;
  RosCurrencyBridgeResult observe_bridge_currency_locked() const;
  FrozenDecisionIdentity identity_for_request_locked(const PlannerQueryRequest & request) const;
  void handle_executor_event(const PlannerActionExecutorEvent & event);
  void start_next_command_ros(SteadyTimePoint now);
  void deliver_completed_ros();
  OracleQueryResponse make_response(
    const std::shared_ptr<QueryExchange> & exchange, SteadyTimePoint used_at);
  void assert_ros_context();
  void record_currency_locked(RealRosCurrencyDiagnosticEvent event,
    std::optional<FullCurrencyObservation> full, const OracleCurrencyObservation & decision);

  RealRosDecisionOracleConfig config_;
  std::shared_ptr<PlannerActionExecutor> executor_;
  mutable std::mutex data_mutex_;
  mutable std::mutex command_mutex_;
  mutable std::mutex diagnostic_mutex_;
  std::deque<std::shared_ptr<QueryExchange>> commands_;
  std::shared_ptr<ActiveQuery> active_;
  std::optional<std::thread::id> ros_thread_id_;
  bool initial_freeze_consumed_{};
  bool stop_requested_{};
  bool shutdown_{};
  std::uint64_t next_query_id_{1U};
  std::vector<RealRosQueryDiagnostic> diagnostics_;
  std::vector<RealRosCurrencyDiagnostic> currency_diagnostics_;
  std::uint64_t next_currency_observation_{1U};
  bool currency_diagnostics_truncated_{};
  std::uint64_t dropped_currency_observation_count_{};
};

}  // namespace tag_ch2::ros_adapter
