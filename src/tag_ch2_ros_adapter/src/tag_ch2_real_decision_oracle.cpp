#include "tag_ch2_ros_adapter/tag_ch2_real_decision_oracle.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace tag_ch2::ros_adapter
{
namespace
{
bool planner_equal(const PlannerConfigurationIdentity & left,
  const PlannerConfigurationIdentity & right) noexcept
{
  return left.action_name == right.action_name && left.planner_id == right.planner_id &&
         left.use_start == right.use_start &&
         left.relevant_configuration_identity == right.relevant_configuration_identity &&
         left.configuration_source == right.configuration_source &&
         left.configuration_version == right.configuration_version;
}

JointSnapshotCurrencyStatus query_currency_status(const FullCurrencyObservation & observation)
{
  return observation.status == FullCurrencyStatus::CURRENT ?
    JointSnapshotCurrencyStatus::CURRENT : JointSnapshotCurrencyStatus::OCCUPANCY_CONTENT_CHANGED;
}

OracleB3Status oracle_b3_status(PlannerQueryStatus status)
{
  switch (status) {
    case PlannerQueryStatus::SUCCESS: return OracleB3Status::SUCCESS;
    case PlannerQueryStatus::STALE: return OracleB3Status::STALE;
    case PlannerQueryStatus::TIMEOUT: return OracleB3Status::TIMEOUT;
    default: return OracleB3Status::FAILURE;
  }
}

OracleFailureKind oracle_failure_kind(PlannerQueryStatus status)
{
  switch (status) {
    case PlannerQueryStatus::STALE: return OracleFailureKind::STALE;
    case PlannerQueryStatus::TIMEOUT: return OracleFailureKind::TIMEOUT;
    case PlannerQueryStatus::NO_VALID_PATH: return OracleFailureKind::UNTRUSTED_FAILURE;
    case PlannerQueryStatus::SERVER_UNAVAILABLE:
    case PlannerQueryStatus::PLANNER_FAILURE:
    case PlannerQueryStatus::CANCELED:
    case PlannerQueryStatus::INVALID_REQUEST:
    case PlannerQueryStatus::INVALID_ENDPOINT:
    case PlannerQueryStatus::INVALID_RESULT:
      return OracleFailureKind::SERVICE_ERROR;
    case PlannerQueryStatus::SUCCESS: return OracleFailureKind::NONE;
  }
  return OracleFailureKind::UNTRUSTED_FAILURE;
}

AdmissionKind admission_kind(CostAdmission admission)
{
  switch (admission) {
    case CostAdmission::B3_CURRENT: return AdmissionKind::B3_CURRENT;
    case CostAdmission::ONLINE_ESTIMATE: return AdmissionKind::ONLINE_ESTIMATE;
    case CostAdmission::LIGHTWEIGHT_NONCERTIFIED_ESTIMATE: return AdmissionKind::LIGHTWEIGHT_NONCERTIFIED_ESTIMATE;
    case CostAdmission::DIAGNOSTIC_ONLY: return AdmissionKind::DIAGNOSTIC_ONLY;
    case CostAdmission::NO_RESULT: return AdmissionKind::NO_RESULT;
  }
  return AdmissionKind::NO_RESULT;
}
}  // namespace

struct RealRosDecisionOracle::QueryExchange
{
  Edge edge;
  FrozenSourceIdentity identity;
  SteadyTimePoint requested_at{};
  std::mutex mutex;
  std::condition_variable ready;
  bool cancelled{};
  bool clean_deadline_or_stop_rejection{};
  bool stop_requested{};
  bool submission_attempt{};
  bool delivered{};
  std::optional<SteadyTimePoint> submitted_at;
  std::optional<PlannerActionExecutionResult> completion;
  std::optional<FullCurrencyObservation> at_submit;
  std::optional<FullCurrencyObservation> at_complete;
  std::string reason;
};

struct RealRosDecisionOracle::ActiveQuery
{
  std::uint64_t query_id{};
  std::shared_ptr<QueryExchange> exchange;
  std::shared_ptr<const PlannerQueryRequest> request;
};

RealRosDecisionOracle::RealRosDecisionOracle(RealRosDecisionOracleConfig config)
: config_(std::move(config)), active_bundle_(config_.initial_bundle)
{
  config_.cost_admission.lightweight_raw_cost_currency_enabled = config_.lightweight_raw_cost_currency_enabled;
  config_.cost_admission.rolling_planner_matrix_enabled = config_.rolling_planner_matrix_enabled;
  config_.cost_admission.full_plancost_rolling_decision_enabled =
    config_.full_plancost_rolling_decision_enabled;
  config_.risk_admission.lightweight_raw_cost_currency_enabled = config_.lightweight_raw_cost_currency_enabled;
  if (!config_.maps || !config_.candidates || !config_.initial_bundle.joint_snapshot ||
    !config_.transport || config_.transport_action_name.empty() ||
    !planner_equal(config_.initial_bundle.planner_configuration, config_.current_planner) ||
    config_.current_local_parameter_version == 0U ||
    config_.query_wait_timeout <= SteadyDuration::zero() ||
    config_.cleanup_wait_timeout <= SteadyDuration::zero())
  {
    throw std::invalid_argument("complete frozen ROS sources, planner identity, transport, and waits are required");
  }
  if (config_.required_source_revision.empty()) {
    config_.required_source_revision = config_.initial_bundle.source_identity.source_revision;
  }
  if (config_.max_candidates == 0U) {
    config_.max_candidates = config_.initial_bundle.candidate_count;
  }
  next_joint_snapshot_id_ = config_.initial_bundle.source_identity.joint_snapshot_id + 1U;
  next_candidate_pool_snapshot_id_ =
    config_.initial_bundle.source_identity.candidate_pool_snapshot_id + 1U;
  next_freeze_id_ = config_.initial_bundle.source_identity.freeze_id + 1U;
  PlannerActionExecutorCallbacks callbacks;
  callbacks.before_submit = [this](const PlannerQueryRequest & request, SteadyTimePoint callback_now) {
      std::lock_guard<std::mutex> lock(data_mutex_);
      if (!active_ || !active_->request || active_->request.get() != &request) {
        return PlannerActionSubmissionDecision{false, PlannerQueryStatus::INVALID_REQUEST,
          "ROS action command no longer matches the active frozen request"};
      }
      const auto observed = observe_full_currency_locked();
      record_currency_locked(RealRosCurrencyDiagnosticEvent::PRE_SUBMIT_CURRENCY, observed,
        convert_full_currency(observed, config_.lightweight_raw_cost_currency_enabled,
          config_.rolling_planner_matrix_enabled,
          config_.full_plancost_rolling_decision_enabled).decision);
      {
        std::lock_guard<std::mutex> exchange_lock(active_->exchange->mutex);
        active_->exchange->at_submit = observed;
      }
      if (config_.full_plancost_independent_enabled) {
        const bool structural_invalid = observed.source_missing || observed.candidate_changed ||
          observed.epoch_changed || observed.frame_incompatible || observed.geometry_incompatible ||
          observed.endpoints_changed || observed.explorer_params_changed ||
          observed.local_params_changed || observed.planner_config_changed ||
          observed.fence_changed || observed.status == FullCurrencyStatus::INDETERMINATE;
        if (structural_invalid) {
          return PlannerActionSubmissionDecision{false, PlannerQueryStatus::STALE,
            "V6_ROLLING_VALIDITY_STRUCTURAL_INVALID"};
        }
      } else if (observed.status != FullCurrencyStatus::CURRENT &&
        !(config_.lightweight_raw_cost_currency_enabled && lightweight_raw_only_eligible(observed)) &&
        !(config_.rolling_planner_matrix_enabled && rolling_planner_matrix_eligible(observed)) &&
        !(config_.full_plancost_rolling_decision_enabled &&
        full_plancost_rolling_content_eligible(observed))) {
        return PlannerActionSubmissionDecision{false, PlannerQueryStatus::STALE,
          "full currency is not CURRENT before planner submission"};
      }
      const auto effective_now = config_.clock_now ? config_.clock_now() : callback_now;
      if (config_.decision_deadline && effective_now >= *config_.decision_deadline) {
        return PlannerActionSubmissionDecision{false, PlannerQueryStatus::TIMEOUT,
          "DECISION_DEADLINE_EXPIRED_BEFORE_SUBMIT"};
      }
      if (config_.executor_config.submission_counter) {
        auto current = config_.executor_config.submission_counter->load();
        while (current < config_.executor_config.submission_limit) {
          if (config_.executor_config.submission_counter->compare_exchange_weak(
              current, current + 1U))
          {
            break;
          }
        }
        if (current >= config_.executor_config.submission_limit) {
          return PlannerActionSubmissionDecision{false, PlannerQueryStatus::INVALID_REQUEST,
            "EPISODE_QUERY_BUDGET_EXHAUSTED", true};
        }
      }
      return PlannerActionSubmissionDecision{};
    };
  callbacks.event = [this](const PlannerActionExecutorEvent & event) {
      handle_executor_event(event);
    };
  executor_ = std::make_shared<PlannerActionExecutor>(
    config_.executor_config, config_.transport, std::move(callbacks));
}

RealRosDecisionOracle::~RealRosDecisionOracle()
{
  ros_shutdown();
}

SteadyTimePoint RealRosDecisionOracle::now() const
{
  return config_.clock_now ? config_.clock_now() : std::chrono::steady_clock::now();
}

std::optional<SteadyTimePoint> RealRosDecisionOracle::decision_deadline() const
{
  return config_.decision_deadline;
}

std::optional<DecisionFreezeInput> RealRosDecisionOracle::acquire_initial_freeze()
{
  if (config_.before_initial_freeze) {
    config_.before_initial_freeze();
  }
  std::lock_guard<std::mutex> lock(data_mutex_);
  const auto observed = observe_full_currency_locked();
  const auto converted = convert_full_currency(observed, config_.lightweight_raw_cost_currency_enabled,
    config_.rolling_planner_matrix_enabled,
    config_.full_plancost_rolling_decision_enabled).decision;
  record_currency_locked(RealRosCurrencyDiagnosticEvent::INITIAL_FREEZE_CURRENCY, observed, converted);
  if (!currency_diagnostics_.empty()) {
    auto & diagnostic = currency_diagnostics_.back();
    diagnostic.fresh_input_reentry_eligible = fresh_input_reentry_eligible(observed);
  }
  if (initial_freeze_consumed_ ||
    (!config_.baseline_fallback && observed.status != FullCurrencyStatus::CURRENT &&
      !(config_.lightweight_raw_cost_currency_enabled && lightweight_raw_only_eligible(observed)) &&
      !(config_.rolling_planner_matrix_enabled && rolling_planner_matrix_eligible(observed)) &&
      !(config_.full_plancost_rolling_decision_enabled &&
      full_plancost_rolling_content_eligible(observed))) ||
    (config_.baseline_fallback && !baseline_currency_eligible(observed))) {
    if (initial_freeze_consumed_) {
      initial_freeze_failure_ = {InitialFreezeFailureKind::UNKNOWN_FAILURE,
        "UNKNOWN_FAILURE:INITIAL_FREEZE_ALREADY_CONSUMED"};
    } else if (!config_.baseline_fallback && fresh_input_reentry_eligible(observed)) {
      const bool raw_cost_only = observed.raw_cost_changed && !observed.occupancy_changed &&
        !observed.geometry_incompatible;
      initial_freeze_failure_ = {raw_cost_only ? InitialFreezeFailureKind::RECOVERABLE_RAW_COST_CHANGE :
        InitialFreezeFailureKind::RECOVERABLE_FORMAL_MAP_CHANGE,
        raw_cost_only ? "RECOVERABLE_RAW_COST_CHANGE" :
        "INPUT_REFRESH_REQUIRED:FORMAL_MAP_OR_COST_CHANGE"};
    } else {
      initial_freeze_failure_ = {InitialFreezeFailureKind::NONRECOVERABLE_CURRENCY_INVALIDATION,
        "NONRECOVERABLE_CURRENCY_INVALIDATION"};
    }
    if (!currency_diagnostics_.empty()) {
      auto & diagnostic = currency_diagnostics_.back();
      if (initial_freeze_consumed_) {
        diagnostic.recovery_classification = "OTHER_FAILURE";
      } else if (observed.status == FullCurrencyStatus::INDETERMINATE) {
        diagnostic.recovery_classification = "INDETERMINATE";
      } else if (initial_freeze_failure_.kind == InitialFreezeFailureKind::RECOVERABLE_RAW_COST_CHANGE ||
        initial_freeze_failure_.kind == InitialFreezeFailureKind::RECOVERABLE_FORMAL_MAP_CHANGE) {
        diagnostic.recovery_classification = "INPUT_REFRESH";
      } else {
        diagnostic.recovery_classification = "NONREFRESH_FAILURE";
      }
      switch (initial_freeze_failure_.kind) {
        case InitialFreezeFailureKind::RECOVERABLE_RAW_COST_CHANGE:
          diagnostic.initial_freeze_failure_kind = "RECOVERABLE_RAW_COST_CHANGE"; break;
        case InitialFreezeFailureKind::RECOVERABLE_FORMAL_MAP_CHANGE:
          diagnostic.initial_freeze_failure_kind = "RECOVERABLE_FORMAL_MAP_CHANGE"; break;
        case InitialFreezeFailureKind::NONRECOVERABLE_CURRENCY_INVALIDATION:
          diagnostic.initial_freeze_failure_kind = "NONRECOVERABLE_CURRENCY_INVALIDATION"; break;
        case InitialFreezeFailureKind::PREPARATION_TIMEOUT:
          diagnostic.initial_freeze_failure_kind = "PREPARATION_TIMEOUT"; break;
        default: diagnostic.initial_freeze_failure_kind = "UNKNOWN_FAILURE"; break;
      }
    }
    return std::nullopt;
  }
  if (!currency_diagnostics_.empty()) {
    currency_diagnostics_.back().recovery_classification = config_.baseline_fallback ?
      "BASELINE_ADMITTED" : "NOT_REQUIRED";
  }
  initial_freeze_failure_ = {};
  initial_freeze_consumed_ = true;
  return DecisionFreezeInput{config_.initial_bundle.source_identity,
    *config_.initial_bundle.joint_snapshot->candidate_pool()};
}

InitialFreezeFailure RealRosDecisionOracle::initial_freeze_failure() const
{
  std::lock_guard<std::mutex> lock(data_mutex_);
  return initial_freeze_failure_;
}

RefreezeAcquireResult RealRosDecisionOracle::acquire_refreeze(
  const FrozenSourceIdentity & invalidated_identity, SteadyTimePoint cycle_deadline)
{
  if (now() >= cycle_deadline) {
    return {RefreezeAcquireStatus::DEADLINE_EXPIRED, std::nullopt,
      "cycle deadline already expired before refreeze acquisition"};
  }
  std::shared_ptr<const AdaptedFrontierBatch> batch;
  std::shared_ptr<const MapSnapshot> map_snapshot;
  std::uint64_t joint_snapshot_id{};
  std::uint64_t pool_snapshot_id{};
  std::uint64_t freeze_id{};
  RosFrozenDecisionBundle active;
  bool saw_new_formal_batch = false;
  bool attempted_input = false;
  std::uint64_t attempted_generation = 0U;
  while (now() < cycle_deadline) {
    std::int64_t simulation_time_ns{};
    {
      std::unique_lock<std::mutex> lock(data_mutex_);
      if (!same_frozen_source_identity(invalidated_identity, active_bundle_.source_identity)) {
        return {RefreezeAcquireStatus::INVALID_JOINT_SNAPSHOT, std::nullopt,
          "invalidated identity is not the active frozen bundle"};
      }
      const auto generation = refreeze_input_generation_;
      const auto wait_ready = [this, &invalidated_identity, attempted_input,
          attempted_generation, generation] {
          const auto latest = config_.candidates->latest();
          const bool new_batch = latest &&
            (latest->metadata.session_id != invalidated_identity.candidate_session_id ||
            (latest->metadata.session_id == invalidated_identity.candidate_session_id &&
            latest->metadata.batch_id > invalidated_identity.candidate_batch_id));
          if (attempted_input) {
            return refreeze_stop_requested_ || refreeze_input_generation_ != attempted_generation;
          }
          return refreeze_stop_requested_ || refreeze_input_generation_ != generation ||
                 (new_batch && latest_simulation_time_ns_.has_value());
        };
      if ((attempted_input && refreeze_input_generation_ == attempted_generation) ||
        (!attempted_input && !wait_ready())) {
        refreeze_ready_.wait_until(lock, cycle_deadline, wait_ready);
      }
      if (refreeze_stop_requested_) {
        return {RefreezeAcquireStatus::STOPPED, std::nullopt,
          "ROS oracle stopped while waiting for refreeze input"};
      }
      const bool rejected_new_batch =
        !last_rejected_candidate_session_id_.empty() &&
        (last_rejected_candidate_session_id_ != invalidated_identity.candidate_session_id ||
        last_rejected_candidate_batch_id_ > invalidated_identity.candidate_batch_id);
      if (rejected_new_batch) {
        return {RefreezeAcquireStatus::INVALID_JOINT_SNAPSHOT, std::nullopt,
          last_candidate_rejection_reason_.empty() ?
          "new formal candidate batch was rejected" : last_candidate_rejection_reason_};
      }
      const auto latest = config_.candidates->latest();
      if (!latest ||
        (latest->metadata.session_id == invalidated_identity.candidate_session_id &&
        latest->metadata.batch_id <= invalidated_identity.candidate_batch_id))
      {
        continue;
      }
      if (!latest_simulation_time_ns_) {continue;}
      batch = latest;
      saw_new_formal_batch = true;
      attempted_input = true;
      attempted_generation = refreeze_input_generation_;
      simulation_time_ns = *latest_simulation_time_ns_;
      active = active_bundle_;
      joint_snapshot_id = next_joint_snapshot_id_++;
      pool_snapshot_id = next_candidate_pool_snapshot_id_++;
      // Reserve the identity only for a successfully built/published bundle.
      // Failed capture/build attempts must not consume externally visible
      // freeze IDs or create artificial gaps in the refreeze trace.
      freeze_id = next_freeze_id_;
    }

    std::uint64_t attempt_number{};
    {
      std::lock_guard<std::mutex> lock(data_mutex_);
      attempt_number = ++refreeze_build_attempts_;
    }
    if (config_.refreeze_attempt_observer) {
      config_.refreeze_attempt_observer(attempt_number);
    }
    const auto captured = config_.maps->capture(simulation_time_ns);
    if (!captured.snapshot) {
      continue;
    }
    map_snapshot = captured.snapshot;
    JointSnapshotBuildRequest request;
    request.joint_snapshot_id = joint_snapshot_id;
    request.candidate_pool_snapshot_id = pool_snapshot_id;
    request.maps = map_snapshot;
    request.batch = batch;
    request.required_source_revision = config_.required_source_revision;
    request.max_candidates = config_.max_candidates;
    request.unified_cost = active.joint_snapshot->unified_cost();
    request.local_parameter_version = config_.current_local_parameter_version;
    request.risk_configuration = active.joint_snapshot->risk_configuration();
    request.map_evidence.claimed_status = SourceAssociationStatus::NOT_VERIFIED;
    request.max_candidate_map_time_delta_ns = config_.max_candidate_map_time_delta_ns;
    FastCorridorWorkspace workspace;
    const auto joint = build_joint_decision_snapshot(request, workspace);
    if (!joint.snapshot) {
      return {RefreezeAcquireStatus::INVALID_JOINT_SNAPSHOT, std::nullopt, joint.reason};
    }
    if (joint.snapshot->candidate_pool()->candidates().size() < active.effective_horizon) {
      return {RefreezeAcquireStatus::INSUFFICIENT_CANDIDATES, std::nullopt,
        "new formal batch cannot preserve the effective exact-K horizon"};
    }
    const auto built = build_ros_frozen_decision_bundle({joint.snapshot,
      active.source_identity.run_id, active.source_identity.decision_id, freeze_id,
      active.effective_horizon, active.planner_configuration, now()});
    if (!built.bundle) {
      return {RefreezeAcquireStatus::INVALID_JOINT_SNAPSHOT, std::nullopt, built.reason};
    }
    const auto observed = observe_ros_decision_currency(*built.bundle, *config_.maps,
      *config_.candidates, config_.current_local_parameter_version, config_.current_planner);
    if (observed.full.status != FullCurrencyStatus::CURRENT) {
      continue;
    }
    {
      std::lock_guard<std::mutex> lock(data_mutex_);
      if (refreeze_stop_requested_) {
        return {RefreezeAcquireStatus::STOPPED, std::nullopt,
          "ROS oracle stopped before pending refreeze publication"};
      }
      if (now() >= cycle_deadline) {break;}
      if (!same_frozen_source_identity(invalidated_identity, active_bundle_.source_identity)) {
        return {RefreezeAcquireStatus::INVALID_JOINT_SNAPSHOT, std::nullopt,
          "active frozen identity changed during refreeze construction"};
      }
      pending_bundle_ = *built.bundle;
      ++next_freeze_id_;
      return {RefreezeAcquireStatus::ACQUIRED,
        DecisionFreezeInput{pending_bundle_->source_identity,
          *pending_bundle_->joint_snapshot->candidate_pool()},
        "new formal batch and CURRENT joint snapshot acquired"};
    }
  }
  return {saw_new_formal_batch ? RefreezeAcquireStatus::DEADLINE_EXPIRED :
    RefreezeAcquireStatus::NO_NEW_FORMAL_BATCH, std::nullopt,
    saw_new_formal_batch ? "cycle deadline expired while building a legal refreeze" :
    "no new formal candidate batch arrived before the cycle deadline"};
}

RefreezeActivationResult RealRosDecisionOracle::activate_refreeze(
  const FrozenSourceIdentity & accepted_identity, SteadyTimePoint cycle_deadline)
{
  {
    std::lock_guard<std::mutex> command_lock(command_mutex_);
    if (shutdown_ || stop_requested_) {
      return {RefreezeActivationStatus::STOPPED,
        "ROS oracle stopped before pending refreeze activation"};
    }
    if (cleanup_unconfirmed_gate_ || action_inflight_ || !commands_.empty()) {
      return {RefreezeActivationStatus::ACTION_NOT_CLEAN,
        "query command or Action cleanup remains active"};
    }
  }
  std::lock_guard<std::mutex> lock(data_mutex_);
  if (now() >= cycle_deadline) {
    return {RefreezeActivationStatus::DEADLINE_EXPIRED,
      "cycle deadline expired before pending refreeze activation"};
  }
  if (!pending_bundle_) {
    return {RefreezeActivationStatus::NO_PENDING_FREEZE, "no pending frozen bundle"};
  }
  if (!same_frozen_source_identity(pending_bundle_->source_identity, accepted_identity)) {
    return {RefreezeActivationStatus::IDENTITY_MISMATCH,
      "accepted decision identity does not match pending frozen bundle"};
  }
  const auto observed = observe_full_currency_for_locked(*pending_bundle_);
  if (observed.status != FullCurrencyStatus::CURRENT) {
    return {RefreezeActivationStatus::NOT_CURRENT,
      "pending frozen bundle is no longer CURRENT"};
  }
  active_bundle_ = *pending_bundle_;
  pending_bundle_.reset();
  return {RefreezeActivationStatus::ACTIVATED, "pending frozen bundle activated"};
}

OracleCurrencyObservation RealRosDecisionOracle::observe_currency(
  const FrozenSourceIdentity & identity, SteadyTimePoint)
{
  const auto observation_index = ++decision_currency_observation_count_;
  if (config_.before_currency_observation) {
    config_.before_currency_observation(observation_index);
  }
  std::lock_guard<std::mutex> lock(data_mutex_);
  if (!same_frozen_source_identity(identity, active_bundle_.source_identity)) {
    OracleCurrencyObservation mismatch;
    mismatch.source_missing = true;
    record_currency_locked(RealRosCurrencyDiagnosticEvent::CURRENCY_IDENTITY_MISMATCH, std::nullopt, mismatch);
    return mismatch;
  }
  const auto full = observe_full_currency_locked();
  const auto bridge = convert_full_currency(full, config_.lightweight_raw_cost_currency_enabled,
    config_.rolling_planner_matrix_enabled,
    config_.full_plancost_rolling_decision_enabled);
  record_currency_locked(RealRosCurrencyDiagnosticEvent::DECISION_CURRENCY_OBSERVATION,
    full, bridge.decision);
  return bridge.decision;
}

void RealRosDecisionOracle::record_currency_locked(RealRosCurrencyDiagnosticEvent event,
  std::optional<FullCurrencyObservation> full, const OracleCurrencyObservation & decision)
{
  if (config_.raw_costmap_pair_observer && full &&
    (decision.hard_invalid() || decision.rolling_matrix_eligible)) {
    RawCostmapPairObserverRequest request;
    const auto & identity = active_bundle_.source_identity;
    request.run_id = identity.run_id; request.session_id = identity.candidate_session_id;
    request.decision_id = identity.decision_id; request.batch_id = identity.candidate_batch_id;
    request.freeze_id = identity.freeze_id; request.map_epoch = full->after_epoch;
    request.frozen_content_version = identity.cost_content_version;
    request.current_content_version = full->after_cost_content;
    request.observation_stage = [&] {
        switch (event) {
          case RealRosCurrencyDiagnosticEvent::INITIAL_FREEZE_CURRENCY: return std::string("INITIAL_FREEZE");
          case RealRosCurrencyDiagnosticEvent::DECISION_CURRENCY_OBSERVATION: return std::string("DECISION");
          case RealRosCurrencyDiagnosticEvent::PRE_SUBMIT_CURRENCY: return std::string("PRE_SUBMIT");
          case RealRosCurrencyDiagnosticEvent::QUERY_RESULT_CURRENCY: return std::string("QUERY_RESULT");
          case RealRosCurrencyDiagnosticEvent::CURRENCY_IDENTITY_MISMATCH: return std::string("IDENTITY_MISMATCH");
        }
        return std::string("UNKNOWN");
      }();
    request.currency_status = full->status; request.raw_cost_changed = full->raw_cost_changed;
    request.occupancy_changed = full->occupancy_changed;
    request.geometry_incompatible = full->geometry_incompatible;
    request.freeze_steady_time = config_.initial_bundle.frozen_at;
    request.invalidation_steady_time = std::chrono::steady_clock::now();
    request.planner_query_count = diagnostics_.size();
    for (const auto & diagnostic : diagnostics_) {
      if (diagnostic.execution.submitted_at && diagnostic.execution.terminal_at) {
        request.planner_query_elapsed += *diagnostic.execution.terminal_at -
          *diagnostic.execution.submitted_at;
      }
    }
    request.frozen_cost = full->frozen_cost_record;
    request.current_cost = full->current_cost_record;
    if (!request.frozen_cost) {request.frozen_content_version = 0U;}
    config_.raw_costmap_pair_observer->enqueue(std::move(request));
  }
  auto make_record = [this, event, full, decision]() mutable {
      RealRosCurrencyDiagnostic item{
        next_currency_observation_++, event,
        std::chrono::steady_clock::now() - config_.initial_bundle.frozen_at,
        std::move(full), decision};
      const auto & identity = active_bundle_.source_identity;
      item.session_id = identity.candidate_session_id;
      item.batch_id = identity.candidate_batch_id;
      item.decision_id = identity.decision_id;
      item.freeze_id = identity.freeze_id;
      return item;
    };
  const bool first_hard_invalid = full && decision.hard_invalid() &&
    std::none_of(currency_diagnostics_.begin(), currency_diagnostics_.end(),
      [](const auto & item) {return item.full && item.decision.hard_invalid();});
  if (currency_diagnostics_.size() >= kCurrencyObservationMaxRecords) {
    currency_diagnostics_truncated_ = true; ++dropped_currency_observation_count_;
    if (!first_hard_invalid) {return;}
    const auto victim = std::find_if(currency_diagnostics_.begin(), currency_diagnostics_.end(),
      [](const auto & item) {return !(item.full && item.decision.hard_invalid());});
    if (victim == currency_diagnostics_.end()) {return;}
    *victim = make_record();
    return;
  }
  currency_diagnostics_.push_back(make_record());
}

bool RealRosDecisionOracle::currency_diagnostics_truncated() const
{ std::lock_guard<std::mutex> lock(data_mutex_); return currency_diagnostics_truncated_; }

std::uint64_t RealRosDecisionOracle::dropped_currency_observation_count() const
{ std::lock_guard<std::mutex> lock(data_mutex_); return dropped_currency_observation_count_; }

RawCostmapPairObserverStats RealRosDecisionOracle::raw_costmap_pair_observer_stats() const
{
  std::lock_guard<std::mutex> lock(data_mutex_);
  return config_.raw_costmap_pair_observer ? config_.raw_costmap_pair_observer->stats() :
    RawCostmapPairObserverStats{};
}

std::uint64_t RealRosDecisionOracle::refreeze_build_attempt_count() const
{ std::lock_guard<std::mutex> lock(data_mutex_); return refreeze_build_attempts_; }

std::vector<RealRosCurrencyDiagnostic> RealRosDecisionOracle::currency_diagnostics() const
{
  std::lock_guard<std::mutex> lock(data_mutex_);
  return currency_diagnostics_;
}

std::map<Edge, RiskEligibility> RealRosDecisionOracle::observe_risks(
  const FrozenSourceIdentity & identity, SteadyTimePoint at)
{
  std::lock_guard<std::mutex> lock(data_mutex_);
  if (!same_frozen_source_identity(identity, active_bundle_.source_identity)) {return {};}
  const auto currency = observe_full_currency_locked();
  return build_risk_eligibility(active_bundle_, currency, at, config_.risk_admission).eligible;
}

MotionHeadingObservation RealRosDecisionOracle::observe_motion_heading(
  const FrozenSourceIdentity &, SteadyTimePoint)
{
  if (config_.motion_heading_provider) {
    return config_.motion_heading_provider();
  }
  return {};
}

OracleQueryResponse RealRosDecisionOracle::submit_query(
  const Edge & edge, const FrozenSourceIdentity & identity, SteadyTimePoint at)
{
  auto exchange = std::make_shared<QueryExchange>();
  exchange->edge = edge;
  exchange->identity = identity;
  exchange->requested_at = at;
  bool rejected = false;
  bool clean_deadline_rejection = false;
  std::string rejection_reason;
  const auto enqueue_now = now();
  {
    std::lock_guard<std::mutex> lock(command_mutex_);
    if (shutdown_ || stop_requested_ || cleanup_unconfirmed_gate_) {
      rejected = true;
      clean_deadline_rejection = !cleanup_unconfirmed_gate_;
      rejection_reason = shutdown_ ? "ROS oracle is shut down" :
        (cleanup_unconfirmed_gate_ ? "unconfirmed Action cleanup blocks query dispatch" :
        "ROS oracle stop requested before query dispatch");
    } else if (config_.decision_deadline &&
      (at >= *config_.decision_deadline || enqueue_now >= *config_.decision_deadline)) {
      rejected = true;
      clean_deadline_rejection = true;
      rejection_reason = "DECISION_DEADLINE_EXPIRED_BEFORE_QUEUE";
    } else {
      commands_.push_back(exchange);
    }
  }
  if (rejected) {
    std::lock_guard<std::mutex> lock(exchange->mutex);
    exchange->cancelled = true;
    exchange->clean_deadline_or_stop_rejection = clean_deadline_rejection;
    exchange->delivered = true;
    exchange->reason = rejection_reason;
  }

  std::unique_lock<std::mutex> lock(exchange->mutex);
  auto query_wait_until = std::chrono::steady_clock::now() + config_.query_wait_timeout;
  if (!config_.clock_now && config_.decision_deadline && *config_.decision_deadline < query_wait_until) {
    query_wait_until = *config_.decision_deadline;
  }
  if (!exchange->ready.wait_until(lock, query_wait_until,
      [&exchange] {return exchange->delivered;}))
  {
    exchange->stop_requested = true;
    exchange->ready.wait_for(lock, config_.cleanup_wait_timeout,
      [&exchange] {return exchange->delivered;});
  }
  if (!exchange->delivered) {
    exchange->cancelled = true;
    OracleQueryResponse timed_out;
    timed_out.source_identity = identity;
    timed_out.query_submitted = exchange->submission_attempt;
    timed_out.state = exchange->submission_attempt ? OracleQueryState::SUBMITTED :
      OracleQueryState::NOT_SUBMITTED;
    timed_out.cleanup = OracleCleanupStatus::UNCONFIRMED;
    timed_out.submitted_at = exchange->submitted_at.value_or(at);
    timed_out.reason = "decision worker timed out while ROS cleanup was pending";
    return timed_out;
  }
  lock.unlock();
  return make_response(exchange, now());
}

bool RealRosDecisionOracle::confirm_cleanup(SteadyTimePoint deadline)
{
  std::unique_lock<std::mutex> lock(command_mutex_);
  const auto settled = [this] {
      return cleanup_unconfirmed_gate_ || shutdown_ ||
             (commands_.empty() && !action_inflight_ && !active_);
    };
  idle_cv_.wait_until(lock, deadline, settled);
  if (cleanup_unconfirmed_gate_) {return false;}
  if (executor_ && executor_->cleanup() == CleanupStatus::UNCONFIRMED) {return false;}
  return commands_.empty() && !action_inflight_ && !active_;
}

std::size_t RealRosDecisionOracle::episode_submitted_queries() const
{
  return config_.executor_config.submission_counter ?
    config_.executor_config.submission_counter->load() : 0U;
}

std::size_t RealRosDecisionOracle::episode_query_limit() const
{
  return config_.executor_config.submission_counter ?
    config_.executor_config.submission_limit : 0U;
}

bool RealRosDecisionOracle::stop_requested() const
{
  std::lock_guard<std::mutex> lock(command_mutex_);
  return stop_requested_ || shutdown_;
}

void RealRosDecisionOracle::ros_tick(SteadyTimePoint now_value)
{
  assert_ros_context();
  if (!active_) {start_next_command_ros(now_value);}
  if (!active_) {return;}
  bool stopping = false;
  {
    std::lock_guard<std::mutex> command_lock(command_mutex_);
    stopping = stop_requested_;
  }
  bool stop_active = stopping || (config_.decision_deadline && now_value >= *config_.decision_deadline);
  if (!stop_active) {
    std::lock_guard<std::mutex> lock(active_->exchange->mutex);
    stop_active = active_->exchange->stop_requested;
  }
  if (stop_active) {executor_->request_stop(now_value);}
  executor_->tick(now_value);
  deliver_completed_ros();
}

void RealRosDecisionOracle::ros_request_stop()
{
  assert_ros_context();
  std::deque<std::shared_ptr<QueryExchange>> pending;
  {
    std::lock_guard<std::mutex> lock(command_mutex_);
    stop_requested_ = true;
    pending.swap(commands_);
  }
  {
    std::lock_guard<std::mutex> lock(data_mutex_);
    refreeze_stop_requested_ = true;
    ++data_generation_;
  }
  refreeze_ready_.notify_all();
  for (const auto & exchange : pending) {
    {
      std::lock_guard<std::mutex> lock(exchange->mutex);
      if (exchange->delivered) {continue;}
      exchange->cancelled = true;
      exchange->clean_deadline_or_stop_rejection = true;
      exchange->delivered = true;
      exchange->reason = "ROS oracle stop requested before query dispatch";
    }
    exchange->ready.notify_all();
  }
}

void RealRosDecisionOracle::ros_shutdown()
{
  std::deque<std::shared_ptr<QueryExchange>> pending;
  {
    std::lock_guard<std::mutex> lock(command_mutex_);
    shutdown_ = true;
    pending.swap(commands_);
  }
  {
    std::lock_guard<std::mutex> lock(data_mutex_);
    refreeze_stop_requested_ = true;
    ++data_generation_;
  }
  refreeze_ready_.notify_all();
  for (const auto & exchange : pending) {
    {
      std::lock_guard<std::mutex> exchange_lock(exchange->mutex);
      exchange->cancelled = true;
      exchange->clean_deadline_or_stop_rejection = true;
      exchange->delivered = true;
      exchange->reason = "ROS oracle shut down before query dispatch";
    }
    exchange->ready.notify_all();
  }
  if (active_) {
    std::lock_guard<std::mutex> exchange_lock(active_->exchange->mutex);
    active_->exchange->stop_requested = true;
  }
  idle_cv_.notify_all();
}

void RealRosDecisionOracle::ros_observe_simulation_time(std::int64_t simulation_time_ns)
{
  assert_ros_context();
  std::lock_guard<std::mutex> lock(data_mutex_);
  config_.maps->observe_simulation_time(simulation_time_ns);
  latest_simulation_time_ns_ = simulation_time_ns;
  ++data_generation_;
  refreeze_ready_.notify_all();
}

void RealRosDecisionOracle::ros_notify_time_reset()
{
  assert_ros_context();
  std::lock_guard<std::mutex> lock(data_mutex_);
  // The map store clears its current streams and fences the old epoch.  Any
  // held freeze will therefore fail currency rather than reusing evidence
  // captured before a simulated-clock rollback.
  config_.maps->notify_time_reset();
  latest_simulation_time_ns_.reset();
  ++data_generation_;
  ++refreeze_input_generation_;
  refreeze_ready_.notify_all();
}

bool RealRosDecisionOracle::ros_idle() const
{
  std::lock_guard<std::mutex> lock(command_mutex_);
  return commands_.empty() && !action_inflight_ && !active_ && !executor_->has_active_query();
}

std::vector<RealRosQueryDiagnostic> RealRosDecisionOracle::query_diagnostics() const
{
  std::lock_guard<std::mutex> lock(diagnostic_mutex_);
  return diagnostics_;
}

void RealRosDecisionOracle::ros_receive_occupancy(
  const nav_msgs::msg::OccupancyGrid & message, std::int64_t receive_time_ns,
  SteadyTimePoint received_at)
{
  assert_ros_context();
  std::lock_guard<std::mutex> lock(data_mutex_);
  config_.maps->receive_occupancy(message, receive_time_ns, received_at);
  latest_simulation_time_ns_ = receive_time_ns;
  ++data_generation_;
  ++refreeze_input_generation_;
  refreeze_ready_.notify_all();
}

void RealRosDecisionOracle::ros_receive_cost(
  const nav2_msgs::msg::Costmap & message, std::int64_t receive_time_ns,
  SteadyTimePoint received_at)
{
  assert_ros_context();
  std::lock_guard<std::mutex> lock(data_mutex_);
  config_.maps->receive_cost(message, receive_time_ns, received_at);
  latest_simulation_time_ns_ = receive_time_ns;
  ++data_generation_;
  ++refreeze_input_generation_;
  refreeze_ready_.notify_all();
}

void RealRosDecisionOracle::ros_receive_candidates(
  const frontier_exploration_ros2::msg::TagCh2FrontierBatch & message)
{
  assert_ros_context();
  std::lock_guard<std::mutex> lock(data_mutex_);
  const auto adapted = config_.candidates->receive(message);
  if (!adapted.batch) {
    last_candidate_rejection_reason_ = adapted.reason;
    last_rejected_candidate_session_id_ = message.session_id;
    last_rejected_candidate_batch_id_ = message.batch_id;
  } else {
    last_rejected_candidate_session_id_.clear();
    last_rejected_candidate_batch_id_ = 0U;
    last_candidate_rejection_reason_.clear();
  }
  ++data_generation_;
  ++refreeze_input_generation_;
  refreeze_ready_.notify_all();
}

FullCurrencyObservation RealRosDecisionOracle::observe_full_currency_locked() const
{
  return observe_full_currency_for_locked(active_bundle_);
}

FullCurrencyObservation RealRosDecisionOracle::observe_full_currency_for_locked(
  const RosFrozenDecisionBundle & bundle) const
{
  if (!bundle.joint_snapshot) {
    FullCurrencyObservation missing;
    missing.status = FullCurrencyStatus::INDETERMINATE;
    missing.source_missing = true;
    missing.reasons.emplace_back("missing_frozen_joint_snapshot");
    return missing;
  }
  return observe_full_currency(*bundle.joint_snapshot, *config_.maps,
    *config_.candidates, config_.current_local_parameter_version,
    bundle.planner_configuration, config_.current_planner);
}

RosCurrencyBridgeResult RealRosDecisionOracle::observe_bridge_currency_locked() const
{
  return convert_full_currency(observe_full_currency_locked(), config_.lightweight_raw_cost_currency_enabled,
    config_.rolling_planner_matrix_enabled,
    config_.full_plancost_rolling_decision_enabled);
}

FrozenDecisionIdentity RealRosDecisionOracle::identity_for_request_locked(
  const PlannerQueryRequest & request) const
{
  FrozenDecisionIdentity identity;
  const auto & source = active_bundle_.source_identity;
  identity.run_id = source.run_id;
  identity.decision_id = source.decision_id;
  identity.freeze_id = source.freeze_id;
  identity.joint_snapshot_id = request.identity.joint_snapshot_id;
  identity.candidate_pool_snapshot_id = request.identity.candidate_pool_snapshot_id;
  identity.map_snapshot_id = request.identity.map_snapshot_id;
  identity.map_epoch = request.identity.map_epoch;
  identity.occupancy_content_version = request.identity.occupancy_content_version;
  identity.cost_content_version = request.identity.cost_content_version;
  identity.candidate_session_id = request.identity.candidate_session_id;
  identity.candidate_batch_id = request.identity.candidate_batch_id;
  identity.source_revision = request.identity.source_revision;
  identity.explorer_parameter_fingerprint = request.identity.parameter_fingerprint;
  identity.local_parameter_version = request.identity.local_parameter_version;
  identity.source_node_id = request.identity.source_node_id;
  identity.target_node_id = request.identity.target_node_id;
  identity.start = request.start.position;
  identity.goal = request.goal.position;
  identity.frame_id = request.start.frame_id;
  identity.planner = active_bundle_.planner_configuration;
  return identity;
}

void RealRosDecisionOracle::handle_executor_event(const PlannerActionExecutorEvent & event)
{
  if (!active_ || event.query_id != active_->query_id) {return;}
  const auto exchange = active_->exchange;
  if (event.type == PlannerActionExecutorEventType::SUBMISSION_ATTEMPT) {
    std::lock_guard<std::mutex> lock(exchange->mutex);
    exchange->submission_attempt = true;
    exchange->submitted_at = event.submitted_at;
    return;
  }
  if (!event.completion) {return;}
  if (event.completion->cleanup == CleanupStatus::UNCONFIRMED) {
    {
      std::lock_guard<std::mutex> command_lock(command_mutex_);
      cleanup_unconfirmed_gate_ = true;
    }
    idle_cv_.notify_all();
  }
  FullCurrencyObservation complete;
  {
    std::lock_guard<std::mutex> lock(data_mutex_);
    complete = observe_full_currency_locked();
  }
  std::lock_guard<std::mutex> lock(exchange->mutex);
  exchange->completion = *event.completion;
  exchange->at_complete = std::move(complete);
  if (event.completion->submitted_at) {exchange->submitted_at = event.completion->submitted_at;}
  exchange->submission_attempt = event.completion->goal_sent;
}

void RealRosDecisionOracle::start_next_command_ros(SteadyTimePoint now_value)
{
  std::shared_ptr<QueryExchange> exchange;
  RosFrozenDecisionBundle bundle;
  {
    std::lock_guard<std::mutex> lock(command_mutex_);
    if (commands_.empty() || shutdown_ || stop_requested_ || cleanup_unconfirmed_gate_) {return;}
    exchange = commands_.front();
    commands_.pop_front();
    action_inflight_ = true;
  }
  {
    std::lock_guard<std::mutex> lock(data_mutex_);
    bundle = active_bundle_;
  }
  {
    std::lock_guard<std::mutex> lock(exchange->mutex);
    if (exchange->cancelled) {
      exchange->delivered = true;
      exchange->clean_deadline_or_stop_rejection = true;
      exchange->reason = "decision worker cancelled query before ROS dispatch";
      exchange->ready.notify_all();
      std::lock_guard<std::mutex> command_lock(command_mutex_);
      action_inflight_ = false;
      idle_cv_.notify_all();
      return;
    }
  }
  if (config_.decision_deadline && now_value >= *config_.decision_deadline) {
    std::lock_guard<std::mutex> lock(exchange->mutex);
    exchange->cancelled = true;
    exchange->clean_deadline_or_stop_rejection = true;
    exchange->delivered = true;
    exchange->reason = "DECISION_DEADLINE_EXPIRED_BEFORE_START";
    exchange->ready.notify_all();
    std::lock_guard<std::mutex> command_lock(command_mutex_);
    action_inflight_ = false;
    idle_cv_.notify_all();
    return;
  }
  if (!same_frozen_source_identity(exchange->identity, bundle.source_identity)) {
    std::lock_guard<std::mutex> lock(exchange->mutex);
    exchange->delivered = true;
    exchange->reason = "query identity does not match the held frozen decision bundle";
    exchange->ready.notify_all();
    std::lock_guard<std::mutex> command_lock(command_mutex_);
    action_inflight_ = false;
    idle_cv_.notify_all();
    return;
  }
  const auto built = build_frozen_planner_query(
    bundle, exchange->identity, exchange->edge);
  if (!built.request || built.request->action_name != config_.transport_action_name) {
    std::lock_guard<std::mutex> lock(exchange->mutex);
    exchange->delivered = true;
    exchange->reason = built.request ? "frozen action endpoint differs from transport endpoint" : built.reason;
    exchange->ready.notify_all();
    std::lock_guard<std::mutex> command_lock(command_mutex_);
    action_inflight_ = false;
    idle_cv_.notify_all();
    return;
  }
  active_ = std::make_shared<ActiveQuery>();
  active_->query_id = next_query_id_++;
  active_->exchange = exchange;
  active_->request = std::make_shared<const PlannerQueryRequest>(*built.request);
  const auto started = executor_->start(active_->query_id, active_->request, now_value);
  if (!started.accepted) {
    std::lock_guard<std::mutex> lock(exchange->mutex);
    exchange->delivered = true;
    exchange->reason = started.reason;
    active_.reset();
    exchange->ready.notify_all();
    std::lock_guard<std::mutex> command_lock(command_mutex_);
    action_inflight_ = false;
    idle_cv_.notify_all();
    return;
  }
  executor_->tick(now_value);
  deliver_completed_ros();
}

void RealRosDecisionOracle::deliver_completed_ros()
{
  if (!active_) {return;}
  const auto exchange = active_->exchange;
  bool complete = false;
  {
    std::lock_guard<std::mutex> lock(exchange->mutex);
    complete = exchange->completion.has_value();
  }
  if (!complete) {return;}
  if (config_.before_result_delivery) {config_.before_result_delivery();}
  {
    std::lock_guard<std::mutex> lock(exchange->mutex);
    exchange->delivered = true;
    if (exchange->completion) {exchange->reason = exchange->completion->reason;}
  }
  exchange->ready.notify_all();
  {
    std::lock_guard<std::mutex> command_lock(command_mutex_);
    active_.reset();
    action_inflight_ = false;
    idle_cv_.notify_all();
  }
}

OracleQueryResponse RealRosDecisionOracle::make_response(
  const std::shared_ptr<QueryExchange> & exchange, SteadyTimePoint used_at)
{
  OracleQueryResponse response;
  response.source_identity = exchange->identity;
  std::optional<PlannerActionExecutionResult> completion;
  std::optional<FullCurrencyObservation> at_submit;
  std::optional<FullCurrencyObservation> at_complete;
  bool clean_pre_dispatch_rejection = false;
  {
    std::lock_guard<std::mutex> lock(exchange->mutex);
    completion = exchange->completion;
    at_submit = exchange->at_submit;
    at_complete = exchange->at_complete;
    response.query_submitted = exchange->submission_attempt;
    response.submitted_at = exchange->submitted_at.value_or(exchange->requested_at);
    response.reason = exchange->reason;
    clean_pre_dispatch_rejection = !completion && exchange->clean_deadline_or_stop_rejection;
  }
  if (!completion) {
    response.state = OracleQueryState::NOT_SUBMITTED;
    if (clean_pre_dispatch_rejection) {
      response.contract_valid = true;
      response.identity_verified = true;
      response.original_b3_status = OracleB3Status::TIMEOUT;
      response.failure_kind = OracleFailureKind::TIMEOUT;
    }
    return response;
  }
  response.query_id = completion->query_id;
  if (completion->request) {
    response.verified_edge = Edge{
      completion->request->identity.source_node_id,
      completion->request->identity.target_node_id};
    response.verified_session_id = completion->request->identity.candidate_session_id;
    response.verified_batch_id = completion->request->identity.candidate_batch_id;
    response.verified_frame_id = completion->request->start.frame_id;
    response.verified_epoch = completion->request->identity.map_epoch;
    response.verified_start = completion->request->start.position;
    response.verified_goal = completion->request->goal.position;
  }
  response.submission_uncertain =
    completion->submission == PlannerActionSubmission::SUBMISSION_UNCERTAIN;
  response.budget_exhausted = completion->budget_exhausted;
  response.cleanup = completion->cleanup == CleanupStatus::UNCONFIRMED ?
    OracleCleanupStatus::UNCONFIRMED : OracleCleanupStatus::CONFIRMED;
  response.query_finished = completion->action_terminal_confirmed;
  response.state = !response.query_submitted ? OracleQueryState::NOT_SUBMITTED :
    (response.query_finished ? OracleQueryState::COMPLETED : OracleQueryState::SUBMITTED);
  response.completed_at = completion->terminal_at.value_or(used_at);
  if (!response.query_submitted) {
    response.contract_valid = true;
    response.identity_verified =
      static_cast<bool>(completion->request) && !response.submission_uncertain;
    response.resource_exhausted = completion->budget_exhausted;
    response.original_b3_status = oracle_b3_status(completion->status);
    response.failure_kind = oracle_failure_kind(completion->status);
    // The executor can reject before a Goal is sent.  Preserve the exact
    // at-submit observation so the decision worker can classify raw-only
    // invalidation without fabricating a second observation.
    if (at_submit) {
      response.currency = convert_full_currency(*at_submit,
        config_.lightweight_raw_cost_currency_enabled,
        config_.rolling_planner_matrix_enabled,
        config_.full_plancost_rolling_decision_enabled).decision;
    }
    return response;
  }
  if (!completion->query_result || !at_submit || !at_complete) {
    response.contract_valid = true;
    response.original_b3_status = oracle_b3_status(completion->status);
    response.failure_kind = oracle_failure_kind(completion->status);
    std::lock_guard<std::mutex> diagnostic_lock(diagnostic_mutex_);
    RealRosQueryDiagnostic diagnostic{
      completion->query_id, *completion, at_submit, at_complete, std::nullopt, std::nullopt,
      SteadyDuration::zero()};
    diagnostic.source_identity = exchange->identity;
    diagnostic.edge = exchange->edge;
    diagnostics_.push_back(std::move(diagnostic));
    return response;
  }

  FullCurrencyObservation at_use;
  FrozenDecisionIdentity source;
  PlannerConfigurationIdentity response_planner;
  {
    std::lock_guard<std::mutex> lock(data_mutex_);
    at_use = observe_full_currency_locked();
    source = identity_for_request_locked(*completion->request);
    response_planner = active_bundle_.planner_configuration;
  }
  CurrencyGatedPlannerResult gated;
  if (config_.full_plancost_independent_enabled) {
    // Preserve the raw successful Planner result. V6 qualification is owned by
    // tag_ch2_full_plancost; this branch never promotes it to B3_CURRENT.
    gated.result = *completion->query_result;
    gated.diagnostic_refined_cost = completion->query_result->refined_cost;
    gated.current_refined_cost = completion->query_result->refined_cost;
    gated.refined = completion->query_result->status == PlannerQueryStatus::SUCCESS;
  } else {
    gated = gate_planner_result_by_currency(*completion->query_result,
      query_currency_status(*at_submit), query_currency_status(*at_complete),
      config_.rolling_planner_matrix_enabled);
  }
  response.original_b3_status = oracle_b3_status(gated.result.status);
  const auto observation = build_planner_observation(*completion->request, completion->execution,
    gated, response.submitted_at, response.completed_at, used_at, source,
    response_planner, *at_submit, *at_complete, at_use,
    completion->cleanup, completion->action_terminal_confirmed);
  const bool frame_consistent =
    completion->request->start.frame_id == completion->request->goal.frame_id &&
    (completion->execution.path_frame_id.empty() ||
      completion->execution.path_frame_id == completion->request->start.frame_id);
  response.identity_verified = observation.identity_compatible &&
    observation.query_identity_complete && frame_consistent;
  const bool valid_planner_status =
    completion->query_result->status != PlannerQueryStatus::INVALID_REQUEST &&
    completion->query_result->status != PlannerQueryStatus::INVALID_ENDPOINT;
  response.contract_valid = completion->query_result && valid_planner_status &&
    observation.query_identity_complete && frame_consistent;
  response.failure_kind = oracle_failure_kind(gated.result.status);
  if (gated.result.status == PlannerQueryStatus::NO_VALID_PATH &&
    observation.identity_compatible && observation.query_identity_complete &&
    observation.action_cleanup_confirmed && completion->action_terminal_confirmed &&
    completion->execution.status == PlannerExecutionStatus::NO_VALID_PATH &&
    completion->execution.planner_error_code == 208 &&
    completion->execution.raw_action_terminal == "ABORTED") {
    response.failure_kind = OracleFailureKind::TRUSTED_EXPLICIT_UNREACHABLE;
  }
  const auto admission_started = std::chrono::steady_clock::now();
  const auto admission = admit_cost(observation, config_.cost_admission);
  const auto admission_duration = std::chrono::steady_clock::now() - admission_started;
  response.admission_kind = admission_kind(admission.admission);
  response.admitted_cost = admission.online_usable_cost;
  response.physical_path_length_m = observation.path_length;
  if (response.verified_edge && response.verified_edge->source == 0U) {
    response.first_metre = path_prefix(completion->execution.path, 1.0);
  }
  response.currency = convert_full_currency(at_use, config_.lightweight_raw_cost_currency_enabled,
    config_.rolling_planner_matrix_enabled,
    config_.full_plancost_rolling_decision_enabled).decision;
  record_currency_locked(RealRosCurrencyDiagnosticEvent::QUERY_RESULT_CURRENCY,
    at_use, response.currency);
  {
    std::lock_guard<std::mutex> diagnostic_lock(diagnostic_mutex_);
    RealRosQueryDiagnostic diagnostic{
      completion->query_id, *completion, at_submit, at_complete, at_use, admission,
      admission_duration};
    diagnostic.source_identity = exchange->identity;
    diagnostic.edge = exchange->edge;
    diagnostics_.push_back(std::move(diagnostic));
  }
  return response;
}

void RealRosDecisionOracle::assert_ros_context()
{
  const auto current = std::this_thread::get_id();
  if (!ros_thread_id_) {
    ros_thread_id_ = current;
  } else if (*ros_thread_id_ != current) {
    throw std::logic_error("PlannerActionExecutor must be driven by one ROS execution context");
  }
}

}  // namespace tag_ch2::ros_adapter
