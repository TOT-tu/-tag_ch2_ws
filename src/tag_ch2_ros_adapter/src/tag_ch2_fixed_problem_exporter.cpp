#include "tag_ch2_ros_adapter/tag_ch2_fixed_problem_io.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_batch_sampling.hpp"
#include <ament_index_cpp/get_package_share_directory.hpp>
#include <rclcpp/rclcpp.hpp>
#include <std_srvs/srv/trigger.hpp>
#include <nlohmann/json.hpp>
#include <fstream>
#include <future>
#include <deque>
#include <set>
#include <cmath>
#include <iostream>

namespace tag_ch2::ros_adapter
{
class FixedProblemExporter : public rclcpp::Node
{
public:
  FixedProblemExporter() : Node("tag_ch2_fixed_problem_exporter")
  {
    const auto ns = [this](const char * name,double fallback) {
        const double s = declare_parameter(name,fallback);
        if (!std::isfinite(s) || s < 0 || s > 1e6) {throw std::invalid_argument(name);}
        return static_cast<std::int64_t>(s * 1e9);
      };
    const auto positive = [this](const char * name,std::int64_t fallback) {
        const auto value = declare_parameter<std::int64_t>(name,fallback);
        if (value <= 0) {throw std::invalid_argument(name);}return value;
      };
    revision_ = declare_parameter<std::string>("required_source_revision","");
    const auto occupancy = declare_parameter<std::string>("occupancy_topic","/map");
    const auto cost = declare_parameter<std::string>("raw_cost_topic","/global_costmap/costmap_raw");
    const auto candidate = declare_parameter<std::string>("candidate_topic","/explore/tag_ch2/frontier_batch");
    if (revision_.empty() || occupancy.empty() || cost.empty() || candidate.empty() || cost == "/global_costmap/costmap") {
      throw std::invalid_argument("formal revision and complete map topics required");
    }
    FreshnessPolicy freshness;
    freshness.max_occupancy_age_ns = ns("max_occupancy_age_s",5);
    freshness.max_cost_age_ns = ns("max_cost_age_s",5);
    freshness.max_timestamp_delta_ns = ns("max_map_time_delta_s",2);
    freshness.future_tolerance_ns = ns("future_tolerance_s",.25);
    maps_ = std::make_unique<MapSnapshotStore>(freshness);
    FrontierBatchAdapterConfig batch_config;batch_config.accepted_source_revisions = {revision_};
    candidates_ = std::make_unique<FrontierBatchStore>(batch_config);
    QueryConfigurationValues v;
#define C1_PARAM(field) v.field = declare_parameter(#field,v.field)
    C1_PARAM(distance_weight); C1_PARAM(sensor_range_m); C1_PARAM(gain_exponent);
    C1_PARAM(endpoint_policy); C1_PARAM(start_tolerance_m); C1_PARAM(goal_tolerance_m);
    C1_PARAM(cost_epsilon); C1_PARAM(corridor_half_width_m); C1_PARAM(occupied_threshold);
    C1_PARAM(risk_weight_occupied); C1_PARAM(risk_weight_unknown); C1_PARAM(risk_weight_navigation_cost);
#undef C1_PARAM
    v.max_candidates = positive("max_candidates",12);
    v.max_candidate_map_time_delta_ns = ns("max_candidate_map_time_delta_s",2);
    config_ = make_frozen_query_configuration(v);
    horizon_ = positive("planning_horizon",3);run_id_ = positive("run_id",1);
    maximum_ = positive("max_exported_problems",3);
    capture_duration_ = std::chrono::nanoseconds(ns("capture_duration_s",90));
    sampling_mode_ = declare_parameter<std::string>("capture_sampling_mode", "LEGACY_SNAPSHOT_BASED");
    if (sampling_mode_ != "LEGACY_SNAPSHOT_BASED" &&
        sampling_mode_ != "DISTINCT_CANDIDATE_BATCH_FIRST_SUCCESS" &&
        sampling_mode_ != "FULL_EXPLORATION_STAGED_C1") {
      throw std::invalid_argument("unknown capture_sampling_mode");
    }
    if ((sampling_mode_ != "FULL_EXPLORATION_STAGED_C1" && maximum_ > 3) ||
        (sampling_mode_ == "FULL_EXPLORATION_STAGED_C1" && maximum_ > 24)) {
      throw std::invalid_argument("C1 max_exported_problems exceeds mode capacity");
    }
    if (capture_duration_ <= std::chrono::nanoseconds::zero()) {throw std::invalid_argument("capture duration must be positive");}
    sampling_state_ = std::make_unique<CandidateBatchSamplingState>(sampling_mode_);
    planner_ = {declare_parameter<std::string>("planner_action_name","/compute_path_to_pose"),
      declare_parameter<std::string>("planner_id","GridBased"),declare_parameter("planner_use_start",true),
      config_.canonical,declare_parameter<std::string>("planner_configuration_source","controlled_node_parameters"),
      static_cast<std::uint64_t>(positive("planner_configuration_version",1))};
    root_ = declare_parameter<std::string>("output_directory","/tmp/tag_ch2_c1");
    validator_ = declare_parameter<std::string>("validator_script",
      ament_index_cpp::get_package_share_directory("tag_ch2_ros_adapter") + "/scripts/validate_c1_problem.py");
    std::filesystem::create_directories(root_);
    records_.open(root_/"capture_events.jsonl",std::ios::app);
    if (!records_) {throw std::runtime_error("cannot open capture audit");}
    decision_index_.open(root_/"decision_event_index.jsonl",std::ios::app);
    if (!decision_index_) {throw std::runtime_error("cannot open decision event index");}
    occupancy_ = create_subscription<nav_msgs::msg::OccupancyGrid>(occupancy,rclcpp::QoS(10).reliable().transient_local(),
      [this](nav_msgs::msg::OccupancyGrid::ConstSharedPtr m) {
        try {maps_->receive_occupancy(*m,get_clock()->now().nanoseconds());++received_maps_;}
        catch (const std::exception & e) {last_error_ = e.what();++rejected_;}
      });
    cost_ = create_subscription<nav2_msgs::msg::Costmap>(cost,rclcpp::QoS(10).reliable(),
      [this](nav2_msgs::msg::Costmap::ConstSharedPtr m) {
        try {maps_->receive_cost(*m,get_clock()->now().nanoseconds());++received_maps_;}
        catch (const std::exception & e) {last_error_ = e.what();++rejected_;}
      });
    batch_ = create_subscription<frontier_exploration_ros2::msg::TagCh2FrontierBatch>(candidate,rclcpp::QoS(10).reliable(),
      [this](frontier_exploration_ros2::msg::TagCh2FrontierBatch::ConstSharedPtr m) {
        ++received_batches_;const auto result = candidates_->receive(*m);
        if (!result.batch) {last_error_ = result.reason;++rejected_;return;}
        if (capture_started_) {
          const auto key = result.batch->metadata.session_id + std::string("\x1f") +
            std::to_string(result.batch->metadata.batch_id);
          const auto observation = sampling_state_->observe_event(key);
          if (!observation.duplicate) {
            decision_index_ << nlohmann::json({
              {"decision_event_index", observation.event_index},
              {"candidate_session_id", result.batch->metadata.session_id},
              {"candidate_batch_id", result.batch->metadata.batch_id},
              {"candidate_count", result.batch->candidates.size()},
              {"pool_action", observation.action},
              {"pool_reason", observation.reason},
              {"evicted_event_index", observation.evicted_event_index},
              {"retained_by_pool", observation.retained},
              {"selection_basis", "EVENT_ORDER_ONLY"},
              {"method_results_used", false}}).dump() << '\n';
            decision_index_.flush();
            if (observation.retained && pending_batches_.size() < maximum_) {
              pending_batches_.push_back({result.batch, observation});
            } else if (observation.retained) {
              ++queue_rejection_count_;
            }
          }
        }
      });
    rcl_jump_threshold_t threshold{};threshold.on_clock_change = false;threshold.min_backward.nanoseconds = -1;
    jump_ = get_clock()->create_jump_callback(nullptr,[this](const rcl_time_jump_t &) {maps_->notify_time_reset();},threshold);
    start_capture_service_ = create_service<std_srvs::srv::Trigger>(
      "~/start_capture", [this](const std::shared_ptr<std_srvs::srv::Trigger::Request>,
      std::shared_ptr<std_srvs::srv::Trigger::Response> response) {
        if (capture_started_) {
          response->success = false; response->message = "capture already started"; return;
        }
        capture_started_ = true;
        capture_window_started_ = std::chrono::steady_clock::now();
        response->success = true; response->message = "capture window started";
      });
    timer_ = create_wall_timer(std::chrono::milliseconds(200),[this]() {tick();});
  }
  ~FixedProblemExporter() override
  {
    if (worker_.valid()) {complete_worker();}write_summary();
  }
  bool passed() const {return !problems_.empty();}
private:
  void complete_worker()
  {
    const auto result = worker_.get();
    if (result.success) {
      pending_identity_["export_completed_elapsed_since_capture_start"] = elapsed_capture_s();
    }
    nlohmann::json event = pending_identity_;
    event["export_status"] = result.success ? "C1_FIXED_PROBLEM_CAPTURED" : "EXPORT_FAILED";
    event["validation_status"] = result.success ? "PASS" : "FAIL";
    event["problem_id"] = result.problem_id;event["directory"] = result.directory.string();event["reason"] = result.reason;
    event["frozen_roundtrip_verified"] = result.frozen_roundtrip_verified;
    records_ << event.dump() << '\n';records_.flush();
    if (result.success) {
      problems_.insert(result.problem_id);
      sampling_state_->record_success(batch_identity(pending_identity_));
      ++successful_export_count_;
    }
    else {last_error_ = result.reason;++rejected_;++failed_export_attempt_count_;}
    if (result.success) { records_.flush(); }
  }
  std::string batch_identity(const nlohmann::json & identity) const
  {
    return identity.value("session_id","") + std::string("\x1f") + identity.value("batch_id","");
  }
  double elapsed_capture_s() const
  {
    if (!capture_started_) return 0.0;
    return std::chrono::duration<double>(std::chrono::steady_clock::now()-capture_window_started_).count();
  }
  void write_summary()
  {
    std::ofstream pool(root_/"snapshot_pool_manifest.json");
    if (pool) {
      pool << nlohmann::json({
        {"schema", "tag_ch2_s1_snapshot_pool_manifest_v1"},
        {"pool_capacity", 24}, {"early_reserved", 2},
        {"middle_reservoir_capacity", 18}, {"latest_reserved", 4},
        {"reservoir_seed", 20261213}, {"event_count", sampling_state_->event_count()},
        {"middle_stream_seen", sampling_state_->middle_seen()},
        {"retained_event_indices", sampling_state_->retained_event_indices()},
        {"capacity_exceeded", sampling_state_->event_count() > 24},
        {"selection_basis", "EVENT_ORDER_ONLY"}, {"method_results_used", false},
        {"queue_rejection_count", queue_rejection_count_}}).dump(2) << '\n';
    }
    std::ofstream out(root_/"capture_summary.json");
    out << nlohmann::json({{"status",passed() ? "C1_FIXED_PROBLEM_CAPTURED" : "NO_LEGAL_EXPORT"},
      {"run_id",std::to_string(run_id_)},{"problem_ids",problems_},{"received_map_messages",received_maps_},
      {"received_candidate_messages",received_batches_},{"rejected",rejected_},{"last_error",last_error_},
      {"compute_path_to_pose_submitted",0},{"navigate_to_pose_submitted",0},
      {"source_map_association","NOT_VERIFIED"},{"controlled_planner_map_consistency","NOT_TESTED"},
      {"reference_cost_matrix","NOT_GENERATED"},
      {"capture_started",capture_started_},
      {"capture_sampling_mode", sampling_mode_},
      {"received_candidate_batch_count", received_batches_},
      {"unique_candidate_batch_count", sampling_state_->unique_count()},
      {"successful_candidate_batch_count", sampling_state_->successful_count()},
      {"successful_export_count", successful_export_count_},
      {"duplicate_batch_skip_count", sampling_state_->duplicate_skip_count()},
      {"decision_event_count", sampling_state_->event_count()},
      {"middle_stream_seen", sampling_state_->middle_seen()},
      {"snapshot_pool_capacity", 24},
      {"snapshot_pool_queue_rejection_count", queue_rejection_count_},
      {"failed_export_attempt_count", failed_export_attempt_count_},
      {"terminal_reason",terminal_reason_}}).dump(2) << '\n';
  }
  void tick()
  {
    try {
      if (worker_.valid()) {
        if (worker_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {complete_worker();}
        else {return;}
      }
      if (!capture_started_) {return;}
      if (sampling_mode_ != "FULL_EXPLORATION_STAGED_C1" && problems_.size() >= maximum_) {
        terminal_reason_ = "EXPORT_LIMIT_REACHED"; write_summary();rclcpp::shutdown();return;
      }
      if (std::chrono::steady_clock::now()-capture_window_started_ >= capture_duration_) {
        terminal_reason_ = "CAPTURE_DEADLINE_REACHED"; write_summary();rclcpp::shutdown();return;
      }
      std::shared_ptr<const AdaptedFrontierBatch> batch;
      CandidateBatchSamplingState::Observation batch_observation;
      if (sampling_mode_ == "FULL_EXPLORATION_STAGED_C1") {
        if (pending_batches_.empty()) {return;}
        batch = pending_batches_.front().batch;
        batch_observation = pending_batches_.front().observation;
        pending_batches_.pop_front();
      } else {
        batch = candidates_->latest();if (!batch) {return;}
        const std::string batch_key = batch->metadata.session_id + std::string("\x1f") + std::to_string(batch->metadata.batch_id);
        if (!sampling_state_->should_process(batch_key)) { return; }
      }
      const auto capture = maps_->capture(get_clock()->now().nanoseconds());
      if (!capture.snapshot) {last_error_ = capture.reason;return;}
      const auto & m = *capture.snapshot;
      const std::string key = batch->metadata.session_id + ":" + std::to_string(batch->metadata.batch_id) + ":" +
        std::to_string(m.epoch) + ":" + std::to_string(m.occupancy->content_version) + ":" + std::to_string(m.cost->content_version);
      if (key == last_key_) {return;}last_key_ = key;
      JointSnapshotBuildRequest request;request.joint_snapshot_id = ++sequence_;
      request.candidate_pool_snapshot_id = sequence_;request.maps = capture.snapshot;request.batch = batch;
      request.required_source_revision = revision_;request.max_candidates = config_.values.max_candidates;
      request.unified_cost = config_.unified_cost;request.local_parameter_version = config_.local_parameter_version;
      request.risk_configuration = config_.risk_configuration;
      request.max_candidate_map_time_delta_ns = config_.values.max_candidate_map_time_delta_ns;
      request.map_evidence.claimed_status = SourceAssociationStatus::NOT_VERIFIED;
      const auto joint = build_joint_decision_snapshot(request,workspace_);
      if (!joint.snapshot) {last_error_ = joint.reason;++rejected_;return;}
      const auto frozen = build_ros_frozen_decision_bundle({joint.snapshot,run_id_,sequence_,sequence_,horizon_,planner_,std::chrono::steady_clock::now()});
      if (!frozen.bundle) {last_error_ = frozen.reason;++rejected_;return;}
      const auto currency = observe_ros_decision_currency(*frozen.bundle,*maps_,*candidates_,config_.local_parameter_version,planner_);
      if (!currency.current) {last_error_ = "freeze currency not CURRENT";++rejected_;return;}
      const auto & id = frozen.bundle->source_identity;
      pending_identity_ = {{"run_id",std::to_string(id.run_id)},{"session_id",id.candidate_session_id},
        {"batch_id",std::to_string(id.candidate_batch_id)},{"map_snapshot_id",std::to_string(id.map_snapshot_id)},
        {"joint_snapshot_id",std::to_string(id.joint_snapshot_id)},{"candidate_pool_snapshot_id",std::to_string(id.candidate_pool_snapshot_id)},
        {"candidate_count",frozen.bundle->candidate_count},{"effective_horizon",frozen.bundle->effective_horizon},
        {"source_revision",id.source_revision},{"capture_status","CURRENT_FROZEN"}};
      if (sampling_mode_ == "FULL_EXPLORATION_STAGED_C1") {
        pending_identity_["decision_event_index"] = batch_observation.event_index;
        pending_identity_["pool_action"] = batch_observation.action;
        pending_identity_["pool_reason"] = batch_observation.reason;
      }
      pending_identity_["freeze_elapsed_since_capture_start"] = elapsed_capture_s();
      // Exactly one retained immutable bundle and one bounded writer task.
      worker_ = std::async(std::launch::async,[bundle=*frozen.bundle,configuration=config_,currency,root=root_,script=validator_]() {
        return export_fixed_problem(bundle,configuration,currency,root,script);
      });
    } catch (const std::exception & e) {last_error_ = e.what(); terminal_reason_ = "EXPORTER_INTERNAL_ERROR"; ++rejected_;write_summary();rclcpp::shutdown();}
  }
  FrozenQueryConfiguration config_;PlannerConfigurationIdentity planner_;
  std::unique_ptr<MapSnapshotStore> maps_;std::unique_ptr<FrontierBatchStore> candidates_;
  FastCorridorWorkspace workspace_;std::filesystem::path root_,validator_;std::ofstream records_;
  std::future<FixedProblemExportResult> worker_;nlohmann::json pending_identity_;
  std::ofstream decision_index_;
  struct PendingBatch
  {
    std::shared_ptr<const AdaptedFrontierBatch> batch;
    CandidateBatchSamplingState::Observation observation;
  };
  std::deque<PendingBatch> pending_batches_;
  std::set<std::string> problems_;
  std::unique_ptr<CandidateBatchSamplingState> sampling_state_;
  std::string revision_,last_key_,last_error_,terminal_reason_="UNEXPECTED_EXPORTER_EXIT",sampling_mode_;
  std::uint64_t run_id_{},sequence_{},received_maps_{},received_batches_{},rejected_{},successful_export_count_{},failed_export_attempt_count_{},queue_rejection_count_{};
  std::size_t horizon_{},maximum_{};std::chrono::nanoseconds capture_duration_{};
  bool capture_started_{false};
  std::chrono::steady_clock::time_point capture_window_started_;
  rclcpp::Service<std_srvs::srv::Trigger>::SharedPtr start_capture_service_;
  rclcpp::Subscription<nav_msgs::msg::OccupancyGrid>::SharedPtr occupancy_;
  rclcpp::Subscription<nav2_msgs::msg::Costmap>::SharedPtr cost_;
  rclcpp::Subscription<frontier_exploration_ros2::msg::TagCh2FrontierBatch>::SharedPtr batch_;
  rclcpp::TimerBase::SharedPtr timer_;rclcpp::JumpHandler::SharedPtr jump_;
};
}  // namespace tag_ch2::ros_adapter
int main(int argc,char ** argv)
{
  rclcpp::init(argc,argv);
  try {
    auto node = std::make_shared<tag_ch2::ros_adapter::FixedProblemExporter>();
    rclcpp::spin(node);return node->passed() ? 0 : 2;
  } catch (const std::exception & e) {std::cerr << e.what() << '\n';rclcpp::shutdown();return 1;}
}
