#pragma once

#include "tag_ch2_ros_adapter/tag_ch2_decision_ros_bridge.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_planner_action_executor.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_raw_costmap_pair_observer.hpp"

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
  std::string required_source_revision;
  std::size_t max_candidates{};
  std::optional<std::int64_t> max_candidate_map_time_delta_ns{2000000000LL};
  std::chrono::steady_clock::duration query_wait_timeout{std::chrono::seconds(5)};
  std::chrono::steady_clock::duration cleanup_wait_timeout{std::chrono::seconds(5)};
  std::optional<SteadyTimePoint> decision_deadline;
  std::function<SteadyTimePoint()> clock_now;
  bool baseline_fallback{};
  bool lightweight_raw_cost_currency_enabled{false};
  bool rolling_planner_matrix_enabled{false};
  bool full_plancost_rolling_decision_enabled{false};
  // V6 mode admits a structurally valid Planner result as a rolling path
  // estimate. It does not use FullCurrency to certify the result as current.
  bool full_plancost_independent_enabled{false};
  std::shared_ptr<RawCostmapPairObserver> raw_costmap_pair_observer;
  // Deterministic integration-test seam.  It runs on the ROS context after
  // at_complete is captured and before the decision worker is notified.
  std::function<void()> before_result_delivery;
  // Deterministic integration-test seam. It runs on the decision worker before
  // each explicit decision currency observation and must not drive the Action
  // executor. Production leaves it empty.
  std::function<void(std::size_t)> before_currency_observation;
  // Optional deterministic test seam called immediately before the initial
  // freeze is acquired. Production leaves it empty.
  std::function<void()> before_initial_freeze;
  // Optional deterministic test seam called once per actual joint-snapshot
  // build attempt. It is empty in production deployments.
  std::function<void(std::uint64_t)> refreeze_attempt_observer;
  std::function<MotionHeadingObservation()> motion_heading_provider;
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
  FrozenSourceIdentity source_identity;
  Edge edge;
};

enum class RealRosCurrencyDiagnosticEvent {INITIAL_FREEZE_CURRENCY,
  DECISION_CURRENCY_OBSERVATION, PRE_SUBMIT_CURRENCY, QUERY_RESULT_CURRENCY,
  CURRENCY_IDENTITY_MISMATCH};
struct RealRosCurrencyDiagnostic
{
  std::uint64_t observation_sequence{};
  RealRosCurrencyDiagnosticEvent event{};
  SteadyDuration steady_offset_from_freeze{};
  std::optional<FullCurrencyObservation> full;
  OracleCurrencyObservation decision;
  // Identity is captured at the same gate observation; it is not reconstructed
  // later from mutable ROS stores.
  std::string session_id;
  std::uint64_t batch_id{};
  std::uint64_t decision_id{};
  std::uint64_t freeze_id{};
  bool fresh_input_reentry_eligible{};
  std::string recovery_classification{"NOT_APPLICABLE"};
  std::string initial_freeze_failure_kind{"NOT_APPLICABLE"};
};

// The diagnostic ring is metadata-only: Currency continues to consume the
// existing snapshot/version/geometry structures.  These limits make the
// observation contract auditable without introducing a second map truth.
constexpr std::size_t kCurrencyObservationMaxRecords = 32U;
constexpr std::size_t kCurrencyObservationMaxRecordBytes = 256U * 1024U;
constexpr std::size_t kCurrencyObservationMaxEpisodeBytes = 2U * 1024U * 1024U;

class RealRosDecisionOracle final : public DecisionOracle
{
public:
  explicit RealRosDecisionOracle(RealRosDecisionOracleConfig config);
  ~RealRosDecisionOracle() override;

  SteadyTimePoint now() const override;
  std::optional<SteadyTimePoint> decision_deadline() const override;
  std::optional<DecisionFreezeInput> acquire_initial_freeze() override;
  InitialFreezeFailure initial_freeze_failure() const override;
  RefreezeAcquireResult acquire_refreeze(
    const FrozenSourceIdentity & invalidated_identity,
    SteadyTimePoint cycle_deadline) override;
  RefreezeActivationResult activate_refreeze(
    const FrozenSourceIdentity & accepted_identity,
    SteadyTimePoint cycle_deadline) override;
  OracleCurrencyObservation observe_currency(
    const FrozenSourceIdentity & identity, SteadyTimePoint at) override;
  std::map<Edge, RiskEligibility> observe_risks(
    const FrozenSourceIdentity & identity, SteadyTimePoint at) override;
  MotionHeadingObservation observe_motion_heading(
    const FrozenSourceIdentity &, SteadyTimePoint) override;
  OracleQueryResponse submit_query(
    const Edge & edge, const FrozenSourceIdentity & identity, SteadyTimePoint at) override;
  bool confirm_cleanup(SteadyTimePoint deadline) override;
  std::size_t episode_submitted_queries() const override;
  std::size_t episode_query_limit() const override;
  bool stop_requested() const override;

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
  RawCostmapPairObserverStats raw_costmap_pair_observer_stats() const;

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
  FullCurrencyObservation observe_full_currency_for_locked(
    const RosFrozenDecisionBundle & bundle) const;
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
  RosFrozenDecisionBundle active_bundle_;
  std::optional<RosFrozenDecisionBundle> pending_bundle_;
  std::shared_ptr<PlannerActionExecutor> executor_;
  mutable std::mutex data_mutex_;
  std::condition_variable refreeze_ready_;
  mutable std::mutex command_mutex_;
  std::condition_variable idle_cv_;
  mutable std::mutex diagnostic_mutex_;
  std::deque<std::shared_ptr<QueryExchange>> commands_;
  std::shared_ptr<ActiveQuery> active_;
  std::optional<std::thread::id> ros_thread_id_;
  bool initial_freeze_consumed_{};
  InitialFreezeFailure initial_freeze_failure_{};
  bool stop_requested_{};
  bool shutdown_{};
  bool refreeze_stop_requested_{};
  bool action_inflight_{};
  bool cleanup_unconfirmed_gate_{};
  std::optional<std::int64_t> latest_simulation_time_ns_;
  std::uint64_t data_generation_{};
  std::uint64_t refreeze_input_generation_{};
  std::uint64_t refreeze_build_attempts_{};
  std::string last_candidate_rejection_reason_;
  std::string last_rejected_candidate_session_id_;
  std::uint64_t last_rejected_candidate_batch_id_{};
  std::uint64_t next_joint_snapshot_id_{};
  std::uint64_t next_candidate_pool_snapshot_id_{};
  std::uint64_t next_freeze_id_{};
  std::uint64_t next_query_id_{1U};
  std::vector<RealRosQueryDiagnostic> diagnostics_;
  std::vector<RealRosCurrencyDiagnostic> currency_diagnostics_;
  std::uint64_t next_currency_observation_{1U};
  std::size_t decision_currency_observation_count_{};
  bool currency_diagnostics_truncated_{};
  std::uint64_t dropped_currency_observation_count_{};

public:
  // Read-only diagnostic used by deterministic refreeze integration tests.
  std::uint64_t refreeze_build_attempt_count() const;
};

}  // namespace tag_ch2::ros_adapter
