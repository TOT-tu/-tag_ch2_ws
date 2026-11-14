#include "tag_ch2_ros_adapter/tag_ch2_real_decision_oracle.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_real_decision_probe_support.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <fstream>
#include <future>
#include <functional>
#include <iostream>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace
{
using namespace tag_ch2;
using namespace tag_ch2::ros_adapter;
using Clock = std::chrono::steady_clock;
using Batch = frontier_exploration_ros2::msg::TagCh2FrontierBatch;
constexpr std::int64_t kSecond = 1000000000LL;
constexpr char kRevision[] = "43c2d60b926190d615670d38f7d765124f42b037";

void require(bool value, const std::string & reason)
{
  if (!value) {throw std::runtime_error(reason);}
}

nav_msgs::msg::OccupancyGrid occupancy(std::int8_t first = 0)
{
  nav_msgs::msg::OccupancyGrid value;
  value.header.frame_id = "map"; value.header.stamp.sec = 10;
  value.info.width = 30U; value.info.height = 30U; value.info.resolution = 1.0;
  value.info.origin.orientation.w = 1.0; value.data.assign(900U, 0); value.data.front() = first;
  return value;
}

nav2_msgs::msg::Costmap costmap(std::uint8_t first = 0U)
{
  nav2_msgs::msg::Costmap value;
  value.header.frame_id = "map"; value.header.stamp.sec = 10;
  value.metadata.size_x = 30U; value.metadata.size_y = 30U; value.metadata.resolution = 1.0;
  value.metadata.origin.orientation.w = 1.0; value.data.assign(900U, 0U); value.data.front() = first;
  return value;
}

Batch batch(std::uint64_t batch_id = 1U, std::size_t candidate_count = 3U)
{
  Batch value;
  value.header.frame_id = "map"; value.header.stamp.sec = 10; value.schema_version = 2U;
  value.source_revision = kRevision; value.source_kind = "MAIN_FRONTIER_EXPLORER_POST_SUPPRESSION";
  value.session_id = "real-refreeze"; value.batch_id = batch_id;
  value.event_type = Batch::EVENT_NORMAL_SELECTION;
  value.outcome = Batch::OUTCOME_CANDIDATES_AVAILABLE;
  value.suppression_filter_executed = true; value.suppression_enabled = true;
  value.suppression_runtime_active = true;
  value.candidates_before_suppression = static_cast<std::uint32_t>(candidate_count);
  value.candidates_after_suppression = static_cast<std::uint32_t>(candidate_count);
  value.map_generation = batch_id; value.decision_map_generation = batch_id + 1U;
  value.costmap_generation = batch_id + 2U; value.local_costmap_generation = batch_id + 3U;
  value.robot_pose.position.x = 2.5; value.robot_pose.position.y = 2.5;
  value.robot_pose.orientation.w = 1.0; value.robot_pose_stamp.sec = 10;
  value.robot_pose_source = "test"; value.parameters.schema_version = 1U;
  value.parameters.global_frame = "map"; value.parameters.robot_base_frame = "base_footprint";
  value.parameters.fingerprint_fnv1a64 = formal_candidate_parameter_fingerprint(value.parameters);
  for (std::size_t index = 0U; index < candidate_count; ++index) {
    frontier_exploration_ros2::msg::TagCh2FrontierCandidate candidate;
    candidate.source_index = static_cast<std::uint32_t>(index);
    candidate.pre_suppression_source_index = static_cast<std::uint32_t>(index);
    candidate.centroid.x = 5.5 + 2.0 * static_cast<double>(index);
    candidate.centroid.y = 5.5 + 0.25 * static_cast<double>(batch_id - 1U);
    candidate.center_point = candidate.centroid; candidate.has_goal_point = true;
    candidate.goal_point = candidate.centroid; candidate.size = static_cast<std::int32_t>(5U + index);
    value.candidates.push_back(candidate);
  }
  return value;
}

PlannerConfigurationIdentity planner()
{
  return {"/compute_path_to_pose", "NonDefaultGrid", false,
    "frozen-planner-config", "synthetic-test", 7U};
}

class FakeTransport final : public PlannerActionTransport
{
public:
  enum class Mode {SUCCESS, DELAY};
  explicit FakeTransport(Mode mode = Mode::SUCCESS) : mode_(mode) {}
  bool server_ready() const override {return true;}
  void send_goal(std::shared_ptr<const PlannerQueryRequest> request, std::uint64_t query_id,
    GoalResponseCallback goal, ResultCallback result) override
  {
    ++send_count; sent_joint_snapshot_ids.push_back(request->identity.joint_snapshot_id);
    ++active_count; max_active_count = std::max(max_active_count, active_count);
    goal(true);
    if (mode_ == Mode::DELAY) {
      pending_request = std::move(request); pending_result = std::move(result);
      pending_query_id = query_id; return;
    }
    complete(request, std::move(result));
  }
  void cancel_goal(std::uint64_t, CancelResponseCallback callback) override
  {
    ++cancel_count; callback(true);
  }
  void release_delayed()
  {
    if (!pending_result) {return;}
    auto request = std::move(pending_request); auto callback = std::move(pending_result);
    complete(request, std::move(callback)); ++late_completion_count;
  }
  void complete(const std::shared_ptr<const PlannerQueryRequest> & request, ResultCallback result)
  {
    PlannerExecutionResult execution; execution.status = PlannerExecutionStatus::SUCCESS;
    execution.path_frame_id = request->start.frame_id;
    execution.path = {request->start.position,
      {request->start.position.x + 0.5, request->start.position.y + 2.0}, request->goal.position};
    --active_count; result(std::move(execution));
  }
  Mode mode_;
  std::size_t send_count{}; std::size_t cancel_count{}; std::size_t active_count{};
  std::size_t max_active_count{}; std::size_t late_completion_count{};
  std::uint64_t pending_query_id{};
  std::vector<std::uint64_t> sent_joint_snapshot_ids;
  std::shared_ptr<const PlannerQueryRequest> pending_request;
  ResultCallback pending_result;
};

struct Fixture
{
  Clock::time_point now{Clock::now()};
  std::shared_ptr<MapSnapshotStore> maps{std::make_shared<MapSnapshotStore>()};
  std::shared_ptr<FrontierBatchStore> candidates;
  RosFrozenDecisionBundle bundle;
  explicit Fixture(std::size_t candidate_count = 3U, std::size_t horizon = 2U)
  {
    FrontierBatchAdapterConfig adapter; adapter.accepted_source_revisions = {kRevision};
    candidates = std::make_shared<FrontierBatchStore>(adapter);
    maps->receive_occupancy(occupancy(), 10 * kSecond, now);
    maps->receive_cost(costmap(), 10 * kSecond, now);
    const auto captured = maps->capture(10 * kSecond);
    const auto adapted = candidates->receive(batch(1U, candidate_count));
    require(captured.snapshot && adapted.batch, "initial fixture sources rejected");
    JointSnapshotBuildRequest request;
    request.joint_snapshot_id = 101U; request.candidate_pool_snapshot_id = 201U;
    request.maps = captured.snapshot; request.batch = adapted.batch;
    request.required_source_revision = kRevision; request.max_candidates = candidate_count;
    request.unified_cost = {1.0, 0.0, 0.0, EndpointPolicy::REQUEST_ENDPOINT_ADJUSTED,
      0.0, 0.0, 1.0e-9};
    request.local_parameter_version = 9U;
    request.risk_configuration = {0.0, 65, {0.4, 0.2, 0.4}};
    request.map_evidence.claimed_status = SourceAssociationStatus::NOT_VERIFIED;
    FastCorridorWorkspace workspace;
    const auto joint = build_joint_decision_snapshot(request, workspace);
    require(joint.snapshot != nullptr, "initial joint snapshot rejected");
    const auto frozen = build_ros_frozen_decision_bundle(
      {joint.snapshot, 900U, 77U, 1U, horizon, planner(), now});
    require(frozen.bundle.has_value(), "initial bundle rejected");
    bundle = *frozen.bundle;
  }
};

struct CurrencyMutation
{
  std::mutex mutex;
  std::condition_variable requested;
  std::condition_variable completed;
  std::vector<std::size_t> target_observations;
  std::size_t request_index{};
  bool waiting{};
  bool applied{};
  bool reset_map_on_apply{};

  void before_observation(std::size_t index)
  {
    if (std::find(target_observations.begin(), target_observations.end(), index) ==
      target_observations.end()) {return;}
    std::unique_lock<std::mutex> lock(mutex);
    request_index = index; waiting = true; applied = false; requested.notify_all();
    completed.wait(lock, [this] {return applied;});
    waiting = false;
  }
};

std::shared_ptr<RealRosDecisionOracle> make_oracle(
  Fixture & fixture, const std::shared_ptr<FakeTransport> & transport,
  CurrencyMutation * mutation = nullptr,
  std::chrono::milliseconds query_wait = std::chrono::milliseconds(500),
  std::chrono::milliseconds cleanup_wait = std::chrono::milliseconds(500),
  std::function<void(std::uint64_t)> attempt_observer = {})
{
  RealRosDecisionOracleConfig config;
  config.maps = fixture.maps; config.candidates = fixture.candidates;
  config.initial_bundle = fixture.bundle; config.current_planner = fixture.bundle.planner_configuration;
  config.current_local_parameter_version = 9U; config.transport_action_name = "/compute_path_to_pose";
  config.transport = transport; config.executor_config = {0.02, 0.02, 0.02};
  config.cost_admission = {std::chrono::seconds(1), std::nullopt};
  config.risk_admission = {std::chrono::seconds(1)};
  config.required_source_revision = kRevision; config.max_candidates = fixture.bundle.candidate_count;
  config.query_wait_timeout = query_wait;
  config.cleanup_wait_timeout = cleanup_wait;
  config.refreeze_attempt_observer = std::move(attempt_observer);
  if (mutation) {
    config.before_currency_observation =
      [mutation](std::size_t index) {mutation->before_observation(index);};
  }
  return std::make_shared<RealRosDecisionOracle>(std::move(config));
}

DecisionCycleConfig cycle_config(std::size_t budget = 2U)
{
  DecisionCycleConfig config; config.query_budget = budget; config.dp_budget = 32U;
  config.phase1_alpha = 1.0; config.horizon = 2U; config.max_refreezes = 1U;
  config.prepare_duration = std::chrono::seconds(1);
  config.cycle_duration = std::chrono::seconds(2);
  config.cost_max_age = std::chrono::seconds(1); return config;
}

DecisionResult run_with_pump(
  const std::shared_ptr<RealRosDecisionOracle> & oracle, const DecisionCycleConfig & config,
  Fixture & fixture, CurrencyMutation * mutation = nullptr,
  std::function<void()> pump_hook = {})
{
  DecisionResult result; std::exception_ptr failure; std::atomic<bool> done{false};
  std::thread worker([&] {
      try {result = run_decision_cycle(*oracle, config, 77U);}
      catch (...) {failure = std::current_exception();}
      done.store(true);
      if (mutation) {mutation->requested.notify_all();}
    });
  std::uint64_t next_batch = 2U;
  const auto deadline = Clock::now() + std::chrono::seconds(3);
  while (!done.load() && Clock::now() < deadline) {
    oracle->ros_tick(Clock::now());
    if (mutation) {
      std::unique_lock<std::mutex> lock(mutation->mutex);
      if (mutation->waiting && !mutation->applied) {
        const auto index = mutation->request_index;
        lock.unlock();
        if (mutation->reset_map_on_apply) {
          oracle->ros_notify_time_reset();
          oracle->ros_receive_candidates(batch(next_batch++, fixture.bundle.candidate_count));
          oracle->ros_observe_simulation_time(10 * kSecond);
        } else {
          oracle->ros_receive_cost(costmap(static_cast<std::uint8_t>(40U + index)),
            10 * kSecond, Clock::now());
          oracle->ros_receive_candidates(batch(next_batch++, fixture.bundle.candidate_count));
        }
        lock.lock(); mutation->applied = true; lock.unlock(); mutation->completed.notify_all();
      } else {
        mutation->requested.wait_for(lock, std::chrono::milliseconds(1),
          [&] {return mutation->waiting || done.load();});
      }
    } else {
      std::this_thread::yield();
    }
    if (pump_hook) {pump_hook();}
  }
  if (!done.load()) {oracle->ros_request_stop();}
  while (!done.load() && Clock::now() < deadline + std::chrono::seconds(1)) {
    oracle->ros_tick(Clock::now()); std::this_thread::yield();
  }
  require(done.load(), "decision worker exceeded bounded test pump deadline");
  worker.join(); if (failure) {std::rethrow_exception(failure);} return result;
}

struct Evidence
{
  std::string id; std::uint64_t old_freeze{}; std::uint64_t new_freeze{};
  std::size_t submitted{}; std::size_t dp{}; std::size_t phase1{};
  std::size_t refreezes{}; std::size_t max_inflight{};
  std::size_t attempts{}; bool restored{};
  std::string status; std::string reason;
};

void write_evidence(const std::vector<Evidence> & cases)
{
  std::ofstream out("tag_ch2_dfix_3_3_b_cases.json", std::ios::trunc);
  require(out.good(), "failed to open D-Fix-3.3-B evidence");
  out << "{\"cases\":[";
  for (std::size_t i = 0; i < cases.size(); ++i) {
    const auto & item = cases[i]; if (i) {out << ',';}
    out << "{\"case_id\":\"" << item.id << "\",\"status\":\"" << item.status
      << "\",\"old_freeze_id\":" << item.old_freeze << ",\"new_freeze_id\":"
      << item.new_freeze << ",\"submitted_q\":" << item.submitted
      << ",\"dp_solver_count\":" << item.dp << ",\"phase1_used\":" << item.phase1
      << ",\"refreeze_count\":" << item.refreezes << ",\"max_inflight\":"
      << item.max_inflight << ",\"attempts\":" << item.attempts
      << ",\"restored\":" << (item.restored ? "true" : "false")
      << ",\"reason\":\"" << item.reason << "\"}";
  }
  out << "]}\n"; require(out.good(), "failed to write D-Fix-3.3-B evidence");
}
}  // namespace

int main()
{
  std::vector<Evidence> evidence;
  const auto test = [](const char * name, const auto & body) {
      body(); std::cout << "PASS " << name << '\n';
    };
  try {
    test("B1_legal_real_oracle_refreeze", [&] {
      Fixture fixture; CurrencyMutation mutation; mutation.target_observations = {1U};
      const auto transport = std::make_shared<FakeTransport>();
      const auto result = run_with_pump(make_oracle(fixture, transport, &mutation),
        cycle_config(1U), fixture, &mutation);
      require(result.refreeze_trace.size() == 1U && result.refreeze_count == 1U &&
        result.final_freeze_id == 2U && result.refreeze_trace[0].old_batch_id == 1U &&
        result.refreeze_trace[0].new_batch_id == 2U && transport->send_count == 1U &&
        result.source_identity.joint_snapshot_id != fixture.bundle.source_identity.joint_snapshot_id &&
        result.source_identity.candidate_pool_snapshot_id !=
        fixture.bundle.source_identity.candidate_pool_snapshot_id &&
        result.source_identity.map_snapshot_id != fixture.bundle.source_identity.map_snapshot_id &&
        transport->sent_joint_snapshot_ids == std::vector<std::uint64_t>{102U},
        "legal refreeze did not isolate the invalid old freeze and query freeze 2");
      evidence.push_back({"B1", 1U, result.final_freeze_id, result.submitted_q,
        result.dp_solver_count, result.phase1_used, result.refreeze_count,
        transport->max_active_count, 0U, false, "PASS", to_string(result.refreeze_trace[0].acquire_status)});
    });
    test("B2_cost_and_attempted_isolation", [&] {
      Fixture fixture; CurrencyMutation mutation; mutation.target_observations = {2U};
      const auto transport = std::make_shared<FakeTransport>();
      const auto result = run_with_pump(make_oracle(fixture, transport, &mutation),
        cycle_config(2U), fixture, &mutation);
      require(result.refreeze_count == 1U && result.submitted_q == 2U &&
        result.query_trace.size() == 2U && result.query_trace[0].freeze_id == 1U &&
        result.query_trace[1].freeze_id == 2U && result.cost_update_trace.size() == 2U &&
        result.query_trace[0].edge == result.query_trace[1].edge &&
        result.cost_update_trace[0].freeze_id == 1U && result.cost_update_trace[1].freeze_id == 2U &&
        result.cost_update_trace[1].matrix_revision == 1U &&
        result.query_trace[1].cost_before != result.cost_update_trace[0].cost_after,
        "old online cost or attempted state leaked into the new frozen context");
      evidence.push_back({"B2", 1U, result.final_freeze_id, result.submitted_q,
        result.dp_solver_count, result.phase1_used, result.refreeze_count,
        transport->max_active_count, 0U, false, "PASS", "freeze-local C_work and attempted state"});
    });
    test("B3_budget_deadline_and_single_refreeze", [&] {
      Fixture fixture; CurrencyMutation mutation; mutation.target_observations = {3U, 5U};
      const auto transport = std::make_shared<FakeTransport>();
      auto config = cycle_config(3U); config.phase1_alpha = 0.4;
      const auto result = run_with_pump(make_oracle(fixture, transport, &mutation),
        config, fixture, &mutation);
      require(result.refreeze_trace.size() == 2U && result.refreeze_count == 1U &&
        result.refreeze_trace[1].acquire_status == RefreezeAcquireStatus::MAX_REFREEZES_REACHED &&
        result.refreeze_trace[0].submitted_q_before == 2U &&
        result.refreeze_trace[0].submitted_q_after == 2U &&
        result.refreeze_trace[0].dp_count_before > 0U &&
        result.refreeze_trace[0].dp_count_after == result.refreeze_trace[0].dp_count_before &&
        result.refreeze_trace[0].phase1_used_before == 2U &&
        result.refreeze_trace[0].phase1_used_after == 2U &&
        result.submitted_q == 3U && result.phase1_used == 2U && result.dp_solver_count > 0U &&
        result.submitted_q <= 3U && result.dp_solver_count <= 32U,
        "budgets were reset or a second refreeze was accepted");
      evidence.push_back({"B3", 1U, result.final_freeze_id, result.submitted_q,
        result.dp_solver_count, result.phase1_used, result.refreeze_count,
        transport->max_active_count, 0U, false, "PASS", to_string(result.refreeze_trace[1].acquire_status)});
    });
    test("B4_bounded_refreeze_failures", [&] {
      Fixture no_batch; const auto oracle = make_oracle(no_batch, std::make_shared<FakeTransport>());
      require(oracle->acquire_initial_freeze().has_value(), "initial freeze unavailable");
      oracle->ros_receive_cost(costmap(11U), 10 * kSecond, Clock::now());
      auto no_new = oracle->acquire_refreeze(no_batch.bundle.source_identity,
        Clock::now() + std::chrono::milliseconds(20));
      require(no_new.status == RefreezeAcquireStatus::NO_NEW_FORMAL_BATCH && !no_new.freeze,
        "unchanged candidate batch did not end at the bounded deadline");

      Fixture invalid; const auto invalid_oracle = make_oracle(invalid, std::make_shared<FakeTransport>());
      require(invalid_oracle->acquire_initial_freeze().has_value(), "invalid-case initial freeze unavailable");
      auto invalid_future = std::async(std::launch::async, [&] {
          return invalid_oracle->acquire_refreeze(invalid.bundle.source_identity,
            Clock::now() + std::chrono::seconds(1));
        });
      auto bad = batch(2U); bad.source_revision = "invalid-revision";
      invalid_oracle->ros_receive_candidates(bad);
      const auto invalid_result = invalid_future.get();
      require(invalid_result.status == RefreezeAcquireStatus::INVALID_JOINT_SNAPSHOT &&
        !invalid_result.freeze, "invalid formal batch was not rejected structurally");

      Fixture small(3U, 2U); const auto small_oracle = make_oracle(small, std::make_shared<FakeTransport>());
      require(small_oracle->acquire_initial_freeze().has_value(), "small-case initial freeze unavailable");
      small_oracle->ros_receive_cost(costmap(22U), 10 * kSecond, Clock::now());
      small_oracle->ros_receive_candidates(batch(2U, 1U));
      const auto insufficient = small_oracle->acquire_refreeze(small.bundle.source_identity,
        Clock::now() + std::chrono::seconds(1));
      require(insufficient.status == RefreezeAcquireStatus::INSUFFICIENT_CANDIDATES &&
        !insufficient.freeze, "insufficient exact-K candidate set was accepted");

      Fixture temporal; const auto temporal_oracle = make_oracle(temporal, std::make_shared<FakeTransport>());
      require(temporal_oracle->acquire_initial_freeze().has_value(),
        "temporal-case initial freeze unavailable");
      temporal_oracle->ros_receive_cost(costmap(23U), 10 * kSecond, Clock::now());
      auto late_batch = batch(2U); late_batch.header.stamp.sec = 100;
      late_batch.robot_pose_stamp.sec = 100;
      temporal_oracle->ros_receive_candidates(late_batch);
      const auto invalid_snapshot = temporal_oracle->acquire_refreeze(
        temporal.bundle.source_identity, Clock::now() + std::chrono::seconds(1));
      require(invalid_snapshot.status == RefreezeAcquireStatus::INVALID_JOINT_SNAPSHOT &&
        !invalid_snapshot.freeze, "temporally invalid joint snapshot was accepted");

      Fixture activation_fixture;
      const auto activation_oracle = make_oracle(
        activation_fixture, std::make_shared<FakeTransport>());
      require(activation_oracle->acquire_initial_freeze().has_value(),
        "activation-case initial freeze unavailable");
      activation_oracle->ros_receive_cost(costmap(24U), 10 * kSecond, Clock::now());
      activation_oracle->ros_receive_candidates(batch(2U));
      const auto activation_pending = activation_oracle->acquire_refreeze(
        activation_fixture.bundle.source_identity, Clock::now() + std::chrono::seconds(1));
      require(activation_pending.freeze.has_value(), "activation-case pending freeze unavailable");
      const auto wrong_identity = activation_oracle->activate_refreeze(
        activation_fixture.bundle.source_identity, Clock::now() + std::chrono::seconds(1));
      require(wrong_identity.status == RefreezeActivationStatus::IDENTITY_MISMATCH,
        "pending activation accepted the old frozen identity");
      activation_oracle->ros_receive_cost(costmap(25U), 10 * kSecond, Clock::now());
      const auto no_longer_current = activation_oracle->activate_refreeze(
        activation_pending.freeze->source_identity, Clock::now() + std::chrono::seconds(1));
      require(no_longer_current.status == RefreezeActivationStatus::NOT_CURRENT,
        "pending activation ignored a new hard currency invalidation");

      Fixture expired; const auto expired_oracle = make_oracle(expired, std::make_shared<FakeTransport>());
      require(expired_oracle->acquire_initial_freeze().has_value(),
        "deadline-case initial freeze unavailable");
      const auto already_expired = expired_oracle->acquire_refreeze(
        expired.bundle.source_identity, Clock::now() - std::chrono::nanoseconds(1));
      require(already_expired.status == RefreezeAcquireStatus::DEADLINE_EXPIRED &&
        !already_expired.freeze, "expired cycle deadline did not reject refreeze immediately");
      evidence.push_back({"B4", 1U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, false, "PASS",
        "NO_NEW_FORMAL_BATCH,INVALID_JOINT_SNAPSHOT,INSUFFICIENT_CANDIDATES,DEADLINE_EXPIRED"});
    });
    test("B5_action_stop_and_late_result_isolation", [&] {
      Fixture fixture; const auto transport = std::make_shared<FakeTransport>(FakeTransport::Mode::DELAY);
      const auto oracle = make_oracle(fixture, transport);
      const auto initial = oracle->acquire_initial_freeze();
      require(initial.has_value(), "B5 initial freeze unavailable");
      const Edge edge{0U, 1U};
      auto query = std::async(std::launch::async, [&] {
          return oracle->submit_query(edge, initial->source_identity, Clock::now());
        });
      const auto action_deadline = Clock::now() + std::chrono::seconds(1);
      while (transport->send_count == 0U && Clock::now() < action_deadline) {
        oracle->ros_tick(Clock::now()); std::this_thread::yield();
      }
      require(transport->send_count == 1U, "old Action was not submitted");
      oracle->ros_receive_cost(costmap(33U), 10 * kSecond, Clock::now());
      oracle->ros_receive_candidates(batch(2U));
      const auto pending = oracle->acquire_refreeze(initial->source_identity,
        Clock::now() + std::chrono::seconds(1));
      require(pending.freeze.has_value(), "B5 pending refreeze was not acquired");
      const auto activation = oracle->activate_refreeze(
        pending.freeze->source_identity, Clock::now() + std::chrono::seconds(1));
      require(activation.status == RefreezeActivationStatus::ACTION_NOT_CLEAN,
        "pending refreeze activated while the old Action remained in flight");
      oracle->ros_request_stop(); transport->release_delayed();
      const auto cleanup_deadline = Clock::now() + std::chrono::seconds(1);
      while (query.wait_for(std::chrono::milliseconds(0)) != std::future_status::ready &&
        Clock::now() < cleanup_deadline)
      {oracle->ros_tick(Clock::now()); std::this_thread::yield();}
      const auto old_response = query.get();
      require(old_response.source_identity.freeze_id == 1U && transport->max_active_count == 1U &&
        transport->send_count == 1U && transport->late_completion_count == 1U,
        "late old result crossed freeze identity or violated single-inflight gating");

      Fixture unconfirmed_fixture;
      const auto unconfirmed_transport =
        std::make_shared<FakeTransport>(FakeTransport::Mode::DELAY);
      const auto unconfirmed_oracle = make_oracle(unconfirmed_fixture, unconfirmed_transport,
        nullptr, std::chrono::milliseconds(30), std::chrono::milliseconds(30));
      const auto unconfirmed_initial = unconfirmed_oracle->acquire_initial_freeze();
      require(unconfirmed_initial.has_value(), "cleanup-case initial freeze unavailable");
      auto unconfirmed_query = std::async(std::launch::async, [&] {
          return unconfirmed_oracle->submit_query(
            edge, unconfirmed_initial->source_identity, Clock::now());
        });
      const auto unconfirmed_deadline = Clock::now() + std::chrono::seconds(1);
      while (unconfirmed_transport->send_count == 0U && Clock::now() < unconfirmed_deadline) {
        unconfirmed_oracle->ros_tick(Clock::now()); std::this_thread::yield();
      }
      unconfirmed_oracle->ros_receive_cost(costmap(34U), 10 * kSecond, Clock::now());
      unconfirmed_oracle->ros_receive_candidates(batch(2U));
      const auto unconfirmed_pending = unconfirmed_oracle->acquire_refreeze(
        unconfirmed_initial->source_identity, Clock::now() + std::chrono::seconds(1));
      require(unconfirmed_pending.freeze.has_value(), "cleanup-case pending refreeze unavailable");
      while (unconfirmed_query.wait_for(std::chrono::milliseconds(0)) != std::future_status::ready &&
        Clock::now() < unconfirmed_deadline)
      {unconfirmed_oracle->ros_tick(Clock::now()); std::this_thread::yield();}
      const auto unconfirmed_response = unconfirmed_query.get();
      require(unconfirmed_response.cleanup == OracleCleanupStatus::UNCONFIRMED,
        "unconfirmed Action cleanup was not preserved");
      const auto blocked_activation = unconfirmed_oracle->activate_refreeze(
        unconfirmed_pending.freeze->source_identity, Clock::now() + std::chrono::seconds(1));
      require(blocked_activation.status == RefreezeActivationStatus::ACTION_NOT_CLEAN &&
        unconfirmed_transport->send_count == 1U,
        "cleanup-unconfirmed state allowed refreeze activation or another Action");
      unconfirmed_oracle->ros_request_stop(); unconfirmed_transport->release_delayed();
      unconfirmed_oracle->ros_tick(Clock::now());

      Fixture stopped; const auto stopped_oracle = make_oracle(stopped, std::make_shared<FakeTransport>());
      require(stopped_oracle->acquire_initial_freeze().has_value(), "stop-case initial freeze unavailable");
      auto waiting = std::async(std::launch::async, [&] {
          return stopped_oracle->acquire_refreeze(stopped.bundle.source_identity,
            Clock::now() + std::chrono::seconds(1));
        });
      stopped_oracle->ros_request_stop();
      const auto stopped_result = waiting.get();
      require(stopped_result.status == RefreezeAcquireStatus::STOPPED,
        "Stop did not wake the bounded refreeze wait");
      evidence.push_back({"B5", 1U, pending.freeze->source_identity.freeze_id, 1U, 0U, 0U,
        0U, transport->max_active_count, 0U, false, "PASS", "ACTION_NOT_CLEAN,STOPPED,late-old-isolated"});
    });
    test("C1-T1_failed_capture_retries_only_after_recovery", [&] {
      Fixture fixture; CurrencyMutation mutation; mutation.target_observations = {1U};
      mutation.reset_map_on_apply = true;
      const auto transport = std::make_shared<FakeTransport>();
      bool restored = false;
      const auto oracle = make_oracle(fixture, transport, &mutation);
      const auto result = run_with_pump(oracle, cycle_config(1U), fixture, &mutation,
        [&] {
          if (!restored && oracle->refreeze_build_attempt_count() == 1U) {
            oracle->ros_receive_occupancy(occupancy(), 10 * kSecond, Clock::now());
            oracle->ros_receive_cost(costmap(), 10 * kSecond, Clock::now());
            restored = true;
          }
        });
      require(restored && oracle->refreeze_build_attempt_count() == 2U &&
        result.refreeze_count == 1U && result.final_freeze_id == 2U &&
        result.submitted_q == 1U,
        "failed refreeze capture was retried without a relevant input recovery: restored=" +
        std::to_string(restored) + " attempts=" +
        std::to_string(oracle->refreeze_build_attempt_count()) + " refreezes=" +
        std::to_string(result.refreeze_count) + " final=" +
        std::to_string(result.final_freeze_id));
      evidence.push_back({"C1-T1", 1U, result.final_freeze_id, result.submitted_q,
        result.dp_solver_count, result.phase1_used, result.refreeze_count,
        transport->max_active_count, oracle->refreeze_build_attempt_count(), restored,
        "PASS", "one failed capture, one recovery-triggered retry"});
    });

    test("C2-T1_cross_freeze_trace_identity", [&] {
      Fixture fixture; CurrencyMutation mutation; mutation.target_observations = {2U};
      const auto transport = std::make_shared<FakeTransport>();
      const auto oracle = make_oracle(fixture, transport, &mutation);
      const auto result = run_with_pump(oracle, cycle_config(2U), fixture, &mutation);
      require(result.query_trace.size() == 2U && result.cost_update_trace.size() == 2U &&
        result.query_trace[0].edge == result.query_trace[1].edge &&
        result.query_trace[0].freeze_id == 1U && result.query_trace[1].freeze_id == 2U,
        "cross-freeze query trace did not preserve edge and freeze identity");
      std::ofstream out("tag_ch2_dfix_3_3_b_cross_freeze.json", std::ios::trunc);
      require(out.good(), "failed to open cross-freeze evidence");
      out << "{\"decision\":{";
      write_query_trace_json(out, result.query_trace, SteadyTimePoint{}); out << ',';
      write_cost_update_trace_json(out, result.cost_update_trace); out << "},\"action_diagnostics\":[";
      const auto diagnostics = oracle->query_diagnostics();
      for (std::size_t i = 0; i < diagnostics.size(); ++i) {
        if (i) {out << ',';} write_action_identity_json(out, diagnostics[i]);
      }
      out << "]}\n";
      require(out.good(), "failed to write cross-freeze evidence");
      evidence.push_back({"C2-T1", 1U, result.final_freeze_id, result.submitted_q,
        result.dp_solver_count, result.phase1_used, result.refreeze_count,
        transport->max_active_count, 0U, false, "PASS", "cross-freeze identity trace"});
    });

    test("C2-T2_final_freeze_without_new_cost_update", [&] {
      Fixture fixture; CurrencyMutation mutation; mutation.target_observations = {2U};
      const auto transport = std::make_shared<FakeTransport>();
      const auto oracle = make_oracle(fixture, transport, &mutation);
      auto config = cycle_config(1U);
      const auto result = run_with_pump(oracle, config, fixture, &mutation);
      require(result.final_freeze_id == 2U && result.final_matrix_revision.has_value() &&
        *result.final_matrix_revision == 0U && result.cost_update_trace.size() == 1U &&
        result.cost_update_trace.front().freeze_id == 1U,
        "final matrix revision was confused with the last historical update");
      evidence.push_back({"C2-T2", 1U, result.final_freeze_id, result.submitted_q,
        result.dp_solver_count, result.phase1_used, result.refreeze_count,
        transport->max_active_count, 0U, false, "PASS", "final freeze revision is distinct"});
    });
    write_evidence(evidence);
    require(evidence.size() == 8U, "incomplete D-Fix-3.3-B evidence matrix");
    std::cout << "B1-B5, C1-T1, C2-T1, C2-T2 passed\n";
  } catch (const std::exception & error) {
    std::cerr << "FAIL: " << error.what() << '\n'; return 1;
  }
  return 0;
}
