#include "tag_ch2_ros_adapter/tag_ch2_planner_action_executor.hpp"

#ifdef NDEBUG
#error "test_tag_ch2_v6_5_pre_truncation_logging must compile with NDEBUG undefined"
#endif

#include <atomic>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include <nlohmann/json.hpp>
#include <nav2_msgs/msg/costmap.hpp>
#include <nav_msgs/msg/occupancy_grid.hpp>
#include <rclcpp/rclcpp.hpp>
#include <rosgraph_msgs/msg/clock.hpp>

#include "frontier_exploration_ros2/frontier_candidate_export_ros.hpp"
#include "frontier_exploration_ros2/msg/tag_ch2_decision_request.hpp"
#include "frontier_exploration_ros2/msg/tag_ch2_decision_result.hpp"
#include "frontier_exploration_ros2/msg/tag_ch2_frontier_batch.hpp"

namespace tag_ch2::ros_adapter
{
std::function<void(std::size_t)> tag_ch2_test_before_currency_observation() {return {};}
std::function<void()> tag_ch2_test_before_initial_freeze() {return {};}
std::function<void(const std::shared_ptr<MapSnapshotStore> &)>
tag_ch2_test_before_initial_currency_observation() {return {};}
std::shared_ptr<rclcpp::Node> tag_ch2_test_make_online_decision_node(
  const rclcpp::NodeOptions & options);
void tag_ch2_test_set_planner_transport_factory(
  std::function<std::shared_ptr<PlannerActionTransport>()> factory);
void tag_ch2_test_set_before_finalize_publish(std::function<bool(std::uint64_t)> hook);
}  // namespace tag_ch2::ros_adapter

namespace
{
using namespace std::chrono_literals;
using namespace tag_ch2;
using namespace tag_ch2::ros_adapter;
using BatchMsg = frontier_exploration_ros2::msg::TagCh2FrontierBatch;
using CandMsg = frontier_exploration_ros2::msg::TagCh2FrontierCandidate;
using RequestMsg = frontier_exploration_ros2::msg::TagCh2DecisionRequest;
using ResultMsg = frontier_exploration_ros2::msg::TagCh2DecisionResult;

const std::string kRev(40U, 'e');

nav_msgs::msg::OccupancyGrid make_occ(std::uint32_t w = 200U, std::uint32_t h = 200U, std::int8_t v = 0)
{
  nav_msgs::msg::OccupancyGrid msg;
  msg.header.frame_id = "map";
  msg.header.stamp.sec = 10;
  msg.info.width = w;
  msg.info.height = h;
  msg.info.resolution = 0.05F;
  msg.info.origin.orientation.w = 1.0;
  msg.data.assign(static_cast<std::size_t>(w) * h, 0);
  msg.data.front() = v;
  return msg;
}

nav2_msgs::msg::Costmap make_cost(std::uint32_t w = 200U, std::uint32_t h = 200U, std::uint8_t v = 0U)
{
  nav2_msgs::msg::Costmap msg;
  msg.header.frame_id = "map";
  msg.header.stamp.sec = 10;
  msg.metadata.size_x = w;
  msg.metadata.size_y = h;
  msg.metadata.resolution = 0.05F;
  msg.metadata.origin.orientation.w = 1.0;
  msg.data.assign(static_cast<std::size_t>(w) * h, 0U);
  msg.data.front() = v;
  return msg;
}

CandMsg make_cand(
  std::uint32_t src_idx, double x, double y, std::int32_t size,
  bool has_goal = true, std::optional<Point2d> center_override = std::nullopt)
{
  CandMsg c;
  c.source_index = src_idx;
  c.pre_suppression_source_index = src_idx;
  c.centroid.x = x;
  c.centroid.y = y;
  c.center_point.x = center_override ? center_override->x : x;
  c.center_point.y = center_override ? center_override->y : y;
  c.has_goal_point = has_goal;
  if (has_goal) {
    c.goal_point.x = x;
    c.goal_point.y = y;
  }
  c.size = size;
  return c;
}

BatchMsg make_batch(std::uint64_t batch_id, const std::vector<CandMsg> & cands)
{
  BatchMsg b;
  b.header.frame_id = "map";
  b.header.stamp.sec = 10;
  b.schema_version = 2U;
  b.source_revision = kRev;
  b.source_kind = "MAIN_FRONTIER_EXPLORER_POST_SUPPRESSION";
  b.session_id = "v65-pretrunc-session";
  b.batch_id = batch_id;
  b.event_type = BatchMsg::EVENT_NORMAL_SELECTION;
  b.outcome = cands.empty() ? BatchMsg::OUTCOME_NO_CANDIDATES : BatchMsg::OUTCOME_CANDIDATES_AVAILABLE;
  b.suppression_filter_executed = true;
  b.suppression_enabled = true;
  b.suppression_runtime_active = true;
  b.candidates_before_suppression = static_cast<std::uint32_t>(cands.size());
  b.candidates_after_suppression = static_cast<std::uint32_t>(cands.size());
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
  b.candidates = cands;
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

class RecordingTransport final : public PlannerActionTransport
{
public:
  std::mutex mtx;
  std::vector<std::pair<Point2d, Point2d>> recorded_endpoints;
  std::function<void(std::size_t)> on_query_index;

  bool server_ready() const override {return true;}

  void send_goal(
    std::shared_ptr<const PlannerQueryRequest> request,
    std::uint64_t /*query_id*/,
    GoalResponseCallback on_goal_response,
    ResultCallback on_result) override
  {
    std::size_t idx = 0U;
    {
      std::lock_guard<std::mutex> lock(mtx);
      recorded_endpoints.emplace_back(request->start.position, request->goal.position);
      idx = recorded_endpoints.size();
    }
    if (on_query_index) {on_query_index(idx);}
    on_goal_response(true);
    PlannerExecutionResult ok;
    ok.status = PlannerExecutionStatus::SUCCESS;
    ok.raw_action_terminal = "SUCCEEDED";
    ok.planner_error_code = 0;
    ok.planner_message = "OK";
    ok.path_frame_id = request->start.frame_id;
    ok.path = {request->start.position, request->goal.position};
    on_result(std::move(ok));
  }

  void cancel_goal(std::uint64_t, CancelResponseCallback cb) override {cb(true);}
};

}  // namespace

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);

  const char * env_export = std::getenv("TAG_CH2_V6_5_EXPORT_DIR");
  const std::filesystem::path out_dir = (env_export != nullptr && !std::string(env_export).empty()) ?
    std::filesystem::path(env_export) :
    (std::filesystem::temp_directory_path() / "tag_ch2_v6_5_pre_truncation_test");
  std::error_code ec;
  std::filesystem::remove_all(out_dir, ec);
  std::filesystem::create_directories(out_dir);

  auto shared_transport = std::make_shared<RecordingTransport>();
  tag_ch2_test_set_planner_transport_factory([shared_transport]() {return shared_transport;});

  rclcpp::NodeOptions opts;
  opts.parameter_overrides({
    rclcpp::Parameter("use_sim_time", true),
    rclcpp::Parameter("run_id", 86501),
    rclcpp::Parameter("required_source_revision", kRev),
    rclcpp::Parameter("tag_ch2_selection_strategy", std::string("FULL_PLANCOST_DA_DIRECTION_V1")),
    rclcpp::Parameter("max_candidates", 4),
    rclcpp::Parameter("planning_horizon", 3),
    rclcpp::Parameter("distance_weight", 1.0),
    rclcpp::Parameter("gain_exponent", 0.0),
    rclcpp::Parameter("sensor_range_m", 0.0),
    rclcpp::Parameter("relative_cost_slack", 0.10),
    rclcpp::Parameter("orientation_weight", 0.20),
    rclcpp::Parameter("query_budget", 16),
    rclcpp::Parameter("full_plancost_episode_query_budget", 2400),
    rclcpp::Parameter("full_plancost_max_decision_requests", 150),
    rclcpp::Parameter("prepare_timeout_s", 0.25),
    rclcpp::Parameter("decision_cycle_duration_s", 5.0),
    rclcpp::Parameter("output_directory", out_dir.string())
  });

  auto decision_node = tag_ch2_test_make_online_decision_node(opts);
  auto harness = std::make_shared<rclcpp::Node>("v65_pre_truncation_harness");
  auto clock_pub = harness->create_publisher<rosgraph_msgs::msg::Clock>("/clock", rclcpp::QoS(10).best_effort());
  auto occ_pub = harness->create_publisher<nav_msgs::msg::OccupancyGrid>("/map", rclcpp::QoS(1).transient_local().reliable());
  auto cost_pub = harness->create_publisher<nav2_msgs::msg::Costmap>("/global_costmap/costmap_raw", rclcpp::QoS(1).transient_local().reliable());
  auto batch_pub = harness->create_publisher<BatchMsg>("/explore/tag_ch2/frontier_batch", 10);
  auto req_pub = harness->create_publisher<RequestMsg>("/explore/tag_ch2/decision_request", 10);

  std::mutex res_mtx;
  std::map<std::uint64_t, ResultMsg> results;
  auto res_sub = harness->create_subscription<ResultMsg>(
    "/explore/tag_ch2/decision_result", 10,
    [&](const ResultMsg::SharedPtr msg) {
      std::lock_guard<std::mutex> lock(res_mtx);
      results[msg->decision_id] = *msg;
    });

  rclcpp::executors::SingleThreadedExecutor exec;
  exec.add_node(decision_node);
  exec.add_node(harness);

  std::int64_t clock_ns = 10'000'000'000LL;
  auto publish_clock = [&]() {
      rosgraph_msgs::msg::Clock clk;
      clk.clock.sec = static_cast<std::int32_t>(clock_ns / 1'000'000'000LL);
      clk.clock.nanosec = static_cast<std::uint32_t>(clock_ns % 1'000'000'000LL);
      clock_pub->publish(clk);
    };

  auto spin_until = [&](auto pred, std::chrono::milliseconds timeout = 4000ms) {
      const auto deadline = std::chrono::steady_clock::now() + timeout;
      while (std::chrono::steady_clock::now() < deadline) {
        clock_ns += 1'000'000LL;
        publish_clock();
        exec.spin_some(10ms);
        if (pred()) {return true;}
        std::this_thread::sleep_for(5ms);
      }
      return pred();
    };

  publish_clock();
  occ_pub->publish(make_occ());
  cost_pub->publish(make_cost());
  for (int i = 0; i < 15; ++i) {
    publish_clock();
    exec.spin_some(10ms);
    std::this_thread::sleep_for(5ms);
  }

  auto dispatch_and_wait = [&](const BatchMsg & batch, std::uint64_t dec_id) -> ResultMsg {
      batch_pub->publish(batch);
      req_pub->publish(make_request(batch, dec_id));
      const bool got = spin_until([&]() {
        std::lock_guard<std::mutex> lock(res_mtx);
        return results.count(dec_id) > 0U;
      });
      assert(got);
      std::lock_guard<std::mutex> lock(res_mtx);
      return results.at(dec_id);
    };

  // Case 1: N = 6 valid (> 4) + 1 rejected invalid + center fallback + tied distance
  {
    shared_transport->recorded_endpoints.clear();
    const std::vector<CandMsg> cands = {
      make_cand(0U, 4.0, 1.5, 10),                                    // dist=2.5 (tie)
      make_cand(1U, 1.5, 4.0, 12),                                    // dist=2.5 (tie, x smaller -> ranks first!)
      make_cand(2U, 5.0, 1.5, 15),                                    // dist=3.5
      make_cand(3U, 5.5, 1.5, 8),                                     // dist=4.0
      make_cand(4U, 6.0, 1.5, 200, false, Point2d{6.0, 1.5}),         // CENTER_FALLBACK, dist=4.5 (truncated under alpha=0; top under alpha=0.5/1.0)
      make_cand(5U, 7.5, 1.5, 50),                                    // dist=6.0 (truncated)
      make_cand(6U, 999.0, 999.0, 5)                                  // outside map -> REJECTED
    };
    const auto r1 = dispatch_and_wait(make_batch(1U, cands), 1U);
    assert(r1.status == ResultMsg::STATUS_ONLINE_SELECTED);
    assert(r1.full_plancost_status == ResultMsg::FULL_STATUS_DECISION_SELECTED);
    assert(r1.selected_sequence.size() == 3U);
    assert(shared_transport->recorded_endpoints.size() == 16U);  // 4x4 queries, zero extra queries!

    nlohmann::json t1;
    std::ifstream(out_dir / "decision_1_traces.json") >> t1;
    const auto & pre = t1.at("candidate_pool_pre_truncation");
    assert(pre.at("schema") == "tag_ch2_candidate_pool_pre_truncation_v1");
    assert(pre.at("coverage_scope") == "ALGORITHM_PRE_TRUNCATION_AFTER_EXPLORER_SUPPRESSION");
    assert(pre.at("snapshot_status") == "AVAILABLE");
    assert(pre.at("run_id") == 86501);
    assert(pre.at("decision_id") == 1);
    assert(pre.at("batch_id") == 1);
    assert(pre.at("map_frame_id") == "map");
    assert(pre.at("received_count") == 7);
    assert(pre.at("rejected_count") == 1);
    assert(pre.at("valid_count_before_truncation_n") == 6);
    assert(pre.at("max_candidates_limit") == 4);
    assert(pre.at("pooled_count_m") == 4);
    assert(pre.at("truncated_count") == 2);
    assert(pre.at("truncation_applied") == true);

    const auto & valid = pre.at("valid_candidates");
    assert(valid.size() == 6U);
    // Independent recomputation of sorting order under distance (tie-break by representative_position.x):
    // rank 1: src 1 (1.5, 4.0, dist=2.5), rank 2: src 0 (4.0, 1.5, dist=2.5),
    // rank 3: src 2 (CENTER_FALLBACK, dist=3.5), rank 4: src 3 (dist=4.0),
    // rank 5: src 4 (dist=4.5, truncated), rank 6: src 5 (dist=6.0, truncated)
    const std::vector<std::uint32_t> expected_order = {1U, 0U, 2U, 3U, 4U, 5U};
    for (std::size_t i = 0U; i < 6U; ++i) {
      assert(valid[i].at("source_index") == expected_order[i]);
      assert(valid[i].at("sorted_rank") == i + 1U);
      if (i < 4U) {
        assert(valid[i].at("admitted_to_pool") == true);
        assert(valid[i].at("pooled_candidate_id") == i + 1U);
        assert(valid[i].at("exclusion_reason") == "NONE");
        // Must match legacy frozen_candidates 1-for-1!
        assert(t1.at("frozen_candidates")[i].at("candidate_id") == i + 1U);
        assert(t1.at("frozen_candidates")[i].at("source_index") == expected_order[i]);
      } else {
        assert(valid[i].at("admitted_to_pool") == false);
        assert(valid[i].at("pooled_candidate_id").is_null());
        assert(valid[i].at("exclusion_reason") == "TRUNCATED_BY_MAX_CANDIDATES");
      }
    }
    assert(valid[4].at("representative_position_source") == "CENTER_FALLBACK");
    assert(valid[4].at("goal_point").at("present") == false);

    const auto & rej = pre.at("rejected_candidates");
    assert(rej.size() == 1U);
    assert(rej[0].at("source_index") == 6U);
    assert(rej[0].at("rejection_reason") == "INVALID_POSITION");
    assert(rej[0].at("goal_validation") == "OUTSIDE_MAP");

    // Verify all 16 planner query goal endpoints belong exclusively to the 4 admitted pooled candidates!
    std::set<std::pair<int, int>> admitted_pts;
    for (std::size_t i = 0U; i < 4U; ++i) {
      admitted_pts.insert({
        static_cast<int>(std::llround(valid[i].at("representative_position").at("x").get<double>() * 100)),
        static_cast<int>(std::llround(valid[i].at("representative_position").at("y").get<double>() * 100))
      });
    }
    for (const auto & [s_pt, g_pt] : shared_transport->recorded_endpoints) {
      const std::pair<int, int> gp{
        static_cast<int>(std::llround(g_pt.x * 100)),
        static_cast<int>(std::llround(g_pt.y * 100))
      };
      assert(admitted_pts.count(gp) == 1U);
    }
  }

  // Case 2: Exactly N == 4 valid candidates -> truncation_applied == false
  {
    shared_transport->recorded_endpoints.clear();
    const std::vector<CandMsg> cands = {
      make_cand(0U, 3.0, 1.5, 10),
      make_cand(1U, 4.0, 1.5, 50),
      make_cand(2U, 5.0, 1.5, 10),
      make_cand(3U, 6.0, 1.5, 10)
    };
    const auto r2 = dispatch_and_wait(make_batch(2U, cands), 2U);
    assert(r2.status == ResultMsg::STATUS_ONLINE_SELECTED);
    assert(shared_transport->recorded_endpoints.size() == 16U);
    nlohmann::json t2;
    std::ifstream(out_dir / "decision_2_traces.json") >> t2;
    const auto & pre = t2.at("candidate_pool_pre_truncation");
    assert(pre.at("snapshot_status") == "AVAILABLE");
    assert(pre.at("valid_count_before_truncation_n") == 4);
    assert(pre.at("pooled_count_m") == 4);
    assert(pre.at("truncated_count") == 0);
    assert(pre.at("truncation_applied") == false);
  }

  // Case 3: N = 2 (< 4) -> truncation_applied == false, 4 planner queries, solved_horizon == 2
  {
    shared_transport->recorded_endpoints.clear();
    const std::vector<CandMsg> cands = {
      make_cand(0U, 3.0, 1.5, 10),
      make_cand(1U, 4.5, 1.5, 20)
    };
    const auto r3 = dispatch_and_wait(make_batch(3U, cands), 3U);
    assert(r3.status == ResultMsg::STATUS_ONLINE_SELECTED);
    assert(r3.selected_sequence.size() == 2U);
    assert(shared_transport->recorded_endpoints.size() == 4U);
    nlohmann::json t3;
    std::ifstream(out_dir / "decision_3_traces.json") >> t3;
    const auto & pre = t3.at("candidate_pool_pre_truncation");
    assert(pre.at("snapshot_status") == "AVAILABLE");
    assert(pre.at("valid_count_before_truncation_n") == 2);
    assert(pre.at("pooled_count_m") == 2);
    assert(pre.at("truncated_count") == 0);
    assert(pre.at("truncation_applied") == false);
  }

  // Case 4: EMPTY_POOL (all candidates rejected outside map) -> snapshot_status == "EMPTY_POOL"
  {
    const std::vector<CandMsg> cands = {
      make_cand(0U, 999.0, 999.0, 5),
      make_cand(1U, -999.0, -999.0, 6)
    };
    const auto r4 = dispatch_and_wait(make_batch(4U, cands), 4U);
    assert(r4.status == ResultMsg::STATUS_NO_VALID_DECISION);
    nlohmann::json a4;
    std::ifstream(out_dir / "decision_4.json") >> a4;
    const auto & pre = a4.at("candidate_pool_pre_truncation");
    assert(pre.at("snapshot_status") == "EMPTY_POOL");
    assert(pre.at("received_count") == 2);
    assert(pre.at("rejected_count") == 2);
    assert(pre.at("valid_count_before_truncation_n") == 0);
    assert(pre.at("pooled_count_m") == 0);
    assert(pre.at("rejected_candidates").size() == 2U);
  }

  // Case 5: SNAPSHOT_MISSING (source_revision mismatch rejected before snapshot)
  {
    auto bad_batch = make_batch(5U, {make_cand(0U, 3.0, 1.5, 10)});
    bad_batch.source_revision = std::string(40U, 'f');
    const auto r5 = dispatch_and_wait(bad_batch, 5U);
    assert(r5.status == ResultMsg::STATUS_NO_VALID_DECISION);
    nlohmann::json a5;
    std::ifstream(out_dir / "decision_5.json") >> a5;
    const auto & pre = a5.at("candidate_pool_pre_truncation");
    assert(pre.at("snapshot_status") == "SNAPSHOT_MISSING");
    assert(pre.at("pooled_count_m") == 0);
  }

  // Case 6: Cross-batch rebuild (batch 10 triggers geometry resize -> MAP_REBUILD_REQUIRED, then batch 11 succeeds)
  {
    shared_transport->recorded_endpoints.clear();
    bool resized = false;
    shared_transport->on_query_index = [&](std::size_t q_idx) {
        if (!resized && q_idx == 2U) {
          resized = true;
          occ_pub->publish(make_occ(220U, 220U, 0));
          cost_pub->publish(make_cost(220U, 220U, 0U));
          std::this_thread::sleep_for(50ms);
        }
      };
    const std::vector<CandMsg> cands_b10 = {
      make_cand(0U, 3.0, 1.5, 10),
      make_cand(1U, 4.0, 1.5, 12),
      make_cand(2U, 5.0, 1.5, 14),
      make_cand(3U, 6.0, 1.5, 16),
      make_cand(4U, 7.0, 1.5, 18)
    };
    const auto r6 = dispatch_and_wait(make_batch(10U, cands_b10), 6U);
    shared_transport->on_query_index = nullptr;
    assert(r6.full_plancost_status == ResultMsg::FULL_STATUS_MAP_REBUILD_REQUIRED);

    // Wait briefly for resized map to settle, then send batch 11 with distinct candidates
    for (int i = 0; i < 10; ++i) {
      exec.spin_some(10ms);
      std::this_thread::sleep_for(5ms);
    }
    const std::vector<CandMsg> cands_b11 = {
      make_cand(0U, 2.5, 2.0, 10),
      make_cand(1U, 3.5, 2.0, 20),
      make_cand(2U, 4.5, 2.0, 30),
      make_cand(3U, 5.5, 2.0, 40),
      make_cand(4U, 6.5, 2.0, 300)
    };
    const auto r7 = dispatch_and_wait(make_batch(11U, cands_b11), 7U);
    assert(r7.status == ResultMsg::STATUS_ONLINE_SELECTED);

    nlohmann::json t6, t7;
    std::ifstream(out_dir / "decision_6_traces.json") >> t6;
    std::ifstream(out_dir / "decision_7_traces.json") >> t7;
    assert(t6.at("candidate_pool_pre_truncation").at("batch_id") == 10);
    assert(t6.at("candidate_pool_pre_truncation").at("valid_candidates")[0].at("representative_position").at("x") == 3.0);
    assert(t7.at("candidate_pool_pre_truncation").at("batch_id") == 11);
    assert(t7.at("candidate_pool_pre_truncation").at("valid_candidates")[0].at("representative_position").at("x") == 2.5);
    assert(t7.at("candidate_pool_pre_truncation").at("valid_count_before_truncation_n") == 5);
    assert(t7.at("candidate_pool_pre_truncation").at("truncated_count") == 1);
  }

  rclcpp::shutdown();
  std::cout << "test_tag_ch2_v6_5_pre_truncation_logging: PASS\n";
  return 0;
}
