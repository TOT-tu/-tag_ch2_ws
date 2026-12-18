#include "tag_ch2_ros_adapter/tag_ch2_decision_ros_bridge.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_planner_action_executor.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_query_configuration.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_real_decision_oracle.hpp"

#ifdef NDEBUG
#error "test_tag_ch2_v6_4_ros_and_replay must compile with NDEBUG undefined so assert() is active"
#endif

#include <algorithm>
#include <atomic>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <numeric>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>
#include <openssl/sha.h>
#include <rclcpp/rclcpp.hpp>
#include <rosgraph_msgs/msg/clock.hpp>

#include "frontier_exploration_ros2/frontier_candidate_export_ros.hpp"
#include "frontier_exploration_ros2/frontier_explorer_core.hpp"
#include "frontier_exploration_ros2/frontier_selection_policy.hpp"

namespace tag_ch2::ros_adapter
{
std::function<void(std::size_t)> tag_ch2_test_before_currency_observation()
{
  return {};
}
std::function<void()> tag_ch2_test_before_initial_freeze()
{
  return {};
}
std::function<void(const std::shared_ptr<MapSnapshotStore> &)>
tag_ch2_test_before_initial_currency_observation()
{
  return {};
}
std::shared_ptr<rclcpp::Node> tag_ch2_test_make_online_decision_node(
  const rclcpp::NodeOptions & options);
void tag_ch2_test_set_planner_transport_factory(
  std::function<std::shared_ptr<PlannerActionTransport>()> factory);
void tag_ch2_test_set_before_finalize_publish(
  std::function<bool(std::uint64_t)> hook);
}  // namespace tag_ch2::ros_adapter

namespace
{
using namespace std::chrono_literals;
using namespace tag_ch2;
using namespace tag_ch2::ros_adapter;
using BatchMsg = frontier_exploration_ros2::msg::TagCh2FrontierBatch;
using RequestMsg = frontier_exploration_ros2::msg::TagCh2DecisionRequest;
using ResultMsg = frontier_exploration_ros2::msg::TagCh2DecisionResult;

const std::string kRevision(40U, 'd');
constexpr std::int64_t kSec = 1000000000LL;

std::string sha256_file_hex(const std::filesystem::path & path)
{
  std::ifstream in(path, std::ios::binary);
  assert(in.is_open());
  SHA256_CTX ctx{};
  SHA256_Init(&ctx);
  char buf[8192];
  while (in.good()) {
    in.read(buf, sizeof(buf));
    const auto count = in.gcount();
    if (count > 0) {
      SHA256_Update(&ctx, buf, static_cast<std::size_t>(count));
    }
  }
  unsigned char digest[SHA256_DIGEST_LENGTH];
  SHA256_Final(digest, &ctx);
  std::ostringstream out;
  out << std::hex << std::setfill('0');
  for (unsigned char b : digest) {
    out << std::setw(2) << static_cast<unsigned>(b);
  }
  return out.str();
}

nav_msgs::msg::OccupancyGrid make_occ(
  std::uint32_t w = 200U, std::uint32_t h = 200U, double res = 0.05,
  double ox = 0.0, double oy = 0.0, std::int8_t first = 0)
{
  nav_msgs::msg::OccupancyGrid msg;
  msg.header.frame_id = "map";
  msg.header.stamp.sec = 10;
  msg.info.width = w;
  msg.info.height = h;
  msg.info.resolution = static_cast<float>(res);
  msg.info.origin.position.x = ox;
  msg.info.origin.position.y = oy;
  msg.info.origin.orientation.w = 1.0;
  msg.data.assign(static_cast<std::size_t>(w) * h, 0);
  msg.data.front() = first;
  return msg;
}

nav2_msgs::msg::Costmap make_cost(
  std::uint32_t w = 200U, std::uint32_t h = 200U, double res = 0.05,
  double ox = 0.0, double oy = 0.0, std::uint8_t first = 0U)
{
  nav2_msgs::msg::Costmap msg;
  msg.header.frame_id = "map";
  msg.header.stamp.sec = 10;
  msg.metadata.size_x = w;
  msg.metadata.size_y = h;
  msg.metadata.resolution = static_cast<float>(res);
  msg.metadata.origin.position.x = ox;
  msg.metadata.origin.position.y = oy;
  msg.metadata.origin.orientation.w = 1.0;
  msg.data.assign(static_cast<std::size_t>(w) * h, 0U);
  msg.data.front() = first;
  return msg;
}

BatchMsg make_batch(std::size_t m, std::uint64_t batch_id)
{
  BatchMsg b;
  b.header.frame_id = "map";
  b.header.stamp.sec = 10;
  b.schema_version = 2U;
  b.source_revision = kRevision;
  b.source_kind = "MAIN_FRONTIER_EXPLORER_POST_SUPPRESSION";
  b.session_id = "v64-ros-session";
  b.batch_id = batch_id;
  b.event_type = BatchMsg::EVENT_NORMAL_SELECTION;
  b.outcome = m > 0U ? BatchMsg::OUTCOME_CANDIDATES_AVAILABLE : BatchMsg::OUTCOME_NO_CANDIDATES;
  b.suppression_filter_executed = true;
  b.suppression_enabled = true;
  b.suppression_runtime_active = true;
  b.candidates_before_suppression = static_cast<std::uint32_t>(m);
  b.candidates_after_suppression = static_cast<std::uint32_t>(m);
  b.map_generation = 1U;
  b.decision_map_generation = 2U;
  b.costmap_generation = 3U;
  b.local_costmap_generation = 4U;
  b.robot_pose.position.x = 1.5;
  b.robot_pose.position.y = 1.5;
  b.robot_pose.orientation.w = 1.0;
  b.robot_pose_stamp.sec = 10;
  b.robot_pose_source = "test";
  b.parameters.schema_version = 1U;
  b.parameters.global_frame = "map";
  b.parameters.robot_base_frame = "base_footprint";
  b.parameters.fingerprint_fnv1a64 = formal_candidate_parameter_fingerprint(b.parameters);
  for (std::size_t i = 0U; i < m; ++i) {
    frontier_exploration_ros2::msg::TagCh2FrontierCandidate c;
    c.source_index = static_cast<std::uint32_t>(i);
    c.pre_suppression_source_index = static_cast<std::uint32_t>(i);
    c.centroid.x = 3.0 + 1.2 * static_cast<double>(i);
    c.centroid.y = 2.0 + 0.5 * static_cast<double>(i % 2U);
    c.center_point = c.centroid;
    c.has_goal_point = true;
    c.goal_point = c.centroid;
    c.size = static_cast<std::int32_t>(8U + i);
    b.candidates.push_back(c);
  }
  return b;
}

RequestMsg make_request(const BatchMsg & batch, std::uint64_t dec_id)
{
  RequestMsg req;
  req.session_id = batch.session_id;
  req.decision_id = dec_id;
  req.batch_id = batch.batch_id;
  req.source_revision = batch.source_revision;
  req.robot_pose = batch.robot_pose;
  req.batch = batch;
  req.candidates = batch.candidates;
  req.parameter_fingerprint = batch.parameters.fingerprint_fnv1a64;
  req.request_mode = RequestMsg::REQUEST_MODE_REFINEMENT;
  for (const auto & c : batch.candidates) {
    req.source_indices.push_back(c.source_index);
  }
  return req;
}

class V64MatrixTransport final : public PlannerActionTransport
{
public:
  std::function<std::optional<double>(const PlannerQueryRequest &)> edge_fn;
  std::atomic<std::size_t> sent_count{0U};

  bool server_ready() const override {return true;}

  void send_goal(
    std::shared_ptr<const PlannerQueryRequest> request,
    std::uint64_t /*query_id*/,
    GoalResponseCallback on_goal_response,
    ResultCallback on_result) override
  {
    ++sent_count;
    on_goal_response(true);
    const auto maybe_len = edge_fn ? edge_fn(*request) : std::optional<double>(3.5);
    if (maybe_len.has_value()) {
      PlannerExecutionResult ok;
      ok.status = PlannerExecutionStatus::SUCCESS;
      ok.raw_action_terminal = "SUCCEEDED";
      ok.planner_error_code = 0;
      ok.planner_message = "OK";
      ok.path_frame_id = request->start.frame_id;
      const Point2d & a = request->start.position;
      const Point2d & b = request->goal.position;
      const double len = *maybe_len;
      const double dx = b.x - a.x;
      const double dy = b.y - a.y;
      const double chord = std::hypot(dx, dy);
      if (len <= chord + 1.0e-6 || chord <= 1.0e-9) {
        ok.path = {a, b};
      } else {
        const double h = 0.5 * std::sqrt(std::max(0.0, len * len - chord * chord));
        const double nx = -dy / chord;
        const double ny = dx / chord;
        ok.path = {a, Point2d{0.5 * (a.x + b.x) + h * nx, 0.5 * (a.y + b.y) + h * ny}, b};
      }
      on_result(std::move(ok));
    } else {
      PlannerExecutionResult fail;
      fail.status = PlannerExecutionStatus::NO_VALID_PATH;
      fail.raw_action_terminal = "ABORTED";
      fail.planner_error_code = 208;
      fail.planner_message = "NO_VALID_PATH_208";
      on_result(std::move(fail));
    }
  }

  void cancel_goal(std::uint64_t, CancelResponseCallback cb) override {cb(true);}
};

// Group 5 (Part A): ROS bridge strict sequence validation & counterexamples
// (legal 2-step shortened sequence passes; effective_horizon=0 bypass, wrong length,
// empty sequence, duplicate ID, wrong first target, and cross-batch mismatch all fail).
void test_group5_bridge_sequence_validation_and_counterexamples()
{
  FastCorridorWorkspace ws;
  auto maps = std::make_shared<MapSnapshotStore>(FreshnessPolicy{});
  FrontierBatchAdapterConfig fc;
  fc.accepted_source_revisions = {kRevision};
  auto candidates = std::make_shared<FrontierBatchStore>(fc);
  maps->receive_occupancy(make_occ(), 10 * kSec, std::chrono::steady_clock::now());
  maps->receive_cost(make_cost(), 10 * kSec, std::chrono::steady_clock::now());
  const auto cap = maps->capture(10 * kSec);
  assert(cap.snapshot != nullptr);

  // Also check M=0 empty batch handling in ROS bridge
  {
    const auto b_empty = make_batch(0U, 1U);
    const auto adapted_empty = candidates->receive(b_empty);
    assert(adapted_empty.batch != nullptr);
    const auto frozen_cfg = make_frozen_query_configuration(QueryConfigurationValues{});
    JointSnapshotBuildRequest jreq;
    jreq.joint_snapshot_id = 1U;
    jreq.candidate_pool_snapshot_id = 1U;
    jreq.maps = cap.snapshot;
    jreq.batch = adapted_empty.batch;
    jreq.required_source_revision = kRevision;
    jreq.max_candidates = 4U;
    jreq.unified_cost = frozen_cfg.unified_cost;
    jreq.risk_configuration = frozen_cfg.risk_configuration;
    jreq.local_parameter_version = 1U;
    jreq.map_evidence.claimed_status = SourceAssociationStatus::NOT_VERIFIED;
    const auto built_empty = build_joint_decision_snapshot(jreq, ws);
    assert(built_empty.snapshot != nullptr);
    RosFrozenDecisionRequest freq_empty;
    freq_empty.joint_snapshot = built_empty.snapshot;
    freq_empty.run_id = 1U;
    freq_empty.decision_id = 1U;
    freq_empty.freeze_id = 1U;
    freq_empty.planning_horizon = 3U;
    freq_empty.planner = {"/compute_path_to_pose", "GridBased", true, "cfg", "test", 1U};
    freq_empty.frozen_at = std::chrono::steady_clock::now();
    const auto empty_bundle = build_ros_frozen_decision_bundle(freq_empty);
    assert(empty_bundle.status == RosDecisionBridgeStatus::EMPTY_CANDIDATE_POOL);
    assert(!empty_bundle.bundle.has_value());
  }

  // Build M=4 bundle with configured_horizon = 3 (4/3 contract -> bundle.effective_horizon == 3)
  const auto batch = make_batch(4U, 10U);
  const auto adapted = candidates->receive(batch);
  assert(adapted.batch != nullptr);
  const auto frozen_cfg = make_frozen_query_configuration(QueryConfigurationValues{});
  JointSnapshotBuildRequest jreq;
  jreq.joint_snapshot_id = 10U;
  jreq.candidate_pool_snapshot_id = 10U;
  jreq.maps = cap.snapshot;
  jreq.batch = adapted.batch;
  jreq.required_source_revision = kRevision;
  jreq.max_candidates = 4U;
  jreq.unified_cost = frozen_cfg.unified_cost;
  jreq.risk_configuration = frozen_cfg.risk_configuration;
  jreq.local_parameter_version = 1U;
  jreq.map_evidence.claimed_status = SourceAssociationStatus::NOT_VERIFIED;
  const auto built = build_joint_decision_snapshot(jreq, ws);
  assert(built.snapshot != nullptr);

  RosFrozenDecisionRequest freq;
  freq.joint_snapshot = built.snapshot;
  freq.run_id = 1U;
  freq.decision_id = 50U;
  freq.freeze_id = 10U;
  freq.planning_horizon = 3U;
  freq.planner = {"/compute_path_to_pose", "GridBased", true, "cfg", "test", 1U};
  freq.frozen_at = std::chrono::steady_clock::now();
  const auto built_bundle = build_ros_frozen_decision_bundle(freq);
  assert(built_bundle.status == RosDecisionBridgeStatus::VALID);
  assert(built_bundle.bundle.has_value());
  const auto bundle = *built_bundle.bundle;
  // Bundle retains batch upper-bound semantics H = min(K_max=3, M=4) = 3!
  assert(bundle.configured_horizon == 3U);
  assert(bundle.candidate_count == 4U);
  assert(bundle.effective_horizon == 3U);

  const auto req = make_request(batch, 50U);

  auto make_valid_2step_result = [&]() {
      DecisionResult r;
      r.decision_id = 50U;
      r.final_freeze_id = 10U;
      r.source_identity = bundle.source_identity;
      r.selection_status = DecisionSelectionStatus::ONLINE_SELECTED;
      r.stop_reason = DecisionStopReason::COMPLETED;
      r.full_plancost_status = FullPlancostDecisionStatus::DECISION_SELECTED;
      r.horizon_policy = "MAX_FEASIBLE_EXACT_K_V1";
      r.configured_horizon = 3U;
      r.batch_horizon_cap = 3U;
      r.effective_horizon = 2U;
      r.solved_horizon = 2U;
      r.selected_first = 1U;
      r.selected_sequence = {1U, 2U};
      r.submitted_q = 16U;
      r.reason = "DECISION_SELECTED:FULL_MATRIX_RESOLVED_AND_EXACT_K_SELECTED";
      return r;
    };

  // 1) Legal 2-step shortened sequence passes bridge validation
  {
    const auto r = make_valid_2step_result();
    const auto msg = populate_tag_ch2_decision_result_message(req, r, "", bundle, true, true);
    assert(msg.status == ResultMsg::STATUS_ONLINE_SELECTED);
    assert(msg.full_plancost_status == ResultMsg::FULL_STATUS_DECISION_SELECTED);
    assert(msg.selected_source_index == 0U);
    assert(msg.selected_sequence.size() == 2U);
    assert(msg.selected_sequence[0] == 0U && msg.selected_sequence[1] == 1U);
    assert(msg.selected_goal.header.frame_id == "map");
  }

  // 2) Counterexample A: effective_horizon == 0 MUST NOT bypass length validation!
  {
    auto r = make_valid_2step_result();
    r.effective_horizon = 0U;
    r.solved_horizon.reset();
    const auto msg = populate_tag_ch2_decision_result_message(req, r, "", bundle, true, true);
    assert(msg.status == ResultMsg::STATUS_NO_VALID_DECISION);
    assert(msg.full_plancost_status == ResultMsg::FULL_STATUS_SAFETY_BLOCKED);
    assert(msg.selected_sequence.empty());
    assert(msg.selected_goal.header.frame_id.empty());
    assert(msg.reason.find("INVALID_FROZEN_SEQUENCE_ITEM") != std::string::npos);
  }

  // 3) Counterexample B: sequence length != effective_horizon (tampered length)
  {
    auto r = make_valid_2step_result();
    r.effective_horizon = 3U;
    r.solved_horizon = 3U;
    // selected_sequence still has size 2
    const auto msg = populate_tag_ch2_decision_result_message(req, r, "", bundle, true, true);
    assert(msg.status == ResultMsg::STATUS_NO_VALID_DECISION);
    assert(msg.full_plancost_status == ResultMsg::FULL_STATUS_SAFETY_BLOCKED);
    assert(msg.selected_sequence.empty());
    assert(msg.reason.find("INVALID_FROZEN_SEQUENCE_ITEM") != std::string::npos);
  }

  // 4) Counterexample C: effective_horizon > H (exceeds batch upper bound)
  {
    auto r = make_valid_2step_result();
    r.effective_horizon = 4U;
    r.solved_horizon = 4U;
    r.selected_sequence = {1U, 2U, 3U, 4U};
    const auto msg = populate_tag_ch2_decision_result_message(req, r, "", bundle, true, true);
    assert(msg.status == ResultMsg::STATUS_NO_VALID_DECISION);
    assert(msg.full_plancost_status == ResultMsg::FULL_STATUS_SAFETY_BLOCKED);
    assert(msg.selected_sequence.empty());
  }

  // 5) Counterexample D: empty sequence
  {
    auto r = make_valid_2step_result();
    r.selected_sequence.clear();
    const auto msg = populate_tag_ch2_decision_result_message(req, r, "", bundle, true, true);
    assert(msg.status == ResultMsg::STATUS_NO_VALID_DECISION);
    assert(msg.full_plancost_status == ResultMsg::FULL_STATUS_SAFETY_BLOCKED);
    assert(msg.selected_sequence.empty());
  }

  // 6) Counterexample E: duplicate candidate ID in sequence ([1, 1])
  {
    auto r = make_valid_2step_result();
    r.selected_sequence = {1U, 1U};
    const auto msg = populate_tag_ch2_decision_result_message(req, r, "", bundle, true, true);
    assert(msg.status == ResultMsg::STATUS_NO_VALID_DECISION);
    assert(msg.full_plancost_status == ResultMsg::FULL_STATUS_SAFETY_BLOCKED);
    assert(msg.selected_sequence.empty());
    assert(msg.reason.find("INVALID_FROZEN_SEQUENCE_ITEM") != std::string::npos);
  }

  // 7) Counterexample F: wrong first target (selected_sequence.front() != selected_first)
  {
    auto r = make_valid_2step_result();
    r.selected_first = 1U;
    r.selected_sequence = {2U, 1U};
    const auto msg = populate_tag_ch2_decision_result_message(req, r, "", bundle, true, true);
    assert(msg.status == ResultMsg::STATUS_NO_VALID_DECISION);
    assert(msg.full_plancost_status == ResultMsg::FULL_STATUS_SAFETY_BLOCKED);
    assert(msg.selected_sequence.empty());
    assert(msg.reason.find("INVALID_FROZEN_SEQUENCE_ITEM") != std::string::npos);
  }

  // 8) Counterexample G: cross-batch mismatch
  {
    auto r = make_valid_2step_result();
    auto bad_req = req;
    bad_req.batch_id = 999U;
    bad_req.batch.batch_id = 999U;
    const auto msg = populate_tag_ch2_decision_result_message(bad_req, r, "", bundle, true, true);
    assert(msg.status == ResultMsg::STATUS_NO_VALID_DECISION);
    assert(msg.full_plancost_status == ResultMsg::FULL_STATUS_SAFETY_BLOCKED);
    assert(msg.selected_sequence.empty());
    assert(msg.reason.find("DECISION_OR_SNAPSHOT_IDENTITY_MISMATCH") != std::string::npos);
  }
}

// Group 5 (Part B): Full OnlineDecisionNode (4/3 default) + FrontierExplorerCore closed loop
// on a D14-like depth-2 shortened matrix, verifying K_max=0 rejection, audit/trace JSON fields,
// and Explorer dispatch of the first goal only.
void test_group5_online_node_and_explorer_closed_loop_shortened_k2()
{
  // First verify OnlineDecisionNode rejects planning_horizon <= 0
  {
    rclcpp::NodeOptions bad_opts;
    bad_opts.parameter_overrides({
      rclcpp::Parameter("use_sim_time", true),
      rclcpp::Parameter("required_source_revision", kRevision),
      rclcpp::Parameter("tag_ch2_selection_strategy", "FULL_PLANCOST_DA_DIRECTION_V1"),
      rclcpp::Parameter("max_candidates", 4),
      rclcpp::Parameter("planning_horizon", 0),
      rclcpp::Parameter("distance_weight", 1.0),
      rclcpp::Parameter("sensor_range_m", 0.0),
      rclcpp::Parameter("gain_exponent", 0.0),
    });
    bool rejected_zero_k = false;
    try {
      (void)tag_ch2_test_make_online_decision_node(bad_opts);
    } catch (const std::invalid_argument &) {
      rejected_zero_k = true;
    }
    assert(rejected_zero_k);
  }

  const auto tmp_dir = std::filesystem::temp_directory_path() / "tag_ch2_v6_4_online_closed_loop";
  std::error_code ec;
  std::filesystem::remove_all(tmp_dir, ec);
  std::filesystem::create_directories(tmp_dir, ec);

  // Configure transport so M=4 has 7 finite edges (0->all, cand0->all) and 9 NO_VALID_PATH(208)
  // edges from candidates 1, 2, 3 (so max feasible horizon is k*=2 < H=3).
  auto transport = std::make_shared<V64MatrixTransport>();
  transport->edge_fn = [](const PlannerQueryRequest & req) -> std::optional<double> {
      const bool from_robot = std::abs(req.start.position.x - 1.5) < 1.0e-3 &&
        std::abs(req.start.position.y - 1.5) < 1.0e-3;
      const bool from_cand0 = std::abs(req.start.position.x - 3.0) < 1.0e-3 &&
        std::abs(req.start.position.y - 2.0) < 1.0e-3;
      if (from_robot || from_cand0) {
        return std::hypot(
          req.goal.position.x - req.start.position.x,
          req.goal.position.y - req.start.position.y) + 0.4;
      }
      return std::nullopt;  // error_code = 208 (NO_VALID_PATH)
    };
  tag_ch2_test_set_planner_transport_factory([transport]() {return transport;});
  tag_ch2_test_set_before_finalize_publish({});

  // Deliberately omit planning_horizon override to prove OnlineDecisionNode defaults to 3
  // in FULL_PLANCOST mode!
  rclcpp::NodeOptions opts;
  opts.parameter_overrides({
    rclcpp::Parameter("use_sim_time", true),
    rclcpp::Parameter("required_source_revision", kRevision),
    rclcpp::Parameter("output_directory", tmp_dir.string()),
    rclcpp::Parameter("tag_ch2_selection_strategy", "FULL_PLANCOST_DA_DIRECTION_V1"),
    rclcpp::Parameter("max_candidates", 4),
    rclcpp::Parameter("distance_weight", 1.0),
    rclcpp::Parameter("sensor_range_m", 0.0),
    rclcpp::Parameter("gain_exponent", 0.0),
    rclcpp::Parameter("relative_cost_slack", 0.10),
    rclcpp::Parameter("orientation_weight", 0.20),
    rclcpp::Parameter("prepare_timeout_s", 1.0),
    rclcpp::Parameter("decision_cycle_duration_s", 10.0),
  });
  auto node = tag_ch2_test_make_online_decision_node(opts);
  assert(node->get_parameter("planning_horizon").as_int() == 3);
  assert(node->get_parameter("max_candidates").as_int() == 4);

  auto client = std::make_shared<rclcpp::Node>("v64_explorer_client");
  auto qos = rclcpp::QoS(10).reliable().durability_volatile();
  auto req_pub = client->create_publisher<RequestMsg>("/explore/tag_ch2/decision_request", qos);
  auto batch_pub = client->create_publisher<BatchMsg>("/explore/tag_ch2/frontier_batch", qos);
  auto clock_pub = client->create_publisher<rosgraph_msgs::msg::Clock>("/clock", rclcpp::ClockQoS());
  auto occ_pub = client->create_publisher<nav_msgs::msg::OccupancyGrid>(
    "/map", rclcpp::QoS(10).reliable().transient_local());
  auto cost_pub = client->create_publisher<nav2_msgs::msg::Costmap>(
    "/global_costmap/costmap_raw", rclcpp::QoS(10).reliable());

  std::vector<ResultMsg> published_results;
  auto res_sub = client->create_subscription<ResultMsg>(
    "/explore/tag_ch2/decision_result", qos,
    [&](ResultMsg::ConstSharedPtr m) {published_results.push_back(*m);});

  rclcpp::executors::SingleThreadedExecutor exec;
  exec.add_node(node);
  exec.add_node(client);

  rosgraph_msgs::msg::Clock sim_clock;
  sim_clock.clock.sec = 10;
  for (int i = 0; i < 10 && node->get_clock()->now().seconds() < 9.5; ++i) {
    clock_pub->publish(sim_clock);
    exec.spin_some(5ms);
    std::this_thread::sleep_for(5ms);
  }
  occ_pub->publish(make_occ());
  cost_pub->publish(make_cost());
  for (int i = 0; i < 6; ++i) {
    exec.spin_some(5ms);
    std::this_thread::sleep_for(5ms);
  }

  // Wire real FrontierExplorerCore
  frontier_exploration_ros2::FrontierExplorerCoreParams eparams;
  eparams.global_frame = "map";
  eparams.robot_base_frame = "base_footprint";
  eparams.tag_ch2_decision_mode = "tag_ch2_refinement";
  eparams.tag_ch2_selection_strategy = "FULL_PLANCOST_DA_DIRECTION_V1";
  eparams.tag_ch2_baseline_fallback_enabled = false;
  eparams.tag_ch2_candidate_export_enabled = true;
  eparams.tag_ch2_candidate_export_session_id = "v64-explorer-closed-loop";
  eparams.frontier_suppression_enabled = false;
  eparams.frontier_map_optimization_enabled = false;
  eparams.frontier_selection_min_distance = 0.0;
  eparams.post_goal_settle_enabled = false;
  eparams.return_to_start_on_complete = false;
  eparams.escape_enabled = false;

  std::vector<frontier_exploration_ros2::FrontierCandidate> frontiers(4U);
  for (std::size_t i = 0U; i < 4U; ++i) {
    frontiers[i].centroid = {3.0 + 1.2 * static_cast<double>(i), 2.0 + 0.5 * static_cast<double>(i % 2U)};
    frontiers[i].center_point = frontiers[i].centroid;
    frontiers[i].goal_point = frontiers[i].centroid;
    frontiers[i].size = static_cast<int>(10U + i);
    frontiers[i].center_cell = {static_cast<int>(20U + i), 15};
  }

  std::vector<BatchMsg> exported_batches;
  std::vector<RequestMsg> sent_requests;
  std::map<std::uint64_t, std::vector<std::uint32_t>> expected_indices_by_decision;
  std::vector<frontier_exploration_ros2::GoalDispatchRequest> dispatches;

  frontier_exploration_ros2::FrontierExplorerCoreCallbacks ecb;
  ecb.steady_now_ns = []() {return 1'000'000'000LL;};
  ecb.now_ns = []() {return 10 * kSec;};
  ecb.get_current_pose = []() {
      geometry_msgs::msg::Pose p;
      p.position.x = 1.5;
      p.position.y = 1.5;
      p.orientation.w = 1.0;
      return std::optional<geometry_msgs::msg::Pose>{p};
    };
  ecb.wait_for_action_server = [](double) {return true;};
  ecb.frontier_search = [&](
    const geometry_msgs::msg::Pose &, const frontier_exploration_ros2::OccupancyGrid2d &,
    const frontier_exploration_ros2::OccupancyGrid2d &,
    const std::optional<frontier_exploration_ros2::OccupancyGrid2d> &, double, bool) {
      frontier_exploration_ros2::FrontierSearchResult sr;
      sr.frontiers = frontiers;
      return sr;
    };
  ecb.publish_frontier_markers = [](const frontier_exploration_ros2::FrontierSequence &) {};
  ecb.publish_selected_frontier_pose = [](const geometry_msgs::msg::PoseStamped &) {};
  ecb.publish_optimized_map = [](const nav_msgs::msg::OccupancyGrid &) {};
  ecb.publish_candidate_batch = [&](const frontier_exploration_ros2::FrontierDecisionBatchObservation & obs) {
      auto msg = frontier_exploration_ros2::to_ros_message(obs, kRevision);
      exported_batches.push_back(msg);
      batch_pub->publish(msg);
    };
  ecb.request_tag_ch2_decision = [&](
    std::uint64_t dec_id, const geometry_msgs::msg::Pose & pose,
    const frontier_exploration_ros2::FrontierSequence & seq) {
      assert(!exported_batches.empty());
      const auto & batch = exported_batches.back();
      auto req = make_request(batch, dec_id);
      req.robot_pose = pose;
      req.source_indices.clear();
      for (const auto & frontier : seq) {
        std::optional<std::uint32_t> matched;
        for (const auto & cand : batch.candidates) {
          const bool same_cell = cand.center_cell_x == frontier.center_cell.first &&
            cand.center_cell_y == frontier.center_cell.second;
          if (same_cell) {
            matched = cand.source_index;
            break;
          }
        }
        assert(matched.has_value());
        req.source_indices.push_back(*matched);
      }
      expected_indices_by_decision[dec_id] = req.source_indices;
      sent_requests.push_back(req);
      req_pub->publish(req);
      return true;
    };
  ecb.publish_tag_ch2_decision_cancel = [](std::uint8_t, const std::string &) {};
  ecb.invalidate_tag_ch2_exported_batch = []() {};
  ecb.schedule_tag_ch2_recovery_timer = [](std::chrono::milliseconds) {};
  ecb.dispatch_goal_request = [&](const frontier_exploration_ros2::GoalDispatchRequest & gd) {
      dispatches.push_back(gd);
    };
  ecb.log_info = [](const std::string &) {};
  ecb.log_warn = [](const std::string &) {};
  ecb.log_error = [](const std::string &) {};
  eparams.tag_ch2_selection_policy =
    std::make_shared<frontier_exploration_ros2::TagCh2SelectionPolicy>(ecb.request_tag_ch2_decision);

  frontier_exploration_ros2::FrontierExplorerCore explorer(eparams, ecb);
  const auto occ1 = make_occ(200U, 200U, 0.05);
  explorer.map = frontier_exploration_ros2::OccupancyGrid2d(occ1);
  explorer.decision_map = frontier_exploration_ros2::OccupancyGrid2d(occ1);
  explorer.costmap = frontier_exploration_ros2::OccupancyGrid2d(occ1);
  explorer.local_costmap = frontier_exploration_ros2::OccupancyGrid2d(occ1);
  explorer.exploration_enabled = true;
  explorer.try_send_next_goal();
  assert(exported_batches.size() == 1U);
  assert(sent_requests.size() == 1U);
  const auto dec1_id = sent_requests.back().decision_id;

  const auto deadline = std::chrono::steady_clock::now() + 4s;
  while (published_results.empty() && std::chrono::steady_clock::now() < deadline) {
    clock_pub->publish(sim_clock);
    exec.spin_some(10ms);
    std::this_thread::sleep_for(5ms);
  }
  assert(published_results.size() == 1U);
  const auto & res_msg = published_results.front();
  assert(res_msg.status == ResultMsg::STATUS_ONLINE_SELECTED);
  assert(res_msg.full_plancost_status == ResultMsg::FULL_STATUS_DECISION_SELECTED);
  assert(res_msg.submitted_queries == 16U);
  assert(res_msg.selected_source_index == 0U);
  assert(res_msg.selected_sequence.size() == 2U);
  assert(res_msg.selected_sequence[0] == 0U);

  // Feed result into real FrontierExplorerCore -> verifies Explorer accepts 2-step sequence
  // and dispatches ONLY the first target!
  explorer.handle_tag_ch2_decision_result(
    res_msg, exported_batches.back(), expected_indices_by_decision[dec1_id], false);

  assert(dispatches.size() == 1U);
  assert(std::abs(dispatches.front().goal_pose.pose.position.x - 3.0) < 1.0e-6);
  assert(std::abs(dispatches.front().goal_pose.pose.position.y - 2.0) < 1.0e-6);

  // Verify audit and trace JSON carry complete V6.4 MAX_FEASIBLE_EXACT_K_V1 schema
  nlohmann::json audit_json;
  nlohmann::json trace_json;
  std::ifstream(tmp_dir / "decision_1.json") >> audit_json;
  std::ifstream(tmp_dir / "decision_1_traces.json") >> trace_json;
  assert(audit_json.at("horizon_policy").get<std::string>() == "MAX_FEASIBLE_EXACT_K_V1");
  assert(audit_json.at("selection_strategy").get<std::string>() == "FULL_PLANCOST_DA_DIRECTION_V1");
  assert(audit_json.at("candidate_count").get<std::size_t>() == 4U);
  assert(audit_json.at("configured_horizon").get<std::size_t>() == 3U);
  assert(audit_json.at("batch_horizon_cap").get<std::size_t>() == 3U);
  assert(audit_json.at("solved_horizon").get<std::size_t>() == 2U);
  assert(audit_json.at("effective_horizon").get<std::size_t>() == 2U);
  assert(audit_json.at("horizon_clamped_by_candidate_count").get<bool>() == false);
  assert(audit_json.at("horizon_shortened_by_infeasibility").get<bool>() == true);
  assert(audit_json.at("horizon_shortening_reason").get<std::string>() ==
    "EXACT_H_INFEASIBLE_SHORTENED_TO_MAX_FEASIBLE_K");
  assert(audit_json.at("dp_solve_calls").get<std::size_t>() == 3U);  // k=3, k=2, fixed-first recon

  assert(trace_json.at("horizon_policy").get<std::string>() == "MAX_FEASIBLE_EXACT_K_V1");
  assert(trace_json.at("configured_horizon").get<std::size_t>() == 3U);
  assert(trace_json.at("batch_horizon_cap").get<std::size_t>() == 3U);
  assert(trace_json.at("solved_horizon").get<std::size_t>() == 2U);
  assert(trace_json.at("effective_horizon").get<std::size_t>() == 2U);
  assert(trace_json.at("horizon_attempts").size() == 2U);
  assert(trace_json.at("horizon_attempts")[0].at("horizon").get<std::size_t>() == 3U);
  assert(trace_json.at("horizon_attempts")[0].at("feasible").get<bool>() == false);
  assert(trace_json.at("horizon_attempts")[0].at("minimum_cost").is_null());
  assert(trace_json.at("horizon_attempts")[0].at("minimum_cost_status").get<std::string>() == "NONFINITE");
  assert(trace_json.at("horizon_attempts")[1].at("horizon").get<std::size_t>() == 2U);
  assert(trace_json.at("horizon_attempts")[1].at("feasible").get<bool>() == true);
  assert(trace_json.at("solved_layer_first_targets").size() == 4U);
  assert(trace_json.at("solved_layer_first_targets")[0].at("in_cost_band").get<bool>() == true);
  assert(trace_json.at("solved_layer_first_targets")[1].at("feasible_at_solved_horizon").get<bool>() == false);
  assert(trace_json.at("solved_layer_first_targets")[1].at("fixed_first_cost").is_null());
  assert(trace_json.at("frozen_candidates").size() == 4U);

  tag_ch2_test_set_planner_transport_factory({});
  std::filesystem::remove_all(tmp_dir, ec);
}

// Independent exhaustive permutation check used to cross-validate Run 86209 replay
struct ReplayExhaustiveSummary
{
  std::size_t feasible_count{};
  double min_cost{kInfinity};
  std::vector<double> first_costs;
};

ReplayExhaustiveSummary enumerate_exact_k(const CostMatrix & matrix, std::size_t k)
{
  const std::size_t m = matrix.candidate_count();
  ReplayExhaustiveSummary out;
  out.first_costs.assign(m + 1U, kInfinity);
  if (k == 0U || k > m) {return out;}
  std::vector<std::size_t> perm(m);
  std::iota(perm.begin(), perm.end(), 1U);
  std::set<std::vector<std::size_t>> seen;
  do {
    std::vector<std::size_t> seq(perm.begin(), perm.begin() + static_cast<std::ptrdiff_t>(k));
    if (!seen.insert(seq).second) {continue;}
    std::size_t cur = 0U;
    double sum = 0.0;
    bool ok = true;
    for (std::size_t nxt : seq) {
      const double w = matrix(cur, nxt);
      if (!std::isfinite(w) || w < 0.0) {ok = false; break;}
      sum += w;
      cur = nxt;
    }
    if (!ok) {continue;}
    ++out.feasible_count;
    out.min_cost = std::min(out.min_cost, sum);
    out.first_costs[seq.front()] = std::min(out.first_costs[seq.front()], sum);
  } while (std::next_permutation(perm.begin(), perm.end()));
  return out;
}

// Section 五: Mandatory Run 86209 Offline Replay through production run_full_plancost()
// + independent permutation enumeration cross-verification.
struct ParsedReplayRound
{
  CostMatrix matrix;
  std::map<std::pair<std::size_t, std::size_t>, FullPlancostRelationResult> edge_results;
  nlohmann::json edge_table;
  std::size_t finite_count{};
  std::size_t trusted_unreach_count{};
};

ParsedReplayRound parse_and_validate_replay_edges(
  int dec_id,
  std::uint64_t batch_id,
  const std::string & session_id,
  std::size_t m,
  const nlohmann::json & qtrace,
  const nlohmann::json & qdiag)
{
  const std::size_t expected_rel = m * m;
  if (qtrace.size() != expected_rel || qdiag.size() != expected_rel) {
    throw std::runtime_error("REPLAY_EDGE_COUNT_MISMATCH");
  }
  ParsedReplayRound parsed{CostMatrix(m), {}, nlohmann::json::array(), 0U, 0U};
  std::set<std::pair<std::size_t, std::size_t>> seen_edges;

  for (std::size_t idx = 0U; idx < expected_rel; ++idx) {
    const auto & qt = qtrace[idx];
    const auto & qd = qdiag[idx];
    if (qt.at("decision_id").get<int>() != dec_id) {
      throw std::runtime_error("REPLAY_DECISION_OWNERSHIP_MISMATCH");
    }
    const std::size_t src = qt.at("source").get<std::size_t>();
    const std::size_t dst = qt.at("target").get<std::size_t>();
    if (src == dst || src > m || dst == 0U || dst > m) {
      throw std::runtime_error("REPLAY_EDGE_NODE_OUT_OF_RANGE_OR_SELF_LOOP");
    }
    if (!seen_edges.insert({src, dst}).second) {
      throw std::runtime_error("REPLAY_DUPLICATE_EDGE");
    }
    const std::uint64_t qid = qd.at("query_id").get<std::uint64_t>();
    if (qid != idx + 1U) {
      throw std::runtime_error("REPLAY_QUERY_ID_ORDER_MISALIGNMENT");
    }
    if (!qt.at("submitted").get<bool>() || !qd.at("action_terminal_confirmed").get<bool>()) {
      throw std::runtime_error("REPLAY_UNSUBMITTED_OR_UNCONFIRMED_TERMINAL");
    }

    FullPlancostRelationResult rel;
    rel.query_id = qid;
    rel.source_node = src;
    rel.target_node = dst;
    rel.session_id = session_id;
    rel.batch_id = batch_id;
    rel.frame_id = "map";
    rel.epoch = 0U;
    rel.action_submitted = true;
    rel.action_terminal_confirmed = true;
    // Note: raw V6.2 trace/diagnostics do not carry per-edge cryptographic identity
    // or cleanup proof; these booleans are SIMULATED_REPLAY_INPUT_ONLY to drive the
    // solver on the recorded matrix and must NOT be cited as real identity/cleanup proof.
    rel.cleanup_confirmed = true;
    rel.identity_verified = true;
    rel.reason = qt.at("stop_or_failure_reason").get<std::string>();

    const std::string status_name = qd.at("status_name").get<std::string>();
    const int err_code = qd.at("planner_error_code").get<int>();
    const bool admitted = qt.at("admission_accepted").get<bool>();
    const std::string raw_term = qd.at("raw_action_terminal").get<std::string>();
    const std::string cleanup_status = qd.at("cleanup").get<std::string>();

    if (status_name == "SUCCESS") {
      if (!admitted || qt.at("physical_path_length_m").is_null() || raw_term != "SUCCEEDED") {
        throw std::runtime_error("REPLAY_INCONSISTENT_SUCCESS_RECORD");
      }
      const double w = qt.at("physical_path_length_m").get<double>();
      if (!std::isfinite(w) || w < 0.0) {
        throw std::runtime_error("REPLAY_INVALID_PATH_LENGTH");
      }
      rel.status = FullPlancostRelationStatus::PLANNED;
      rel.path_length_m = w;
      parsed.matrix(src, dst) = w;
      ++parsed.finite_count;
    } else if (status_name == "NO_VALID_PATH" && err_code == 208 && raw_term == "ABORTED" &&
      qt.at("physical_path_length_m").is_null())
    {
      if (!admitted) {
        throw std::runtime_error("REPLAY_UNTRUSTED_208_NOT_ADMITTED");
      }
      if (cleanup_status != "NOT_REQUIRED" && cleanup_status != "CONFIRMED") {
        throw std::runtime_error("REPLAY_UNCONFIRMED_CLEANUP_ON_208");
      }
      rel.status = FullPlancostRelationStatus::TRUSTED_UNREACHABLE;
      rel.path_length_m = kInfinity;
      ++parsed.trusted_unreach_count;
    } else {
      throw std::runtime_error("REPLAY_UNTRUSTED_OR_UNKNOWN_FAILURE");
    }

    parsed.edge_results[{src, dst}] = rel;
    parsed.edge_table.push_back({
      {"query_id", qid},
      {"source", src},
      {"target", dst},
      {"status", to_string(rel.status)},
      {"planner_error_code", err_code},
      {"path_length_m", std::isfinite(rel.path_length_m) ? nlohmann::json(rel.path_length_m) : nlohmann::json(nullptr)}
    });
  }
  if (seen_edges.size() != expected_rel) {
    throw std::runtime_error("REPLAY_INCOMPLETE_EDGE_SET");
  }
  return parsed;
}

void test_section5_run_86209_offline_replay(const std::filesystem::path & ep)
{
  if (!std::filesystem::is_directory(ep)) {
    throw std::runtime_error("REPLAY_EPISODE_DIR_MISSING:" + ep.string());
  }

  // Verify required raw evidence files exist before SHA-256 check
  for (const char * fname : {
      "decision_14.json", "decision_14_traces.json",
      "decision_15.json", "decision_15_traces.json",
      "frontier_explorer.log", "benchmark.log"})
  {
    if (!std::filesystem::is_regular_file(ep / fname)) {
      throw std::runtime_error(std::string("REPLAY_FILE_MISSING:") + fname);
    }
  }

  // Verify raw SHA-256 integrity of D14, D15, frontier_explorer.log, and benchmark.log
  const std::string sha_d14 = sha256_file_hex(ep / "decision_14.json");
  const std::string sha_t14 = sha256_file_hex(ep / "decision_14_traces.json");
  const std::string sha_d15 = sha256_file_hex(ep / "decision_15.json");
  const std::string sha_t15 = sha256_file_hex(ep / "decision_15_traces.json");
  const std::string sha_fe = sha256_file_hex(ep / "frontier_explorer.log");
  const std::string sha_bm = sha256_file_hex(ep / "benchmark.log");

  if (sha_d14 != "83e29cbcab9cdeb77340fdb07bf8531670cf6eb0f433b214884ad4da360e8751" ||
    sha_t14 != "666bb818fd0a1bf5609ca5c3067c1de70fe7680ac3174f22632b39578e44d439" ||
    sha_d15 != "a23f2280195fa468039f2dbcffd1b73e05fdc2aef5bebdd6efef5e9c376ef2ee" ||
    sha_t15 != "3cf37b424a98116eb00c94d77fbbc34f229ae7327064c6d9145f63ff14d735ff" ||
    sha_fe != "72aafe443924705cd21e4bf4c7cec20922ae8a5b6bf87733d3a658a5f399e734" ||
    sha_bm != "91ae2b972f0c3a604e7e9700ec38d4af19bbe863b4762b2b193b4a11f9adf3ea")
  {
    throw std::runtime_error("REPLAY_RAW_SHA256_MISMATCH");
  }

  // Helper to evaluate historical fixed-horizon FULL_PLANCOST (offline reference only,
  // NOT a production switch!)
  auto eval_fixed_horizon_reference = [](
    const CostMatrix & matrix,
    const std::vector<Point2d> & points,
    bool heading_valid,
    double heading_rad,
    std::size_t fixed_k_max) -> nlohmann::json
  {
    const std::size_t m = matrix.candidate_count();
    const std::size_t h = std::min(fixed_k_max, m);
    const auto t0 = std::chrono::steady_clock::now();
    const auto comp = compute_first_target_competition(matrix, h);
    nlohmann::json out;
    out["configured_k_max"] = fixed_k_max;
    out["required_horizon_h"] = h;
    out["feasible"] = comp.has_exact_k_sequence;
    if (!comp.has_exact_k_sequence) {
      const double us = std::chrono::duration<double, std::micro>(
        std::chrono::steady_clock::now() - t0).count();
      out["dp_solve_calls"] = 1U;
      out["dp_wall_time_us"] = us;
      out["selected_first"] = nullptr;
      out["selected_sequence"] = nlohmann::json::array();
      out["selected_sequence_cost_m"] = nullptr;
      return out;
    }
    const auto eval = evaluate_distance_orientation(
      matrix, matrix, points, comp.costs, heading_rad, heading_valid,
      DistanceOrientationConfig{0.10, 0.20}, DistanceReferenceMode::FRONTIER_PROXY,
      FirstGoalFusionMode::DISTANCE_AND_DIRECTION, {}, "PLANNER_PATH_LENGTH_METRES");
    const auto seq = compute_fixed_first_sequence(matrix, h, eval.selected_first);
    const double us = std::chrono::duration<double, std::micro>(
      std::chrono::steady_clock::now() - t0).count();
    out["dp_solve_calls"] = 2U;
    out["dp_wall_time_us"] = us;
    out["selected_first"] = eval.selected_first;
    out["selected_sequence"] = seq;
    out["selected_sequence_cost_m"] = comp.costs[eval.selected_first];
    return out;
  };

  nlohmann::json replay_report;
  replay_report["schema"] = "tag_ch2_v6_4_run_86209_offline_replay_v1";
  replay_report["episode_directory"] = ep.string();
  replay_report["raw_evidence_sha256"] = {
    {"decision_14.json", sha_d14},
    {"decision_14_traces.json", sha_t14},
    {"decision_15.json", sha_d15},
    {"decision_15_traces.json", sha_t15},
    {"frontier_explorer.log", sha_fe},
    {"benchmark.log", sha_bm}
  };
  replay_report["resolved_rounds"] = nlohmann::json::array();
  replay_report["partial_or_discarded_rounds"] = nlohmann::json::array();

  std::size_t resolved_count = 0U;
  std::size_t discarded_round_count = 0U;
  std::size_t total_discarded_queries = 0U;

  for (int dec_id = 1; dec_id <= 15; ++dec_id) {
    nlohmann::json d_json;
    nlohmann::json t_json;
    std::ifstream(ep / ("decision_" + std::to_string(dec_id) + ".json")) >> d_json;
    std::ifstream(ep / ("decision_" + std::to_string(dec_id) + "_traces.json")) >> t_json;

    const std::string d_sha = sha256_file_hex(ep / ("decision_" + std::to_string(dec_id) + ".json"));
    const std::string t_sha = sha256_file_hex(ep / ("decision_" + std::to_string(dec_id) + "_traces.json"));
    const std::size_t expected_rel = t_json.at("expected_relation_count").get<std::size_t>();
    const std::size_t resolved_rel = t_json.at("resolved_relation_count").get<std::size_t>();
    const std::uint64_t batch_id = d_json.at("batch_id").get<std::uint64_t>();
    const auto & qtrace = t_json.at("query_trace");
    const auto & qdiag = t_json.at("query_diagnostics");

    // Partial / discarded rounds due to MAP_REBUILD_REQUIRED: list separately, NEVER impute edges!
    if (d_json.at("full_plancost_status").get<int>() == 2 || resolved_rel < expected_rel) {
      ++discarded_round_count;
      const std::size_t disc_q = d_json.at("discarded_query_count").get<std::size_t>();
      total_discarded_queries += disc_q;
      replay_report["partial_or_discarded_rounds"].push_back({
        {"decision_id", dec_id},
        {"batch_id", batch_id},
        {"decision_json_sha256", d_sha},
        {"traces_json_sha256", t_sha},
        {"historical_full_plancost_status", d_json.at("full_plancost_status")},
        {"historical_reason", d_json.at("reason")},
        {"expected_relation_count", expected_rel},
        {"submitted_queries", d_json.at("submitted_queries")},
        {"resolved_relation_count", resolved_rel},
        {"discarded_query_count", disc_q},
        {"replay_treatment", "EXCLUDED_PARTIAL_OR_REBUILD_DISCARDED_NO_EDGE_IMPUTATION"}
      });
      continue;
    }

    ++resolved_count;
    const std::size_t m = static_cast<std::size_t>(std::llround(std::sqrt(static_cast<double>(expected_rel))));
    assert(m * m == expected_rel);
    const auto parsed_round = parse_and_validate_replay_edges(
      dec_id, batch_id, d_json.at("session_id").get<std::string>(), m, qtrace, qdiag);
    const CostMatrix & raw_matrix = parsed_round.matrix;
    const std::size_t finite_count = parsed_round.finite_count;
    const std::size_t trusted_unreach_count = parsed_round.trusted_unreach_count;
    const auto & edge_results = parsed_round.edge_results;
    const auto & edge_table = parsed_round.edge_table;
    assert(finite_count + trusted_unreach_count == expected_rel);

    const bool heading_valid = t_json.at("motion_heading_valid").get<bool>();
    const double heading_rad = t_json.at("motion_heading_rad").is_null() ?
      0.0 : t_json.at("motion_heading_rad").get<double>();

    // Determine candidate coordinates provenance:
    // - D14 & D15 candidate 2D coordinates are explicitly recorded in benchmark.log planner warnings;
    //   robot position in D14/D15 is NOT recorded in raw JSON/logs (marked SYNTHETIC_PLACEHOLDER_ROBOT_ORIGIN;
    //   for D14/D15 k*=2 has ONLY ONE feasible first target local_id=1, so direction_cos cannot alter selection).
    // - D01, D05, D07, D10, D13 raw traces did NOT serialize 2D candidate coordinates or source_index mapping
    //   of non-selected candidates. Where historical in-band direction_cos was recorded, we place unit-bearing
    //   synthetic coordinates matching historical direction_cos (up to sign ambiguity of arccos) and explicitly
    //   label coordinate_provenance!
    std::string coord_provenance;
    Point2d robot_pos{0.0, 0.0};
    std::vector<Point2d> cand_pts(m);
    if (dec_id == 14) {
      // Exact candidate endpoints from benchmark.log L562-586; robot near terminal dispatch_id=5 pose (-2.52, 8.49)
      robot_pos = {-2.52, 8.49};
      cand_pts = {{-0.96, 10.09}, {-0.91, 12.39}, {3.29, 9.79}, {3.24, 11.14}};
      coord_provenance =
        "CANDIDATES_2_3_4_1_FROM_BENCHMARK_LOG_L562_586__ROBOT_POSE_APPROX_FROM_TERMINAL_TF_UNRECORDED_IN_TRACE";
    } else if (dec_id == 15) {
      // Exact candidate endpoints from benchmark.log L589-613
      robot_pos = {-2.52, 8.49};
      cand_pts = {{-0.86, 9.94}, {-0.91, 12.39}, {3.29, 9.79}, {3.24, 11.14}};
      coord_provenance =
        "CANDIDATES_2_3_4_1_FROM_BENCHMARK_LOG_L589_613__ROBOT_POSE_APPROX_FROM_TERMINAL_TF_UNRECORDED_IN_TRACE";
    } else {
      robot_pos = {0.0, 0.0};
      std::map<std::size_t, double> recorded_cos;
      for (const auto & sc : t_json.at("first_goal_scores")) {
        if (sc.at("in_cost_band").get<bool>() && !sc.at("direction_cos").is_null()) {
          recorded_cos[sc.at("first").get<std::size_t>()] = sc.at("direction_cos").get<double>();
        }
      }
      for (std::size_t cid = 1U; cid <= m; ++cid) {
        const double cval = recorded_cos.count(cid) ?
          std::clamp(recorded_cos[cid], -1.0, 1.0) : 0.0;
        const double angle = heading_rad + std::acos(cval);
        cand_pts[cid - 1U] = {std::cos(angle), std::sin(angle)};
      }
      coord_provenance =
        "SYNTHETIC_UNIT_BEARING_FROM_RECORDED_H4_INBAND_DIRECTION_COS__RAW_2D_COORDS_NOT_SERIALIZED_IN_V6_2_TRACE";
    }

    FullPlancostInput fp_in;
    fp_in.session_id = d_json.at("session_id").get<std::string>();
    fp_in.batch_id = batch_id;
    fp_in.decision_id = static_cast<std::uint64_t>(dec_id);
    fp_in.snapshot_id = static_cast<std::uint64_t>(dec_id);
    fp_in.source_revision = "ff99fdab3834e3d8c92b737b80cac94079f55b58";
    fp_in.frame_id = "map";
    fp_in.epoch = 0U;
    fp_in.geometry = {316U, 304U, 0.05, -6.33259, -1.33278, 0.0, "map"};
    fp_in.robot_position = robot_pos;
    fp_in.robot_heading_rad = heading_rad;
    fp_in.robot_heading_valid = heading_valid;
    for (std::size_t cid = 1U; cid <= m; ++cid) {
      // Raw V6.2 trace did not record per-candidate source_index for all M candidates;
      // local candidate_id is 1..M (0-based slot cid-1).
      fp_in.candidates.push_back({cid - 1U, cand_pts[cid - 1U]});
    }

    const bool had_content_update =
      t_json.at("matrix_query_status").get<std::string>() == "ROLLING_PLANNER_MATRIX";
    std::size_t probe_tick = 0U;
    auto validity_probe = [&]() {
        ++probe_tick;
        RollingDecisionValidity v;
        v.frozen_geometry = fp_in.geometry;
        v.current_geometry = fp_in.geometry;
        v.frozen_content_version = 1U;
        v.current_content_version = (had_content_update && probe_tick > 2U) ? 2U : 1U;
        return v;
      };

    FullPlancostConfig fp_cfg;
    fp_cfg.planning_horizon = 3U;  // V6.4 production K_max = 3
    fp_cfg.relative_cost_slack = 0.10;
    fp_cfg.orientation_weight = 0.20;
    fp_cfg.mode = FullPlancostMode::DISTANCE_AND_DIRECTION;

    auto replay_query = [&](std::size_t s, std::size_t t, const FullPlancostInput &) {
        const auto found = edge_results.find({s, t});
        assert(found != edge_results.end());
        return found->second;
      };

    const auto t_v64_0 = std::chrono::steady_clock::now();
    const auto v64_res = run_full_plancost(fp_in, fp_cfg, replay_query, validity_probe);
    const double v64_wall_us = std::chrono::duration<double, std::micro>(
      std::chrono::steady_clock::now() - t_v64_0).count();

    // Independent permutation enumeration for k = 1..m
    nlohmann::json exhaustive_layers = nlohmann::json::object();
    std::vector<std::size_t> feasible_counts_4321;
    for (std::size_t k = m; k > 0U; --k) {
      const auto ex = enumerate_exact_k(raw_matrix, k);
      exhaustive_layers[std::to_string(k)] = {
        {"feasible_sequence_count", ex.feasible_count},
        {"minimum_cost_m", std::isfinite(ex.min_cost) ? nlohmann::json(ex.min_cost) : nlohmann::json(nullptr)}
      };
      feasible_counts_4321.push_back(ex.feasible_count);
    }

    std::vector<Point2d> all_pts;
    all_pts.push_back(robot_pos);
    for (const auto & p : cand_pts) {all_pts.push_back(p);}

    const auto fixed_4_8 = eval_fixed_horizon_reference(
      raw_matrix, all_pts, heading_valid, heading_rad, 8U);
    const auto fixed_4_3 = eval_fixed_horizon_reference(
      raw_matrix, all_pts, heading_valid, heading_rad, 3U);

    // Check historical 4/8 reproduction on recorded Run 86209 output!
    assert(fixed_4_8.at("feasible").get<bool>() ==
      (d_json.at("full_plancost_status").get<int>() == 1));
    if (d_json.at("full_plancost_status").get<int>() == 1) {
      assert(fixed_4_8.at("selected_sequence") == t_json.at("selected_sequence"));
    }

    // Mandatory assertions for D14 and D15
    if (dec_id == 14 || dec_id == 15) {
      assert(m == 4U);
      assert(finite_count == 7U);
      assert(trusted_unreach_count == 9U);
      assert((feasible_counts_4321 == std::vector<std::size_t>{0U, 0U, 3U, 4U}));
      assert(fixed_4_8.at("feasible").get<bool>() == false);
      assert(fixed_4_3.at("feasible").get<bool>() == false);

      assert(v64_res.status == FullPlancostDecisionStatus::DECISION_SELECTED);
      assert(v64_res.configured_horizon == 3U);
      assert(v64_res.batch_horizon_cap == 3U);
      assert(v64_res.effective_horizon == 2U);
      assert(v64_res.solved_horizon == std::optional<std::size_t>(2U));
      assert(!v64_res.horizon_clamped_by_candidate_count);
      assert(v64_res.horizon_shortened_by_infeasibility);
      assert(v64_res.horizon_shortening_reason == "EXACT_H_INFEASIBLE_SHORTENED_TO_MAX_FEASIBLE_K");
      assert(v64_res.horizon_attempts.size() == 2U);
      assert(v64_res.horizon_attempts[0].horizon == 3U && !v64_res.horizon_attempts[0].feasible);
      assert(v64_res.horizon_attempts[1].horizon == 2U && v64_res.horizon_attempts[1].feasible);
      assert(v64_res.selected_first == 1U);
      assert((v64_res.selected_sequence == std::vector<std::size_t>{1U, 2U}));

      // Verify only local candidate 1 is feasible at k*=2 (unique feasible first target ->
      // DA/Direction does NOT alter pure DP choice!)
      std::size_t feasible_first_count_at_k2 = 0U;
      for (const auto & s : v64_res.solved_layer_first_targets) {
        if (s.feasible_at_solved_horizon) {++feasible_first_count_at_k2;}
      }
      assert(feasible_first_count_at_k2 == 1U);

      const double seq_len = raw_matrix(0U, 1U) + raw_matrix(1U, 2U);
      if (dec_id == 14) {
        assert(batch_id == 24U);
        assert(std::abs(seq_len - 6.46970) < 1.0e-5);
        assert(std::abs(v64_res.competition->costs[1U] - 6.46970) < 1.0e-5);
      } else {
        assert(batch_id == 25U);
        assert(std::abs(seq_len - 6.44636) < 1.0e-5);
        assert(std::abs(v64_res.competition->costs[1U] - 6.44636) < 1.0e-5);
      }
    } else {
      // D01, D05, D07, D10, D13 all have feasible exact-3 sequences, so fixed 4/3 and V6.4 agree!
      assert(fixed_4_3.at("feasible").get<bool>() == true);
      assert(v64_res.status == FullPlancostDecisionStatus::DECISION_SELECTED);
      assert(v64_res.effective_horizon == 3U);
      assert(v64_res.solved_horizon == std::optional<std::size_t>(3U));
      assert(!v64_res.horizon_shortened_by_infeasibility);
      assert(v64_res.selected_first == fixed_4_3.at("selected_first").get<std::size_t>());
      assert(v64_res.selected_sequence ==
        fixed_4_3.at("selected_sequence").get<std::vector<std::size_t>>());
    }

    double v64_cost = 0.0;
    std::size_t cur = 0U;
    for (std::size_t nxt : v64_res.selected_sequence) {
      v64_cost += raw_matrix(cur, nxt);
      cur = nxt;
    }

    // Extract external planner wall-span from currency_diagnostics steady offsets
    double planner_currency_span_ms = 0.0;
    const auto & cdiag = t_json.at("currency_diagnostics");
    if (cdiag.size() >= 2U) {
      const auto first_ns = cdiag.front().at("steady_offset_from_freeze_ns").get<std::int64_t>();
      const auto last_ns = cdiag.back().at("steady_offset_from_freeze_ns").get<std::int64_t>();
      planner_currency_span_ms = static_cast<double>(last_ns - first_ns) / 1.0e6;
    }

    nlohmann::json attempts_json = nlohmann::json::array();
    for (const auto & att : v64_res.horizon_attempts) {
      nlohmann::json fc = nlohmann::json::array();
      for (double c : att.first_target_costs) {
        fc.push_back(std::isfinite(c) ? nlohmann::json(c) : nlohmann::json(nullptr));
      }
      attempts_json.push_back({
        {"horizon", att.horizon},
        {"feasible", att.feasible},
        {"minimum_cost_m", std::isfinite(att.minimum_cost) ? nlohmann::json(att.minimum_cost) : nlohmann::json(nullptr)},
        {"first_target_costs_m", fc},
        {"dp_duration_ms", att.dp_duration_ms}
      });
    }

    std::size_t new_inband_missing_dir_count = 0U;
    if (dec_id != 14 && dec_id != 15 && heading_valid) {
      std::map<std::size_t, bool> had_recorded_dir;
      for (const auto & sc : t_json.at("first_goal_scores")) {
        if (sc.at("in_cost_band").get<bool>() && !sc.at("direction_cos").is_null()) {
          had_recorded_dir[sc.at("first").get<std::size_t>()] = true;
        }
      }
      for (const auto & s : v64_res.solved_layer_first_targets) {
        if (s.in_cost_band && !had_recorded_dir[s.first]) {
          ++new_inband_missing_dir_count;
        }
      }
    }
    const bool real_first_target_determinable =
      (dec_id == 14 || dec_id == 15) ? true :
      (new_inband_missing_dir_count == 0U &&
       std::count_if(v64_res.solved_layer_first_targets.begin(),
         v64_res.solved_layer_first_targets.end(),
         [](const auto & x) {return x.in_cost_band;}) <= 1);

    replay_report["resolved_rounds"].push_back({
      {"decision_id", dec_id},
      {"batch_id", batch_id},
      {"decision_json_sha256", d_sha},
      {"traces_json_sha256", t_sha},
      {"candidate_count_m", m},
      {"finite_relation_count", finite_count},
      {"trusted_unreachable_relation_count", trusted_unreach_count},
      {"order_based_pairing_limitation", "query_trace_and_query_diagnostics_paired_by_index_and_query_id_sequence_only"},
      {"identity_and_cleanup_in_replay", "SIMULATED_REPLAY_INPUT_ONLY_NOT_REAL_PROOF"},
      {"new_inband_missing_direction_count", new_inband_missing_dir_count},
      {"real_first_target_determinable", real_first_target_determinable},
      {"historical_selected_source_index",
        d_json.at("full_plancost_status").get<int>() == 1 ?
        nlohmann::json(d_json.at("selected_source_index")) : nlohmann::json(nullptr)},
      {"unselected_candidate_source_index_in_raw_json", "NOT_SERIALIZED_IN_V6_2_RAW_TRACE"},
      {"coordinate_provenance", coord_provenance},
      {"external_planner_currency_span_ms", planner_currency_span_ms},
      {"per_query_planner_timestamps_in_raw_trace", "NULL_NOT_RECORDED_IN_V6_2"},
      {"exhaustive_layers_by_k", exhaustive_layers},
      {"fixed_min_8_m_reference", fixed_4_8},
      {"fixed_min_3_m_reference", fixed_4_3},
      {"v64_max_feasible_exact_k_3", {
        {"status", to_string(v64_res.status)},
        {"matrix_status", v64_res.matrix_status},
        {"horizon_policy", v64_res.horizon_policy},
        {"configured_horizon", v64_res.configured_horizon},
        {"batch_horizon_cap", v64_res.batch_horizon_cap},
        {"solved_horizon", v64_res.solved_horizon.has_value() ?
          nlohmann::json(*v64_res.solved_horizon) : nlohmann::json(nullptr)},
        {"effective_horizon", v64_res.effective_horizon},
        {"horizon_clamped_by_candidate_count", v64_res.horizon_clamped_by_candidate_count},
        {"horizon_shortened_by_infeasibility", v64_res.horizon_shortened_by_infeasibility},
        {"horizon_shortening_reason", v64_res.horizon_shortening_reason},
        {"selected_first_local_id", v64_res.selected_first},
        {"selected_sequence_local_ids", v64_res.selected_sequence},
        {"display_path_from_robot", [&]() {
            std::ostringstream s;
            s << "0";
            for (std::size_t id : v64_res.selected_sequence) {s << "->" << id;}
            return s.str();
          }()},
        {"selected_sequence_cost_m", v64_cost},
        {"unique_feasible_first_target_at_solved_layer",
          std::count_if(v64_res.solved_layer_first_targets.begin(),
            v64_res.solved_layer_first_targets.end(),
            [](const auto & x) {return x.feasible_at_solved_horizon;}) == 1},
        {"dp_solve_calls", v64_res.dp_solve_calls},
        {"dp_compute_time_ms", v64_res.dp_compute_time_ms},
        {"full_plancost_wall_time_us", v64_wall_us},
        {"horizon_attempts", attempts_json}
      }},
      {"directed_relations", (dec_id == 14 || dec_id == 15) ? edge_table : nlohmann::json("OMITTED_SEE_RAW_TRACE")}
    });
  }

  assert(resolved_count == 7U);
  assert(discarded_round_count == 8U);
  assert(total_discarded_queries == 41U);

  replay_report["summary"] = {
    {"total_decisions_in_run_86209", 15U},
    {"resolved_complete_matrix_rounds", resolved_count},
    {"partial_or_rebuild_discarded_rounds", discarded_round_count},
    {"total_discarded_queries_in_rebuild_rounds", total_discarded_queries},
    {"important_interpretation_notes", {
      "D15 (batch=25) in Run 86209 was triggered ONLY because historical 4/8 failed on D14 (batch=24); D15 is NOT a real causal successor state of executing D14's V6.4 goal.",
      "Offline replay proves solver feasibility and sequence validity on D14 and D15 raw directed matrices, NOT live NavigateToPose success, higher ROI coverage, or resolution of NavfnPlanner error_code=208 when planning from intermediate frontier starts 2, 3, 4."
    }}
  };

  const char * export_dir = std::getenv("TAG_CH2_V6_4_EXPORT_DIR");
  if (export_dir != nullptr && !std::string(export_dir).empty()) {
    const std::filesystem::path dir(export_dir);
    std::filesystem::create_directories(dir);
    std::ofstream out(dir / "TAG_CH2_V6_4_RUN_86209_OFFLINE_REPLAY.json",
      std::ios::out | std::ios::trunc);
    out << replay_report.dump(2) << "\n";
  }
}

void test_replay_loader_negative_counterexamples()
{
  // 1) Missing episode directory must throw explicitly (never skip as PASS)
  bool caught_missing_dir = false;
  try {
    test_section5_run_86209_offline_replay("/tmp/nonexistent_v64_episode_dir_xyz");
  } catch (const std::runtime_error & e) {
    caught_missing_dir = std::string(e.what()).find("REPLAY_EPISODE_DIR_MISSING") != std::string::npos;
  }
  assert(caught_missing_dir);

  // 2) Edge validation counterexamples: duplicate edge, misaligned query_id, untrusted failure
  nlohmann::json qt = nlohmann::json::array();
  nlohmann::json qd = nlohmann::json::array();
  for (std::size_t idx = 0U; idx < 4U; ++idx) {
    const std::size_t s = (idx < 2U) ? 0U : (idx == 2U ? 1U : 2U);
    const std::size_t t = (idx < 2U) ? (idx + 1U) : (idx == 2U ? 2U : 1U);
    qt.push_back({
      {"decision_id", 1}, {"source", s}, {"target", t}, {"submitted", true},
      {"admission_accepted", true}, {"physical_path_length_m", 2.0},
      {"stop_or_failure_reason", "OK"}
    });
    qd.push_back({
      {"query_id", idx + 1U}, {"status_name", "SUCCESS"}, {"planner_error_code", 0},
      {"raw_action_terminal", "SUCCEEDED"}, {"action_terminal_confirmed", true},
      {"cleanup", "NOT_REQUIRED"}
    });
  }
  // Valid baseline passes
  const auto ok = parse_and_validate_replay_edges(1, 1U, "s", 2U, qt, qd);
  assert(ok.finite_count == 4U);

  // Paired positive 208 trusted-unreachable test (admission_accepted=true, cleanup=NOT_REQUIRED)
  {
    auto qt_208 = qt;
    auto qd_208 = qd;
    qt_208[2]["admission_accepted"] = true;
    qt_208[2]["physical_path_length_m"] = nullptr;
    qd_208[2]["status_name"] = "NO_VALID_PATH";
    qd_208[2]["planner_error_code"] = 208;
    qd_208[2]["raw_action_terminal"] = "ABORTED";
    qd_208[2]["cleanup"] = "NOT_REQUIRED";
    const auto parsed_208 = parse_and_validate_replay_edges(1, 1U, "s", 2U, qt_208, qd_208);
    assert(parsed_208.finite_count == 3U);
    assert(parsed_208.trusted_unreach_count == 1U);
    assert(!std::isfinite(parsed_208.matrix(1U, 2U)));

    // Negative counterexample: flip ONLY admission_accepted to false on the exact same 208 record
    auto qt_208_unadmitted = qt_208;
    qt_208_unadmitted[2]["admission_accepted"] = false;
    bool caught_unadmitted = false;
    try {
      (void)parse_and_validate_replay_edges(1, 1U, "s", 2U, qt_208_unadmitted, qd_208);
    } catch (const std::runtime_error & e) {
      caught_unadmitted = std::string(e.what()) == "REPLAY_UNTRUSTED_208_NOT_ADMITTED";
    }
    assert(caught_unadmitted);

    // Negative counterexample: flip ONLY cleanup to UNCONFIRMED on the 208 record
    auto qd_208_bad_cleanup = qd_208;
    qd_208_bad_cleanup[2]["cleanup"] = "UNCONFIRMED";
    bool caught_bad_cleanup = false;
    try {
      (void)parse_and_validate_replay_edges(1, 1U, "s", 2U, qt_208, qd_208_bad_cleanup);
    } catch (const std::runtime_error & e) {
      caught_bad_cleanup = std::string(e.what()) == "REPLAY_UNCONFIRMED_CLEANUP_ON_208";
    }
    assert(caught_bad_cleanup);
  }

  // Isolated temp directory counterexamples for missing file and SHA-256 corruption
  {
    const std::filesystem::path tmp_dir =
      std::filesystem::temp_directory_path() / "tag_ch2_v6_4_replay_neg_test";
    std::error_code ec;
    std::filesystem::remove_all(tmp_dir, ec);
    std::filesystem::create_directories(tmp_dir);

    // A) Missing required file (decision_14.json absent)
    for (const char * fname : {
        "decision_14_traces.json", "decision_15.json",
        "decision_15_traces.json", "frontier_explorer.log", "benchmark.log"})
    {
      std::ofstream(tmp_dir / fname) << "placeholder\n";
    }
    bool caught_missing_file = false;
    try {
      test_section5_run_86209_offline_replay(tmp_dir);
    } catch (const std::runtime_error & e) {
      caught_missing_file =
        std::string(e.what()).find("REPLAY_FILE_MISSING:decision_14.json") != std::string::npos;
    }
    assert(caught_missing_file);

    // B) All 6 files present, but SHA-256 corrupted
    std::ofstream(tmp_dir / "decision_14.json") << "{\"corrupted\": true}\n";
    bool caught_sha_mismatch = false;
    try {
      test_section5_run_86209_offline_replay(tmp_dir);
    } catch (const std::runtime_error & e) {
      caught_sha_mismatch = std::string(e.what()) == "REPLAY_RAW_SHA256_MISMATCH";
    }
    assert(caught_sha_mismatch);

    std::filesystem::remove_all(tmp_dir, ec);
  }

  // Duplicate edge
  {
    auto qt_dup = qt;
    qt_dup[3]["source"] = 1U;
    qt_dup[3]["target"] = 2U;
    bool caught = false;
    try {
      (void)parse_and_validate_replay_edges(1, 1U, "s", 2U, qt_dup, qd);
    } catch (const std::runtime_error & e) {
      caught = std::string(e.what()) == "REPLAY_DUPLICATE_EDGE";
    }
    assert(caught);
  }
  // Misaligned query_id
  {
    auto qd_mis = qd;
    qd_mis[2]["query_id"] = 99U;
    bool caught = false;
    try {
      (void)parse_and_validate_replay_edges(1, 1U, "s", 2U, qt, qd_mis);
    } catch (const std::runtime_error & e) {
      caught = std::string(e.what()) == "REPLAY_QUERY_ID_ORDER_MISALIGNMENT";
    }
    assert(caught);
  }
  // Untrusted failure (e.g. TIMEOUT or error_code != 208)
  {
    auto qt_fail = qt;
    auto qd_fail = qd;
    qt_fail[1]["admission_accepted"] = false;
    qt_fail[1]["physical_path_length_m"] = nullptr;
    qd_fail[1]["status_name"] = "TIMEOUT";
    qd_fail[1]["raw_action_terminal"] = "ABORTED";
    bool caught = false;
    try {
      (void)parse_and_validate_replay_edges(1, 1U, "s", 2U, qt_fail, qd_fail);
    } catch (const std::runtime_error & e) {
      caught = std::string(e.what()) == "REPLAY_UNTRUSTED_OR_UNKNOWN_FAILURE";
    }
    assert(caught);
  }
}

// Independent 3! enumeration for each directed graph. Coordinates are in map metres.
// Only the external transport is simulated. Publish real ROS requests and read both files.
void test_v68_node(const std::string & mode, const std::filesystem::path & tmp_dir)
{
  std::filesystem::create_directories(tmp_dir);
  auto transport = std::make_shared<V64MatrixTransport>();
  tag_ch2_test_set_planner_transport_factory([transport]() {return transport;});
  rclcpp::NodeOptions opts;
  opts.parameter_overrides({
    rclcpp::Parameter("use_sim_time", true),
    rclcpp::Parameter("required_source_revision", kRevision),
    rclcpp::Parameter("output_directory", tmp_dir.string()),
    rclcpp::Parameter("tag_ch2_selection_strategy", mode),
    rclcpp::Parameter("query_budget", 16), rclcpp::Parameter("episode_query_budget", 450),
    rclcpp::Parameter("full_plancost_episode_query_budget", 2400),
    rclcpp::Parameter("full_plancost_max_decision_requests", 150),
    rclcpp::Parameter("dp_budget", 32),
    rclcpp::Parameter("max_candidates", 4), rclcpp::Parameter("planning_horizon", 3),
    rclcpp::Parameter("distance_weight", 1.0), rclcpp::Parameter("sensor_range_m", 0.0),
    rclcpp::Parameter("gain_exponent", 0.0), rclcpp::Parameter("candidate_gain_exponent", 0.0),
    rclcpp::Parameter("relative_cost_slack", 0.10), rclcpp::Parameter("orientation_weight", 0.20)});
  auto node = tag_ch2_test_make_online_decision_node(opts);
  assert(node->get_parameter("tag_ch2_selection_strategy").as_string() == mode);
  auto client = std::make_shared<rclcpp::Node>("v68_offline_client");
  auto qos = rclcpp::QoS(10).reliable().durability_volatile();
  auto req_pub = client->create_publisher<RequestMsg>("/explore/tag_ch2/decision_request", qos);
  auto batch_pub = client->create_publisher<BatchMsg>("/explore/tag_ch2/frontier_batch", qos);
  auto clock_pub = client->create_publisher<rosgraph_msgs::msg::Clock>("/clock", rclcpp::ClockQoS());
  auto occ = client->create_publisher<nav_msgs::msg::OccupancyGrid>(
    "/map", rclcpp::QoS(10).reliable().transient_local());
  auto cost = client->create_publisher<nav2_msgs::msg::Costmap>(
    "/global_costmap/costmap_raw", rclcpp::QoS(10).reliable());
  std::vector<ResultMsg> results;
  auto sub = client->create_subscription<ResultMsg>("/explore/tag_ch2/decision_result", qos,
    [&](ResultMsg::ConstSharedPtr r) {results.push_back(*r);});
  rclcpp::executors::SingleThreadedExecutor exec;
  exec.add_node(node);
  exec.add_node(client);
  rosgraph_msgs::msg::Clock clock;
  clock.clock.sec = 10;
  auto tick = [&]() {
      clock_pub->publish(clock);
      exec.spin_some(5ms);
      std::this_thread::sleep_for(5ms);
    };
  for (int i = 0; i < 200 && (!req_pub->get_subscription_count() ||
    !batch_pub->get_subscription_count() || !cost->get_subscription_count() ||
    !occ->get_subscription_count() || !sub->get_publisher_count() ||
    node->get_clock()->now().seconds() < 9.5); ++i) {tick();}
  occ->publish(make_occ());
  cost->publish(make_cost());
  for (int i = 0; i < 10; ++i) {tick();}

  const double xs[] = {4.96, 5., 5.04, 5.04, 5.04};
  for (std::size_t round = 0; round < 5; ++round) {
    const auto id = round + 1;
    const std::size_t m = round == 4 ? 1 : 3;
    const Point2d points[] = {{xs[round],5.}, {3.8,5.}, {5.,6.4}, {6.6,5.}};
    auto batch = make_batch(m, id);
    batch.robot_pose.position.x = points[0].x;
    batch.robot_pose.position.y = points[0].y;
    for (std::size_t i = 1; i <= m; ++i) {
      auto & c = batch.candidates.at(i - 1);
      c.centroid.x = points[i].x;
      c.centroid.y = points[i].y;
      c.goal_point = c.center_point = c.centroid;
    }
    using Matrix = std::vector<std::vector<double>>;
    Matrix graph = {{0,4.17,4.18,4.22},{0,0,3.77,3.89},{0,4.50,0,5.22},{0,5.19,4.13,0}};
    if (round == 2) {
      graph = {{0,3.73,4.45,4.21},{0,0,5.18,4.61},{0,4.44,0,3.88},{0,5.38,5.57,0}};
    }
    if (round >= 3) {graph.assign(4, std::vector<double>(4, 4.));}
    std::vector<std::uint32_t> order(m);
    std::iota(order.begin(), order.end(), 0U);
    std::vector<std::vector<std::uint32_t>> paths(m);
    std::vector<double> best(m, 1e6);
    do {
      double sum = 0;
      std::size_t prev = 0;
      for (auto j : order) {sum += graph[prev][j+1]; prev = j+1;}
      if (sum < best[order[0]]) {best[order[0]] = sum; paths[order[0]] = order;}
    } while (std::next_permutation(order.begin(), order.end()));
    const auto cap = 1.10 * *std::min_element(best.begin(), best.end());
    double scale = 1.;
    for (std::size_t i = 0; i < m; ++i) {
      if (best[i] <= cap) {scale = std::max(scale, graph[0][i+1]);}
    }
    const bool moving = round == 1 || round == 2;
    std::size_t first = 0;
    double winner = -1e6;
    std::vector<double> expected_scores(m);
    for (std::size_t i = 0; i < m; ++i) {
      if (best[i] > cap) {continue;}
      const auto j = i+1;
      const double dx = points[j].x - points[0].x;
      const double dir = moving ? dx / std::hypot(dx,points[j].y-5.) : 0.;
      double outgoing = 0.;
      for (std::size_t other = 1; other <= m; ++other) {
        if (other != j) {outgoing += graph[j][other];}
      }
      const double da = m == 1 ? 0. : (outgoing / (m - 1) - graph[0][j]) / scale;
      const double score = mode == "FULL_PLANCOST_DP_V1" ? -best[i] :
        mode == "FULL_PLANCOST_DA_V1" ? da :
        mode == "FULL_PLANCOST_DIRECTION_V1" ? dir : da + 0.2*dir;
      expected_scores[i] = score;
      if (score > winner || (score == winner && best[i] < best[first])) {
        first = i;
        winner = score;
      }
    }
    auto index = [&](const Point2d & p) {
        for (std::size_t i=0; i<=m; ++i) {
          if (std::hypot(p.x-points[i].x,p.y-points[i].y)<1e-6) {return i;}
        }
        throw std::runtime_error("unexpected query endpoint");
      };
    const auto prior = transport->sent_count.load();
    transport->edge_fn = [&](const PlannerQueryRequest & req) {
        const auto a = index(req.start.position), b = index(req.goal.position);
        assert(b != 0 && a != b);
        return graph.at(a).at(b);
      };
    batch_pub->publish(batch);
    for (int i=0; i<4; ++i) {tick();}
    req_pub->publish(make_request(batch,id));
    const auto deadline = std::chrono::steady_clock::now()+4s;
    while (results.size() < id && std::chrono::steady_clock::now()<deadline) {tick();}
    assert(results.size() == id);
    const auto & res = results.back();
    std::cerr << mode << " case=" << id << " expected=" << first << " actual="
              << res.selected_source_index << " reason=" << res.reason << std::endl;
    assert(res.status == ResultMsg::STATUS_ONLINE_SELECTED);
    assert(res.decision_id == id && res.batch_id == id && res.session_id == batch.session_id);
    assert(res.submitted_queries == m*m && transport->sent_count.load()-prior == m*m);
    assert(res.selected_source_index == first && res.selected_sequence == paths[first]);
    nlohmann::json audit, trace;
    const auto prefix = "decision_"+std::to_string(id);
    std::ifstream(tmp_dir/(prefix+".json")) >> audit;
    std::ifstream(tmp_dir/(prefix+"_traces.json")) >> trace;
    for (const auto * record : {&audit,&trace}) {
      assert(record->at("selection_strategy") == mode && record->at("solved_horizon") == m);
      assert(record->at("decision_id") == id && record->at("candidate_count") == m);
    }
    assert(audit.at("selected_sequence_source_indices") == paths[first]);
    assert(trace.at("motion_heading_valid") == moving);
    assert(trace.at("horizon_attempts").size() == 1);
    assert(trace.at("resolved_relation_count") == m*m);
    assert(trace.at("selected_sequence").size() == m);
    for (std::size_t i=0; i<m; ++i) {
      if (mode != "FULL_PLANCOST_DP_V1") {
        const auto & item = trace.at("first_goal_scores").at(i);
        assert(item.at("first") == i + 1 && item.at("in_cost_band") == (best[i] <= cap));
        if (best[i] <= cap) {
          assert(std::abs(item.at("combined_score").get<double>() - expected_scores[i]) < 1e-5);
        } else {
          assert(item.at("combined_score").is_null());
        }
      }
      assert(trace.at("frozen_candidates")[i].at("source_index") == i);
      assert(trace.at("selected_sequence")[i] == paths[first][i]+1);
      const auto & f = trace.at("horizon_attempts")[0].at("first_target_costs")[i];
      assert(f.at("first") == i+1 && std::abs(f.at("cost").get<double>()-best[i]) < 1e-5);
    }
    std::set<std::pair<std::size_t,std::size_t>> seen;
    for (const auto & q : trace.at("query_trace")) {
      auto a = q.at("source").get<std::size_t>(), b = q.at("target").get<std::size_t>();
      assert(a<=m && b>=1 && b<=m && a!=b && seen.emplace(a,b).second);
      assert(q.at("admission_accepted") == true && q.at("submitted") == true);
      assert(std::abs(q.at("cost_after").get<double>()-graph[a][b])<1e-5);
      assert(std::abs(q.at("physical_path_length_m").get<double>()-graph[a][b])<1e-5);
    }
    assert(seen.size() == m*m);
    std::cout << "V68_NODE " << mode << " " << id << " "
              << nlohmann::json(paths[first]) << " " << nlohmann::json(res.selected_sequence)
              << " " << seen.size() << std::endl;
  }
  tag_ch2_test_set_planner_transport_factory({});
}

}  // namespace

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  if (argc == 4 && std::string(argv[1]) == "--v68") {
    test_v68_node(argv[2], argv[3]);
    rclcpp::shutdown();
    return 0;
  }
  std::optional<std::filesystem::path> replay_dir;
  for (int i = 1; i < argc; ++i) {
    if (std::string(argv[i]) == "--replay") {
      if (i + 1 >= argc) {
        std::cerr << "Missing path after --replay\n";
        rclcpp::shutdown();
        return 2;
      }
      replay_dir = std::filesystem::path(argv[++i]);
    }
  }
  if (replay_dir.has_value()) {
    test_section5_run_86209_offline_replay(*replay_dir);
    rclcpp::shutdown();
    std::cout << "test_tag_ch2_v6_4_ros_and_replay (--replay): PASS\n";
    return 0;
  }
  test_group5_bridge_sequence_validation_and_counterexamples();
  test_group5_online_node_and_explorer_closed_loop_shortened_k2();
  test_replay_loader_negative_counterexamples();
  rclcpp::shutdown();
  std::cout << "test_tag_ch2_v6_4_ros_and_replay (regular): PASS\n";
  return 0;
}
