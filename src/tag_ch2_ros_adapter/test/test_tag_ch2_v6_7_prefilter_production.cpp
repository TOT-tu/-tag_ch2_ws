#include "../src/tag_ch2_matrix_start.hpp"
#include <frontier_exploration_ros2/msg/tag_ch2_decision_cancel.hpp>
#include "tag_ch2_ros_adapter/tag_ch2_planner_action_executor.hpp"

#ifdef NDEBUG
#error "test_tag_ch2_v6_7_prefilter_production must compile with NDEBUG undefined"
#endif

#include <cassert>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <stdexcept>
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

const std::string kRev(40U, 'f');

nav_msgs::msg::OccupancyGrid make_occ(std::uint32_t w = 200U, std::uint32_t h = 200U)
{
  nav_msgs::msg::OccupancyGrid msg;
  msg.header.frame_id = "map";
  msg.header.stamp.sec = 10;
  msg.info.width = w;
  msg.info.height = h;
  msg.info.resolution = 0.05F;
  msg.info.origin.orientation.w = 1.0;
  msg.data.assign(static_cast<std::size_t>(w) * h, 0);
  return msg;
}

nav2_msgs::msg::Costmap make_cost(std::uint32_t w = 200U, std::uint32_t h = 200U)
{
  nav2_msgs::msg::Costmap msg;
  msg.header.frame_id = "map";
  msg.header.stamp.sec = 10;
  msg.metadata.size_x = w;
  msg.metadata.size_y = h;
  msg.metadata.resolution = 0.05F;
  msg.metadata.origin.orientation.w = 1.0;
  msg.data.assign(static_cast<std::size_t>(w) * h, 0U);
  return msg;
}

CandMsg make_cand(std::uint32_t src_idx, double x, double y, std::int32_t size)
{
  CandMsg c;
  c.source_index = src_idx;
  c.pre_suppression_source_index = src_idx;
  c.centroid.x = x;
  c.centroid.y = y;
  c.center_point.x = x;
  c.center_point.y = y;
  c.has_goal_point = true;
  c.goal_point.x = x;
  c.goal_point.y = y;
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
  b.session_id = "v67-prefilter-prod";
  b.batch_id = batch_id;
  b.event_type = BatchMsg::EVENT_NORMAL_SELECTION;
  b.outcome = BatchMsg::OUTCOME_CANDIDATES_AVAILABLE;
  b.suppression_filter_executed = true;
  b.suppression_enabled = false;
  b.suppression_runtime_active = false;
  b.candidates_before_suppression = static_cast<std::uint32_t>(cands.size());
  b.candidates_after_suppression = static_cast<std::uint32_t>(cands.size());
  b.map_generation = 1U;
  b.decision_map_generation = 2U;
  b.costmap_generation = 3U;
  b.local_costmap_generation = 4U;
  b.robot_pose.position.x = 1.0;
  b.robot_pose.position.y = 1.0;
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

class SimpleTransport final : public PlannerActionTransport
{
public:
  std::mutex mtx;
  std::vector<std::pair<Point2d, Point2d>> queried_endpoints;
  bool server_ready() const override {return true;}
  void send_goal(
    std::shared_ptr<const PlannerQueryRequest> request,
    std::uint64_t,
    GoalResponseCallback on_goal_response,
    ResultCallback on_result) override
  {
    {
      std::lock_guard<std::mutex> lock(mtx);
      queried_endpoints.emplace_back(request->start.position, request->goal.position);
    }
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

rclcpp::NodeOptions base_opts(
  const std::string & out_dir, double cand_alpha, double path_gain_exp = 0.0,
  const std::string & strategy = "FULL_PLANCOST_DA_DIRECTION_V1", double prepare = 0.25)
{
  rclcpp::NodeOptions opts;
  opts.parameter_overrides({
    rclcpp::Parameter("use_sim_time", true),
    rclcpp::Parameter("run_id", 86701),
    rclcpp::Parameter("required_source_revision", kRev),
    rclcpp::Parameter("tag_ch2_selection_strategy", strategy),
    rclcpp::Parameter("max_candidates", 4),
    rclcpp::Parameter("planning_horizon", 3),
    rclcpp::Parameter("distance_weight", 1.0),
    rclcpp::Parameter("gain_exponent", path_gain_exp),
    rclcpp::Parameter("candidate_gain_exponent", cand_alpha),
    rclcpp::Parameter("sensor_range_m", 0.0),
    rclcpp::Parameter("relative_cost_slack", 0.10),
    rclcpp::Parameter("orientation_weight", 0.20),
    rclcpp::Parameter("query_budget", 16),
    rclcpp::Parameter("full_plancost_episode_query_budget", 2400),
    rclcpp::Parameter("full_plancost_max_decision_requests", 150),
    rclcpp::Parameter("prepare_timeout_s", prepare),
    rclcpp::Parameter("decision_cycle_duration_s", 5.0),
    rclcpp::Parameter("output_directory", out_dir)
  });
  return opts;
}

}  // namespace

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);

  const char * env_export = std::getenv("TAG_CH2_V6_7_EXPORT_DIR");
  const auto out_dir = (env_export != nullptr && !std::string(env_export).empty()) ?
    std::filesystem::path(env_export) :
    (std::filesystem::temp_directory_path() / "tag_ch2_v6_7_prefilter_prod_test");
  std::error_code ec;
  std::filesystem::remove_all(out_dir, ec);
  std::filesystem::create_directories(out_dir / "alpha05");
  std::filesystem::create_directories(out_dir / "alpha0");

  // 1. Parameter contract: FULL_PLANCOST still rejects non-zero unified gain_exponent=0.5,
  //    rejects negative/out-of-range candidate_gain_exponent, and rejects non-zero
  //    candidate_gain_exponent on non-FULL_PLANCOST_DA_DIRECTION_V1 strategies.
  bool rejected_path_ge = false;
  try {
    auto n = tag_ch2_test_make_online_decision_node(base_opts((out_dir / "alpha05").string(), 0.0, 0.5));
    (void)n;
  } catch (const std::invalid_argument &) {
    rejected_path_ge = true;
  }
  assert(rejected_path_ge);

  bool rejected_neg_alpha = false;
  try {
    auto n = tag_ch2_test_make_online_decision_node(base_opts((out_dir / "alpha05").string(), -0.5, 0.0));
    (void)n;
  } catch (const std::invalid_argument &) {
    rejected_neg_alpha = true;
  }
  assert(rejected_neg_alpha);

  bool rejected_huge_alpha = false;
  try {
    auto n = tag_ch2_test_make_online_decision_node(base_opts((out_dir / "alpha05").string(), 1000.0, 0.0));
    (void)n;
  } catch (const std::invalid_argument &) {
    rejected_huge_alpha = true;
  }
  assert(rejected_huge_alpha);

  bool rejected_other_strategy = false;
  try {
    auto n = tag_ch2_test_make_online_decision_node(
      base_opts((out_dir / "alpha05").string(), 0.5, 0.0, "FULL_PLANCOST_DP_V1"));
    (void)n;
  } catch (const std::invalid_argument &) {
    rejected_other_strategy = true;
  }
  assert(rejected_other_strategy);

  // 2. Real production OnlineDecisionNode with candidate_gain_exponent = 0.5, gain_exponent = 0.0
  auto transport = std::make_shared<SimpleTransport>();
  tag_ch2_test_set_planner_transport_factory([transport]() {return transport;});

  auto decision_node = tag_ch2_test_make_online_decision_node(base_opts((out_dir / "alpha05").string(), 0.5, 0.0));
  auto harness = std::make_shared<rclcpp::Node>("v67_prefilter_harness");
  auto clock_pub = harness->create_publisher<rosgraph_msgs::msg::Clock>("/clock", rclcpp::QoS(10).best_effort());
  auto occ_pub = harness->create_publisher<nav_msgs::msg::OccupancyGrid>("/map", rclcpp::QoS(1).transient_local().reliable());
  auto cost_pub = harness->create_publisher<nav2_msgs::msg::Costmap>("/global_costmap/costmap_raw", rclcpp::QoS(1).transient_local().reliable());
  auto batch_pub = harness->create_publisher<BatchMsg>("/explore/tag_ch2/frontier_batch", 10);
  auto req_pub = harness->create_publisher<RequestMsg>("/explore/tag_ch2/decision_request", 10);

  std::mutex res_mtx;
  std::vector<ResultMsg> results;
  auto res_sub = harness->create_subscription<ResultMsg>(
    "/explore/tag_ch2/decision_result", 10,
    [&](const ResultMsg::SharedPtr msg) {
      std::lock_guard<std::mutex> lock(res_mtx);
      results.push_back(*msg);
    });

  rclcpp::executors::SingleThreadedExecutor exec;
  exec.add_node(decision_node);
  exec.add_node(harness);

  auto spin_until = [&](auto pred, std::chrono::milliseconds timeout) {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (std::chrono::steady_clock::now() < deadline) {
      exec.spin_some(10ms);
      if (pred()) {return true;}
      std::this_thread::sleep_for(5ms);
    }
    return pred();
  };

  rosgraph_msgs::msg::Clock clk;
  clk.clock.sec = 10;
  clock_pub->publish(clk);
  occ_pub->publish(make_occ());
  cost_pub->publish(make_cost());
  spin_until([]() {return false;}, 120ms);

  // Decision 1: N = 6 (> 4), robot at (1,1).
  // src0: d=2.0, sz=4   -> S=1.000 (IN, pooled_id=1)
  // src1: d=2.5, sz=4   -> S=1.250 (OUT)
  // src2: d=3.0, sz=4   -> S=1.500 (OUT)
  // src3: d=3.5, sz=16  -> S=0.875 (IN, pooled_id=2)
  // src4: d=4.0, sz=64  -> S=0.500 (IN, pooled_id=3)
  // src5: d=5.0, sz=100 -> S=0.500 (IN, pooled_id=4)
  const auto batch1 = make_batch(1U, {
    make_cand(0U, 3.0, 1.0, 4),
    make_cand(1U, 3.5, 1.0, 4),
    make_cand(2U, 4.0, 1.0, 4),
    make_cand(3U, 4.5, 1.0, 16),
    make_cand(4U, 5.0, 1.0, 64),
    make_cand(5U, 6.0, 1.0, 100),
  });
  batch_pub->publish(batch1);
  spin_until([]() {return false;}, 80ms);
  req_pub->publish(make_request(batch1, 1U));
  assert(spin_until([&]() {
    std::lock_guard<std::mutex> lock(res_mtx);
    return results.size() >= 1U;
  }, 5000ms));

  // Verify decision_1.json & recompute S_i = d_i / G_i^0.5 from emitted record
  const auto d1 = nlohmann::json::parse(std::ifstream(out_dir / "alpha05" / "decision_1.json"));
  assert(d1.at("core_selected") == true);
  assert(d1.at("attempted_query_count") == 16);
  const auto & pre1 = d1.at("candidate_pool_pre_truncation");
  const auto & sp = pre1.at("active_sorting_parameters");
  assert(std::abs(sp.at("distance_weight").get<double>() - 1.0) < 1e-12);
  assert(std::abs(sp.at("gain_exponent").get<double>() - 0.0) < 1e-12);
  assert(std::abs(sp.at("sensor_range_m").get<double>() - 0.0) < 1e-12);
  assert(std::abs(sp.at("candidate_gain_exponent").get<double>() - 0.5) < 1e-12);

  const auto & vc1 = pre1.at("valid_candidates");
  assert(vc1.size() == 6U);
  std::vector<std::size_t> admitted_srcs;
  std::set<std::size_t> admitted_set;
  for (std::size_t i = 0U; i < vc1.size(); ++i) {
    const double d = vc1[i].at("euclidean_distance_m").get<double>();
    const int g = vc1[i].at("frontier_size").get<int>();
    const double expected_s = d / std::sqrt(static_cast<double>(g));
    assert(std::abs(vc1[i].at("prefilter_score").get<double>() - expected_s) < 1e-9);
    assert(std::abs(vc1[i].at("sorting_cost").get<double>() - d) < 1e-9);
    assert(vc1[i].at("sorted_rank") == i + 1U);
    if (vc1[i].at("admitted_to_pool").get<bool>()) {
      const auto sidx = vc1[i].at("source_index").get<std::size_t>();
      admitted_srcs.push_back(sidx);
      admitted_set.insert(sidx);
      assert(vc1[i].at("pooled_candidate_id").get<std::size_t>() == admitted_srcs.size());
    } else {
      assert(vc1[i].at("pooled_candidate_id").is_null());
    }
  }
  assert((admitted_srcs == std::vector<std::size_t>{0U, 3U, 4U, 5U}));
  assert(admitted_set.count(d1.at("selected_source_index").get<std::size_t>()) == 1U);
  // Verify actual queried endpoints only touch admitted candidates {3.0, 4.5, 5.0, 6.0}, never excluded {3.5, 4.0}!
  {
    std::lock_guard<std::mutex> lock(transport->mtx);
    assert(transport->queried_endpoints.size() == 16U);
    for (const auto & ep : transport->queried_endpoints) {
      assert(std::abs(ep.second.x - 3.5) > 1e-6 && std::abs(ep.second.x - 4.0) > 1e-6);
    }
  }

  // Decision 2: N = 3 (<= 4) -> all retained, pooled IDs 1..3 in original distance order!
  const auto batch2 = make_batch(2U, {
    make_cand(0U, 3.0, 1.0, 5),
    make_cand(1U, 4.0, 1.0, 100),
    make_cand(2U, 5.0, 1.0, 400),
  });
  batch_pub->publish(batch2);
  spin_until([]() {return false;}, 80ms);
  req_pub->publish(make_request(batch2, 2U));
  assert(spin_until([&]() {
    std::lock_guard<std::mutex> lock(res_mtx);
    return results.size() >= 2U;
  }, 5000ms));

  const auto d2 = nlohmann::json::parse(std::ifstream(out_dir / "alpha05" / "decision_2.json"));
  const auto & vc2 = d2.at("candidate_pool_pre_truncation").at("valid_candidates");
  assert(vc2.size() == 3U);
  for (std::size_t i = 0U; i < 3U; ++i) {
    assert(vc2[i].at("source_index") == i);
    assert(vc2[i].at("admitted_to_pool") == true);
    assert(vc2[i].at("pooled_candidate_id") == i + 1U);
    assert(vc2[i].at("prefilter_rank") == 3U - i);
  }

  // Decision 3: N = 4 (exact boundary)
  const auto batch3 = make_batch(3U, {
    make_cand(0U, 3.0, 1.0, 5),
    make_cand(1U, 4.0, 1.0, 25),
    make_cand(2U, 5.0, 1.0, 100),
    make_cand(3U, 6.0, 1.0, 400),
  });
  batch_pub->publish(batch3);
  spin_until([]() {return false;}, 80ms);
  req_pub->publish(make_request(batch3, 3U));
  assert(spin_until([&]() {
    std::lock_guard<std::mutex> lock(res_mtx);
    return results.size() >= 3U;
  }, 5000ms));

  // Decision 4: Cross-cutoff exact tie (S=2.0) at pos 4 vs 5, plus near-but-unequal (S=2.0001)
  const auto batch4 = make_batch(4U, {
    make_cand(0U, 2.0, 1.0, 4),      // d=1.0, S=0.50
    make_cand(1U, 2.5, 1.0, 4),      // d=1.5, S=0.75
    make_cand(2U, 2.8, 1.0, 4),      // d=1.8, S=0.90
    make_cand(3U, 5.0, 1.0, 4),      // d=4.0, S=2.00 (tie winner: smaller d=4.0 < 6.0)
    make_cand(4U, 7.0, 1.0, 9),      // d=6.0, S=2.00 (tie loser)
    make_cand(5U, 5.0002, 1.0, 4),   // d=4.0002, S=2.0001 (close but strictly worse)
  });
  batch_pub->publish(batch4);
  spin_until([]() {return false;}, 80ms);
  req_pub->publish(make_request(batch4, 4U));
  assert(spin_until([&]() {
    std::lock_guard<std::mutex> lock(res_mtx);
    return results.size() >= 4U;
  }, 5000ms));

  // 3. Also run an alpha=0.0 OnlineDecisionNode on batch1..batch4 to export baseline audit/trace pair
  exec.remove_node(decision_node);
  decision_node.reset();
  auto decision_node0 = tag_ch2_test_make_online_decision_node(base_opts((out_dir / "alpha0").string(), 0.0, 0.0));
  exec.add_node(decision_node0);
  clock_pub->publish(clk);
  occ_pub->publish(make_occ());
  cost_pub->publish(make_cost());
  spin_until([]() {return false;}, 120ms);
  for (const auto & [did, b] : std::vector<std::pair<std::uint64_t, BatchMsg>>{
      {1U, batch1}, {2U, batch2}, {3U, batch3}, {4U, batch4}})
  {
    const std::size_t before = [&]() {
      std::lock_guard<std::mutex> lock(res_mtx);
      return results.size();
    }();
    batch_pub->publish(b);
    spin_until([]() {return false;}, 80ms);
    req_pub->publish(make_request(b, did));
    assert(spin_until([&]() {
      std::lock_guard<std::mutex> lock(res_mtx);
      return results.size() > before;
    }, 5000ms));
  }

  auto incompatible = base_opts((out_dir / "invalid").string(), 0.5);
  incompatible.append_parameter_override("reserve_largest_frontier", true);
  bool rejected = false;
  try {tag_ch2_test_make_online_decision_node(incompatible);}
  catch (const std::invalid_argument & err) {
    rejected = std::string(err.what()) == "incompatible V645 decision options";
  }
  assert(rejected);
  exec.remove_node(decision_node0);
  decision_node0.reset();
  auto opts645 = base_opts((out_dir / "reserve").string(), 0.0);
  for (const auto key : {"reserve_largest_frontier", "da_direction_gate", "path_tangent", "reverse_guard"}) {
    opts645.append_parameter_override(key, true);
  }
  decision_node0 = tag_ch2_test_make_online_decision_node(opts645);
  exec.add_node(decision_node0);
  clock_pub->publish(clk);
  occ_pub->publish(make_occ());
  cost_pub->publish(make_cost());
  spin_until([]() {return false;}, 150ms);
  auto before645 = results.size();
  batch_pub->publish(batch1);
  spin_until([]() {return false;}, 80ms);
  req_pub->publish(make_request(batch1, 1U));
  assert(spin_until([&]() {return results.size()>before645;}, 5000ms));
  const auto probe = nlohmann::json::parse(std::ifstream(out_dir / "reserve" / "decision_1.json"));
  assert(probe.at("core_selected")==true && probe.at("attempted_query_count")==16);
  const auto & entries = probe.at("candidate_pool_pre_truncation").at("valid_candidates");
  assert(entries.at(0).at("admitted_to_pool")==true && entries.at(5).at("admitted_to_pool")==true);
  assert(entries.at(3).at("admitted_to_pool")==false && entries.at(4).at("admitted_to_pool")==false);

  // V6.27: deterministic boundaries independent of executor scheduling.
  using A = MatrixStart::Action;
  const MatrixStart::Time t{};
  GridGeometry a{}, b{};
  a.width = b.width = 200;
  b.origin.y = 0.00484;
  MatrixStart gate;
  gate.begin(t, 5s);
  assert(gate.check(true, t, 0, t, a, b) == A::PROCEED);
  gate.note_change(t, 0);
  gate.begin(t, 5s);
  assert(gate.check(false, t, 0, t - 1ms, a, b) == A::PROCEED);
  gate.begin(t, 5s);
  assert(gate.check(true, t, 0, t, a, b) == A::PROCEED);
  gate.begin(t + 1001ms, 5s);
  assert(gate.check(true, t + 1001ms, 0, t - 1ms, a, b) == A::PROCEED);
  gate.begin(t, 5s);
  assert(gate.check(true, t, 0, t - 1ms, a, b) == A::WAIT);
  assert(gate.check(true, t + 25ms, 1, t, a, a) == A::RESET);
  gate.begin(t, 250ms);
  assert(gate.check(true, t, 0, t - 1ms, a, b) == A::WAIT);
  assert(gate.check(true, t + 125ms, 0, t, a, b) == A::EXPIRED);
  gate.begin(t, 5s);
  assert(gate.check(true, t, 0, t - 1ms, a, b) == A::WAIT);
  gate.note_change(t + 350ms, 0);
  assert(gate.check(true, t + 399ms, 0, t, a, b) == A::WAIT);
  assert(gate.check(true, t + 400ms, 0, t, a, b) == A::EXPIRED);
  assert(gate.check(true, t + 401ms, 0, t, a, b) == A::PROCEED);

  // Exercise production subscriptions, timer, freeze, planner transport and result.
  exec.remove_node(decision_node0);
  decision_node0.reset();
  using Cancel = frontier_exploration_ros2::msg::TagCh2DecisionCancel;
  auto cancel_pub = harness->create_publisher<Cancel>("/explore/tag_ch2/decision_cancel", 10);
  auto node = tag_ch2_test_make_online_decision_node(
    base_opts((out_dir / "timing").string(), 0.0, 0.0, "FULL_PLANCOST_DA_DIRECTION_V1", 5.0));
  exec.add_node(node);
  clock_pub->publish(clk);
  occ_pub->publish(make_occ());
  cost_pub->publish(make_cost());
  spin_until([]() {return false;}, 150ms);
  auto count = [&]() {
      std::lock_guard<std::mutex> lock(transport->mtx);
      return transport->queried_endpoints.size();
    };
  for (unsigned id = 1; id <= 5; ++id) {
    const auto batch = make_batch(id, batch1.candidates);
    batch_pub->publish(batch);
    if (id == 2) {occ_pub->publish(make_occ(201));}
    if (id == 3) {occ_pub->publish(make_occ(202));}
    if (id == 4) {occ_pub->publish(make_occ(203));}
    if (id == 5) {cost_pub->publish(make_cost(204));}
    spin_until([]() {return false;}, 75ms);
    const auto before = count();
    const auto old_results = results.size();
    req_pub->publish(make_request(batch, id));
    if (id == 2 || id == 3 || id == 4) {
      spin_until([]() {return false;}, 120ms);
      assert(count() == before && results.size() == old_results);
      if (id == 2) {cost_pub->publish(make_cost(201));}
      if (id == 3) {
        Cancel cancel;
        cancel.session_id = batch.session_id;
        cancel.batch_id = id;
        cancel.decision_id = id;
        cancel.reason = Cancel::REASON_STOP;
        cancel_pub->publish(cancel);
        assert(spin_until([&]() {return results.size() > old_results;}, 1s));
        assert(results.back().reason == "INITIAL_FREEZE_CANCELLED");
        spin_until([]() {return false;}, 420ms);
        assert(count() == before && results.size() == old_results + 1);
        continue;
      }
      if (id == 4) {
        occ_pub->publish(make_occ(204));
        spin_until([]() {return false;}, 160ms);
        assert(count() == before);
      }
    }
    assert(spin_until([&]() {return count() > before;}, 250ms));
    assert(spin_until([&]() {return results.size() > old_results;}, 5s));
    assert(results.back().decision_id == id);
    assert(results.back().status == ResultMsg::STATUS_ONLINE_SELECTED);
    assert(count() == before + 16U);
    const auto trace = nlohmann::json::parse(std::ifstream(
      out_dir / "timing" / ("decision_" + std::to_string(id) + "_traces.json")));
    const auto & frozen = trace.at("currency_diagnostics").at(0);
    assert(frozen.at("frozen_occupancy_geometry").at("width") ==
      (id == 1 ? 200 : id == 2 ? 201 : 204));
    assert(frozen.at("frozen_cost_geometry").at("width") ==
      (id == 1 ? 200 : id == 5 ? 204 : 201));
  }
  std::cout << "V627 stable, aligned, cancel, bounded expiry, next request PASS\n";
  std::cout << "test_tag_ch2_v6_7_prefilter_production: ALL PASS\n";
  rclcpp::shutdown();
  return 0;
}
