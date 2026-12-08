#include "tag_ch2_ros_adapter/tag_ch2_frontier_batch_adapter.hpp"
#include "tag_ch2_ros_adapter/tag_ch2_map_snapshot.hpp"
#include "frontier_exploration_ros2/frontier_explorer_node.hpp"
#include "frontier_exploration_ros2/msg/tag_ch2_decision_request.hpp"
#include "frontier_exploration_ros2/msg/tag_ch2_decision_result.hpp"
#include "frontier_exploration_ros2/msg/tag_ch2_frontier_batch.hpp"

#include <builtin_interfaces/msg/time.hpp>
#include <geometry_msgs/msg/transform_stamped.hpp>
#include <nav2_msgs/action/navigate_to_pose.hpp>
#include <nav2_msgs/msg/costmap.hpp>
#include <nav_msgs/msg/occupancy_grid.hpp>
#include <rclcpp/rclcpp.hpp>
#include <rclcpp_action/rclcpp_action.hpp>
#include <rosgraph_msgs/msg/clock.hpp>
#include <tf2_msgs/msg/tf_message.hpp>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <filesystem>
#include <functional>
#include <iostream>
#include <limits>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace tag_ch2::ros_adapter
{
std::shared_ptr<rclcpp::Node> tag_ch2_test_make_online_decision_node(
  const rclcpp::NodeOptions & options);
}

namespace frontier_exploration_ros2
{
class FrontierExplorerNodeTestAccess
{
public:
  static void arm(
    FrontierExplorerNode & node, const msg::TagCh2FrontierBatch & batch,
    std::uint64_t decision_id, const FrontierLike & frontier,
    const nav_msgs::msg::OccupancyGrid & grid)
  {
    node.latest_tag_ch2_batch_ = batch;
    node.latest_tag_ch2_source_indices_ = {batch.candidates.front().source_index};
    node.core_->exploration_enabled = true;
    node.runtime_state_ = FrontierExplorerNode::RuntimeState::RUNNING;
    node.core_->tag_ch2_waiting_decision_ = true;
    node.core_->tag_ch2_active_decision_id_ = decision_id;
    node.core_->tag_ch2_pending_frontier_sequence_ = {frontier};
    geometry_msgs::msg::Pose pose;
    pose.position.x = 5.0; pose.position.y = 5.0; pose.orientation.w = 1.0;
    node.core_->tag_ch2_pending_robot_pose_ = pose;
    node.core_->map = OccupancyGrid2d(grid);
    node.core_->decision_map = OccupancyGrid2d(grid);
    node.core_->costmap = OccupancyGrid2d(grid);
    node.core_->local_costmap = OccupancyGrid2d(grid);
    node.core_->tag_ch2_navigation_opportunity_id_ = 1U;
    node.core_->tag_ch2_decision_attempt_count_ = 1U;
    node.core_->tag_ch2_navigation_opportunity_active_ = true;
  }

  static void enable_runtime(FrontierExplorerNode & node)
  {
    node.core_->exploration_enabled = true;
    node.runtime_state_ = FrontierExplorerNode::RuntimeState::RUNNING;
  }

  static bool request(
    FrontierExplorerNode & node, std::uint64_t decision_id,
    const geometry_msgs::msg::Pose & pose, const FrontierSequence & sequence)
  {
    return node.requestTagCh2Decision(decision_id, pose, sequence);
  }

  static void try_send_next_goal(FrontierExplorerNode & node)
  {
    node.core_->try_send_next_goal();
  }
};
}  // namespace frontier_exploration_ros2

namespace
{
using namespace std::chrono_literals;
using frontier_exploration_ros2::msg::TagCh2DecisionRequest;
using frontier_exploration_ros2::msg::TagCh2DecisionResult;
using frontier_exploration_ros2::msg::TagCh2FrontierBatch;
#ifndef TAG_CH2_EXPECTED_EXPLORER_SOURCE_REVISION
#define TAG_CH2_EXPECTED_EXPLORER_SOURCE_REVISION ""
#endif
constexpr char kExplorerRevision[] = TAG_CH2_EXPECTED_EXPLORER_SOURCE_REVISION;
constexpr std::uint64_t kInitialDecisionId = 100U;

struct CurrencyGate
{
  std::mutex mutex;
  std::condition_variable changed;
  std::condition_variable release;
  std::size_t pause_count{};
  std::size_t max_pauses{};
  bool release_requested{false};
  std::size_t target{std::numeric_limits<std::size_t>::max()};
  bool initial_freeze_requested{false};
  bool initial_freeze_release_requested{false};
  bool initial_freeze_gate_consumed{false};
  bool initial_freeze_enabled{true};
};

struct RosObservations
{
  std::mutex mutex;
  std::vector<TagCh2DecisionRequest> requests;
  std::vector<TagCh2DecisionResult> results;
  std::size_t dispatches{};
};

CurrencyGate * g_gate = nullptr;

void require(bool value, const std::string & message)
{
  if (!value) {throw std::runtime_error(message);}
}

nav_msgs::msg::OccupancyGrid grid_message()
{
  nav_msgs::msg::OccupancyGrid message;
  message.header.frame_id = "map";
  message.header.stamp.sec = 10;
  message.info.width = 30; message.info.height = 30; message.info.resolution = 1.0;
  message.info.origin.orientation.w = 1.0;
  message.data.assign(900U, 0);
  for (std::size_t y = 0; y < 30; ++y) {
    for (std::size_t x = 0; x < 30; ++x) {
      if (x == 0 || y == 0 || x == 29 || y == 29) {
        message.data[y * 30 + x] = -1;
      }
    }
  }
  return message;
}

nav2_msgs::msg::Costmap costmap_message(std::uint8_t fill, bool changed_geometry)
{
  nav2_msgs::msg::Costmap message;
  message.header.frame_id = "map"; message.header.stamp.sec = 10;
  message.metadata.size_x = changed_geometry ? 31U : 30U;
  message.metadata.size_y = 30U; message.metadata.resolution = 1.0;
  message.metadata.origin.orientation.w = 1.0;
  message.data.assign(static_cast<std::size_t>(message.metadata.size_x) * 30U, fill);
  return message;
}

TagCh2FrontierBatch batch_message()
{
  TagCh2FrontierBatch batch;
  batch.header.frame_id = "map"; batch.header.stamp.sec = 10;
  batch.schema_version = 2U; batch.source_revision = kExplorerRevision;
  batch.source_kind = "MAIN_FRONTIER_EXPLORER_POST_SUPPRESSION";
  batch.session_id = "deterministic-currency-chain"; batch.batch_id = 42U;
  batch.event_type = TagCh2FrontierBatch::EVENT_NORMAL_SELECTION;
  batch.outcome = TagCh2FrontierBatch::OUTCOME_CANDIDATES_AVAILABLE;
  batch.suppression_filter_executed = true;
  batch.candidates_before_suppression = 1U; batch.candidates_after_suppression = 1U;
  batch.map_generation = 1; batch.decision_map_generation = 1;
  batch.costmap_generation = 1; batch.local_costmap_generation = 1;
  batch.robot_map_cell_x = 5; batch.robot_map_cell_y = 5;
  batch.search_min_goal_distance = 0.8;
  batch.robot_pose.position.x = 5.0; batch.robot_pose.position.y = 5.0;
  batch.robot_pose.orientation.w = 1.0; batch.robot_pose_stamp.sec = 10;
  batch.robot_pose_source = "test_tf";
  batch.parameters.schema_version = 1U;
  batch.parameters.global_frame = "map"; batch.parameters.robot_base_frame = "base_footprint";
  batch.parameters.fingerprint_fnv1a64 =
    tag_ch2::ros_adapter::formal_candidate_parameter_fingerprint(batch.parameters);
  frontier_exploration_ros2::msg::TagCh2FrontierCandidate candidate;
  candidate.source_index = 0U; candidate.pre_suppression_source_index = 0U;
  candidate.center_cell_x = 7; candidate.center_cell_y = 7;
  candidate.center_point.x = 7.0; candidate.center_point.y = 7.0;
  candidate.has_goal_point = true; candidate.goal_point.x = 7.0; candidate.goal_point.y = 7.0;
  candidate.size = 10;
  batch.candidates.push_back(candidate);
  return batch;
}

frontier_exploration_ros2::FrontierLike frontier_from_batch(const TagCh2FrontierBatch & batch)
{
  frontier_exploration_ros2::FrontierLike frontier;
  frontier.center_cell = {batch.candidates.front().center_cell_x, batch.candidates.front().center_cell_y};
  frontier.goal_point = {batch.candidates.front().goal_point.x, batch.candidates.front().goal_point.y};
  frontier.size = batch.candidates.front().size;
  return frontier;
}

}  // namespace

namespace tag_ch2::ros_adapter
{
std::function<void(std::size_t)> tag_ch2_test_before_currency_observation()
{
  return [](std::size_t observation) {
    (void)observation;
    if (!g_gate || g_gate->max_pauses == 0U) {return;}
    std::unique_lock<std::mutex> lock(g_gate->mutex);
    if (g_gate->pause_count >= g_gate->max_pauses) {return;}
    ++g_gate->pause_count;
    g_gate->changed.notify_all();
    require(g_gate->release.wait_for(lock, 3s, [] {return g_gate->release_requested;}),
      "currency gate release timed out");
    g_gate->release_requested = false;
  };
}

std::function<void()> tag_ch2_test_before_initial_freeze()
{
  return [] {
    if (!g_gate) {return;}
    std::unique_lock<std::mutex> lock(g_gate->mutex);
    if (!g_gate->initial_freeze_enabled) {return;}
    if (g_gate->initial_freeze_gate_consumed) {return;}
    g_gate->initial_freeze_gate_consumed = true;
    g_gate->initial_freeze_requested = true;
    g_gate->changed.notify_all();
    require(g_gate->release.wait_for(lock, 3s, [] {
      return g_gate->initial_freeze_release_requested;
    }), "initial freeze gate release timed out");
    g_gate->initial_freeze_release_requested = false;
  };
}

std::function<void(const std::shared_ptr<MapSnapshotStore> &)> tag_ch2_test_before_initial_currency_observation()
{
  return [](const std::shared_ptr<MapSnapshotStore> & maps) {
    if (!g_gate || !g_gate->initial_freeze_enabled || g_gate->initial_freeze_gate_consumed) {return;}
    maps->receive_cost(costmap_message(17U, false), 10000000000LL);
    std::unique_lock<std::mutex> lock(g_gate->mutex);
    g_gate->initial_freeze_gate_consumed = true;
    g_gate->initial_freeze_requested = true;
    g_gate->changed.notify_all();
    require(g_gate->release.wait_for(lock, 3s, [] {
      return g_gate->initial_freeze_release_requested;
    }), "initial Currency gate release timed out");
    g_gate->initial_freeze_release_requested = false;
  };
}

}  // namespace tag_ch2::ros_adapter

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  std::unique_ptr<rclcpp::executors::SingleThreadedExecutor> executor;
  std::thread spin_thread;
  try {
    const bool two_consecutive = argc > 1 && std::string(argv[1]) == "--two-consecutive";
    const bool six_consecutive = argc > 1 && std::string(argv[1]) == "--six-consecutive";
    const std::size_t failure_count = six_consecutive ? 6U : (two_consecutive ? 2U : 0U);
    const bool initial_node_currency = std::getenv("TAG_CH2_INITIAL_CURRENCY_TEST_SEAM") != nullptr &&
      std::string(std::getenv("TAG_CH2_INITIAL_CURRENCY_TEST_SEAM")) == "1";
    const std::size_t expected_failure_count = initial_node_currency ? 0U :
      (failure_count > 0U ? failure_count : 1U);
    CurrencyGate gate; gate.target = failure_count > 0U ? 2U : std::numeric_limits<std::size_t>::max();
    gate.max_pauses = failure_count;
    gate.initial_freeze_enabled = failure_count == 0U; g_gate = &gate;
    const auto max_decision_requests = static_cast<std::int64_t>(failure_count + 2U);
    auto helper = std::make_shared<rclcpp::Node>("currency_chain_test_helper");
    rclcpp::NodeOptions algorithm_options;
    algorithm_options.parameter_overrides({
      rclcpp::Parameter("use_sim_time", true),
      rclcpp::Parameter("required_source_revision", std::string(kExplorerRevision)),
      rclcpp::Parameter("run_id", 77),
      rclcpp::Parameter("max_candidates", 12),
      rclcpp::Parameter("planning_horizon", 2),
      rclcpp::Parameter("query_budget", 0),
      rclcpp::Parameter("episode_query_budget", 0),
      rclcpp::Parameter("dp_budget", 32),
      rclcpp::Parameter("decision_cycle_duration_s", 5.0),
      rclcpp::Parameter("cost_max_age_s", 24.0),
      rclcpp::Parameter("max_candidate_map_time_delta_s", 100.0),
      rclcpp::Parameter("output_directory", std::getenv("TAG_CH2_CHAIN_EVIDENCE_DIR") ?
        std::string(std::getenv("TAG_CH2_CHAIN_EVIDENCE_DIR")) :
        std::string("/tmp/tag_ch2_deterministic_currency_chain")),
      rclcpp::Parameter("currency_observability_enabled",
        !(std::getenv("TAG_CH2_CURRENCY_OBSERVABILITY_ENABLED") != nullptr &&
        std::string(std::getenv("TAG_CH2_CURRENCY_OBSERVABILITY_ENABLED")) == "0")),
      rclcpp::Parameter("raw_costmap_pair_observability_enabled",
        std::getenv("TAG_CH2_RAW_COSTMAP_PAIR_OBSERVABILITY_ENABLED") != nullptr &&
        std::string(std::getenv("TAG_CH2_RAW_COSTMAP_PAIR_OBSERVABILITY_ENABLED")) == "1"),
    });
    auto algorithm = tag_ch2::ros_adapter::tag_ch2_test_make_online_decision_node(
      algorithm_options);
    rclcpp::NodeOptions explorer_options;
    explorer_options.parameter_overrides({
      rclcpp::Parameter("autostart", false),
      rclcpp::Parameter("use_sim_time", true),
      rclcpp::Parameter("control_service_enabled", true),
      rclcpp::Parameter("completion_event_enabled", false),
      rclcpp::Parameter("frontier_suppression_enabled", false),
      rclcpp::Parameter("tag_ch2_decision_mode", "tag_ch2_refinement"),
      rclcpp::Parameter("tag_ch2_selection_strategy", "heuristic_dp"),
      rclcpp::Parameter("tag_ch2_legacy_decision_path_enabled", false),
      rclcpp::Parameter("tag_ch2_candidate_export_enabled", true),
      rclcpp::Parameter("map_topic", "/map"),
      rclcpp::Parameter("costmap_topic", "/global_costmap/costmap"),
      rclcpp::Parameter("local_costmap_topic", "/local_costmap/costmap"),
      rclcpp::Parameter("tag_ch2_max_decision_requests", max_decision_requests),
    });
    auto explorer = std::make_shared<frontier_exploration_ros2::FrontierExplorerNode>(explorer_options);

    RosObservations observations;
    auto action_server = rclcpp_action::create_server<nav2_msgs::action::NavigateToPose>(
      helper, "/navigate_to_pose",
      [](const rclcpp_action::GoalUUID &, std::shared_ptr<const nav2_msgs::action::NavigateToPose::Goal>) {
        return rclcpp_action::GoalResponse::ACCEPT_AND_EXECUTE;
      },
      [](std::shared_ptr<rclcpp_action::ServerGoalHandle<nav2_msgs::action::NavigateToPose>>) {
        return rclcpp_action::CancelResponse::ACCEPT;
      },
      [&observations](std::shared_ptr<rclcpp_action::ServerGoalHandle<nav2_msgs::action::NavigateToPose> > handle) {
        {
          std::lock_guard<std::mutex> lock(observations.mutex);
          ++observations.dispatches;
        }
        handle->succeed(std::make_shared<nav2_msgs::action::NavigateToPose::Result>());
      });
    require(action_server != nullptr, "failed to create Fake NavigateToPose server");

    auto map_pub = helper->create_publisher<nav_msgs::msg::OccupancyGrid>(
      "/map", rclcpp::QoS(10).reliable().transient_local());
    auto explorer_cost_pub = helper->create_publisher<nav_msgs::msg::OccupancyGrid>(
      "/global_costmap/costmap", 10);
    auto explorer_local_cost_pub = helper->create_publisher<nav_msgs::msg::OccupancyGrid>(
      "/local_costmap/costmap", 10);
    auto cost_pub = helper->create_publisher<nav2_msgs::msg::Costmap>("/global_costmap/costmap_raw", 10);
    auto clock_pub = helper->create_publisher<rosgraph_msgs::msg::Clock>("/clock", 10);
    auto batch_pub = helper->create_publisher<TagCh2FrontierBatch>("/explore/tag_ch2/frontier_batch", 10);
    auto request_sub = helper->create_subscription<TagCh2DecisionRequest>(
      "/explore/tag_ch2/decision_request", 10,
      [&observations](TagCh2DecisionRequest::ConstSharedPtr message) {
        std::lock_guard<std::mutex> lock(observations.mutex);
        observations.requests.push_back(*message);
      });
    auto result_sub = helper->create_subscription<TagCh2DecisionResult>(
      "/explore/tag_ch2/decision_result", 10,
      [&observations](TagCh2DecisionResult::ConstSharedPtr message) {
        std::lock_guard<std::mutex> lock(observations.mutex);
        observations.results.push_back(*message);
      });
    (void)request_sub; (void)result_sub;
    auto tf_pub = helper->create_publisher<tf2_msgs::msg::TFMessage>("/tf", 10);

    const auto grid = grid_message();
    const auto initial_cost = costmap_message(10U, false);
    const auto batch = batch_message();
    auto clock = rosgraph_msgs::msg::Clock{}; clock.clock.sec = 10;
    for (int i = 0; i < 20; ++i) {
      map_pub->publish(grid); cost_pub->publish(initial_cost);
      explorer_cost_pub->publish(grid); explorer_local_cost_pub->publish(grid);
      batch_pub->publish(batch);
      tf2_msgs::msg::TFMessage tf;
      geometry_msgs::msg::TransformStamped transform;
      transform.header.frame_id = "map"; transform.child_frame_id = "base_footprint";
      transform.header.stamp.sec = 10; transform.transform.translation.x = 5.0;
      transform.transform.translation.y = 5.0; transform.transform.rotation.w = 1.0;
      tf.transforms.push_back(transform); tf_pub->publish(tf); clock_pub->publish(clock);
      std::this_thread::sleep_for(10ms);
    }
    const auto frontier = frontier_from_batch(batch);
    frontier_exploration_ros2::FrontierExplorerNodeTestAccess::arm(
      *explorer, batch, kInitialDecisionId, frontier, grid);
    executor = std::make_unique<rclcpp::executors::SingleThreadedExecutor>();
    executor->add_node(helper); executor->add_node(algorithm); executor->add_node(explorer);
    frontier_exploration_ros2::FrontierExplorerNodeTestAccess::enable_runtime(*explorer);
    require(frontier_exploration_ros2::FrontierExplorerNodeTestAccess::request(
      *explorer, kInitialDecisionId, batch.robot_pose, {frontier}),
      "production Explorer request path did not publish Decision 2");
    spin_thread = std::thread([&executor]() {executor->spin();});
    const auto request_deadline = std::chrono::steady_clock::now() + 3s;
    while (true) {
      bool ready;
      {
        std::lock_guard<std::mutex> lock(observations.mutex);
        ready = std::any_of(observations.requests.begin(), observations.requests.end(),
          [](const auto & request) {return request.decision_id == kInitialDecisionId;});
      }
      if (ready || std::chrono::steady_clock::now() >= request_deadline) {break;}
      std::this_thread::sleep_for(10ms);
    }
    TagCh2DecisionRequest request2;
    {
      std::lock_guard<std::mutex> lock(observations.mutex);
      const auto it = std::find_if(observations.requests.begin(), observations.requests.end(),
          [](const auto & request) {return request.decision_id == kInitialDecisionId;});
      require(it != observations.requests.end(), "production Explorer request path did not publish Decision 2");
      request2 = *it;
    }

    if (failure_count > 0U) {
      std::unique_lock<std::mutex> lock(gate.mutex);
      require(gate.changed.wait_for(lock, 3s, [&gate] {return gate.pause_count >= 1U;}),
        "First final-output currency observation was not reached deterministically");
      cost_pub->publish(costmap_message(17U, true));
      std::this_thread::sleep_for(150ms);
      gate.release_requested = true;
      lock.unlock();
      gate.release.notify_all();
    } else {
      std::unique_lock<std::mutex> lock(gate.mutex);
      require(gate.changed.wait_for(lock, 3s, [&gate] {return gate.initial_freeze_requested;}),
        "Initial freeze acquisition was not reached deterministically");
      cost_pub->publish(costmap_message(17U, !initial_node_currency));
      std::this_thread::sleep_for(150ms);
      gate.initial_freeze_release_requested = true;
      lock.unlock();
      gate.release.notify_all();
    }

    const auto result_deadline = std::chrono::steady_clock::now() + 5s;
    while (true) {
      bool ready = false;
      {
        std::lock_guard<std::mutex> lock(observations.mutex);
        ready = std::any_of(observations.results.begin(), observations.results.end(),
          [&request2](const auto & result) {
            return result.decision_id == request2.decision_id && result.batch_id == request2.batch_id;
          });
      }
      if (ready || std::chrono::steady_clock::now() >= result_deadline) {break;}
      std::this_thread::sleep_for(10ms);
    }
    TagCh2DecisionResult decision2;
    {
      std::lock_guard<std::mutex> lock(observations.mutex);
      const auto it = std::find_if(observations.results.begin(), observations.results.end(),
        [&request2](const auto & result) {
          return result.decision_id == request2.decision_id && result.batch_id == request2.batch_id;
        });
      require(it != observations.results.end(), "Algorithm did not publish Decision 2 Result");
      decision2 = *it;
    }
    if (!initial_node_currency) {
      require(decision2.status == TagCh2DecisionResult::STATUS_RESTART_REQUIRED,
        "Initial freeze did not produce RESTART_REQUIRED: decision_id=" +
        std::to_string(decision2.decision_id) + " status=" + std::to_string(decision2.status));
      require((decision2.reason.find("INITIAL_FREEZE_ACQUIRE") != std::string::npos ||
        decision2.reason.find("DECISION_CURRENCY_CHECK") != std::string::npos ||
        decision2.reason.find("FINAL_OUTPUT_CURRENCY_CHECK") != std::string::npos) &&
        decision2.reason.find("INPUT_REFRESH_REQUIRED") != std::string::npos,
        "Currency refresh reason lacks expected stage provenance");
      require(decision2.baseline_fallback == false && decision2.submitted_queries == 0U,
        "Currency refresh violated Heuristic zero-query/non-baseline semantics");
    }

    for (std::size_t failure_index = 2U; failure_index <= failure_count; ++failure_index) {
      std::unique_lock<std::mutex> lock(gate.mutex);
      require(gate.changed.wait_for(lock, 6s, [&gate, failure_index] {
        return gate.pause_count >= failure_index;
      }), "Subsequent final-output currency observation was not reached deterministically");
      cost_pub->publish(costmap_message(static_cast<std::uint8_t>(21U + failure_index), false));
      std::this_thread::sleep_for(150ms);
      gate.release_requested = true;
      lock.unlock();
      gate.release.notify_all();
    }

    const auto chain_deadline = std::chrono::steady_clock::now() + 8s;
    while (true) {
      std::size_t request_count;
      std::size_t result_count;
      std::size_t dispatch_count;
      {
        std::lock_guard<std::mutex> lock(observations.mutex);
        request_count = observations.requests.size();
        result_count = observations.results.size();
        dispatch_count = observations.dispatches;
      }
      const auto required_count = initial_node_currency ? 1U :
        (six_consecutive ? expected_failure_count : (expected_failure_count + 1U));
      const auto required_dispatches = initial_node_currency || six_consecutive ? 0U : 1U;
      if (request_count >= required_count && result_count >= required_count &&
        dispatch_count >= required_dispatches) {break;}
      if (std::chrono::steady_clock::now() >= chain_deadline) {break;}
      std::this_thread::sleep_for(10ms);
    }
    std::vector<TagCh2DecisionRequest> requests;
    std::vector<TagCh2DecisionResult> results;
    std::size_t dispatches;
    {
      std::lock_guard<std::mutex> lock(observations.mutex);
      requests = observations.requests;
      results = observations.results;
      dispatches = observations.dispatches;
    }
    const auto required_count = initial_node_currency ? 1U :
      (six_consecutive ? expected_failure_count : (expected_failure_count + 1U));
    require(requests.size() >= required_count, "Currency recovery did not produce all expected Decision requests");
    require(results.size() >= required_count, "Algorithm did not publish all expected production results");
    if (!initial_node_currency) {
      require(requests[1].decision_id != requests[0].decision_id && requests[1].batch_id != requests[0].batch_id,
        "First recovery did not receive production-generated new identities");
    }
    if (failure_count > 0U) {
      require(requests[2].decision_id != requests[1].decision_id && requests[2].batch_id != requests[1].batch_id,
        "Recovery did not receive production-generated new identities");
      for (std::size_t failure_index = 0U; failure_index < failure_count; ++failure_index) {
        require(results[failure_index].status == TagCh2DecisionResult::STATUS_RESTART_REQUIRED &&
          results[failure_index].reason.find("INPUT_REFRESH_REQUIRED") != std::string::npos &&
          !results[failure_index].baseline_fallback,
          "Currency invalidation was not a production RESTART_REQUIRED refresh");
      }
    }
    if (six_consecutive) {
      require(dispatches == 0U, "Recovery exhaustion unexpectedly dispatched a navigation goal");
      executor->cancel(); spin_thread.join(); executor->remove_node(explorer);
      executor->remove_node(algorithm); executor->remove_node(helper);
      g_gate = nullptr; rclcpp::shutdown();
      std::cout << "PASS deterministic six-consecutive Currency recovery chain: six refreshes->recovery exhausted\n";
      return 0;
    }
    const auto successful_request_index = initial_node_currency ? 0U : expected_failure_count;
    require(results[successful_request_index].decision_id == requests[successful_request_index].decision_id &&
      results[successful_request_index].batch_id == requests[successful_request_index].batch_id &&
      results[successful_request_index].submitted_queries == 0U &&
      !results[successful_request_index].baseline_fallback &&
      (results[successful_request_index].status == TagCh2DecisionResult::STATUS_ONLINE_SELECTED ||
      results[successful_request_index].status == TagCh2DecisionResult::STATUS_FALLBACK_SELECTED),
      "Final production Decision result identity or zero-query semantics invalid");
    if (!initial_node_currency) {
      require(dispatches >= 1U, "Final production Decision did not reach Fake NavigateToPose dispatch");
    }

    const std::string evidence_directory =
      std::getenv("TAG_CH2_CHAIN_EVIDENCE_DIR") ?
      std::string(std::getenv("TAG_CH2_CHAIN_EVIDENCE_DIR")) :
      std::string("/tmp/tag_ch2_deterministic_currency_chain");
    const auto decision2_id = requests.front().decision_id;
    const auto decision3_id = requests[successful_request_index].decision_id;
    std::ifstream decision2_trace(
      evidence_directory + "/decision_" + std::to_string(decision2_id) + "_traces.json");
    std::ifstream decision3_trace(
      evidence_directory + "/decision_" + std::to_string(decision3_id) + "_traces.json");
    std::ifstream decision2_audit(
      evidence_directory + "/decision_" + std::to_string(decision2_id) + ".json");
    require(decision2_trace.good() && decision3_trace.good(),
      "production decision trace audit files were not written");
    require(decision2_audit.good(), "production Decision 2 Result audit was not written");
    const std::string audit2(
      (std::istreambuf_iterator<char>(decision2_audit)), std::istreambuf_iterator<char>());
    if (!initial_node_currency) {
      require(audit2.find("\"recoverable_raw_cost_change\": true") != std::string::npos ||
        audit2.find("\"recoverable_raw_cost_change\":true") != std::string::npos,
        "final ROS typed refresh flag was not persisted in the production audit");
    }
    const std::string trace3(
      (std::istreambuf_iterator<char>(decision3_trace)), std::istreambuf_iterator<char>());
    require(trace3.find("\"submitted_q\":0") != std::string::npos &&
      trace3.find("\"final_dp_attempted\":true") != std::string::npos &&
      (trace3.find("\"final_dp_execution_status\":\"COMPUTED\"") != std::string::npos ||
      trace3.find("\"final_dp_execution_status\":\"CACHE_HIT\"") != std::string::npos) &&
      trace3.find("\"final_adopted_dp_source\":\"BASELINE_DP_RESULT\"") != std::string::npos,
      "Final production trace lacks zero-query final DP path evidence");

    std::cout << "SEMANTIC_AB dispatches=" << dispatches << " results=" << results.size() << '\n';
    for (const auto & result : results) {
      std::cout << "SEMANTIC_AB_RESULT status=" << result.status
        << " reason=" << result.reason
        << " submitted_queries=" << result.submitted_queries
        << " baseline_fallback=" << result.baseline_fallback
        << " recoverable_raw_cost_change=" << result.recoverable_raw_cost_change
        << " matrix_revision=" << result.matrix_revision
        << " selected_source_index=" << result.selected_source_index << '\n';
    }

    if (std::getenv("TAG_CH2_RAW_COSTMAP_PAIR_OBSERVABILITY_ENABLED") != nullptr &&
      std::string(std::getenv("TAG_CH2_RAW_COSTMAP_PAIR_OBSERVABILITY_ENABLED")) == "1") {
      const auto pair_directory = std::filesystem::path(evidence_directory) / "raw_costmap_pairs";
      bool initial_event_seen = false;
      bool initial_pair_complete = false;
      for (const auto & entry : std::filesystem::directory_iterator(pair_directory)) {
        if (entry.path().extension() != ".json") {continue;}
        std::ifstream event(entry.path());
        const std::string text((std::istreambuf_iterator<char>(event)), {});
        if (text.find("\"currency_stage\":\"INITIAL_CURRENCY_") != std::string::npos) {
          initial_event_seen = true;
          initial_pair_complete = text.find("\"pair_capture_status\":\"COMPLETE\"") != std::string::npos;
          require(text.find("\"check_attempt_sequence\":") != std::string::npos,
            "initial Currency event omitted preparation attempt identity");
          require(text.find("\"terminal_result_status\":") != std::string::npos,
            "initial Currency event omitted terminal/retry classification");
        }
      }
      require(initial_event_seen, "Oracle-free initial Currency invalidation was not observed");
      require(initial_pair_complete, "initial Currency invalidation did not preserve a complete pair");
    }

    executor->cancel(); spin_thread.join(); executor->remove_node(explorer);
    executor->remove_node(algorithm); executor->remove_node(helper);
    g_gate = nullptr; rclcpp::shutdown();
    std::cout << (six_consecutive ?
      "PASS deterministic six-consecutive Currency recovery chain: six refreshes->dispatch\n" :
      (two_consecutive ?
      "PASS deterministic two-consecutive Currency recovery chain: refresh->refresh->dispatch\n" :
      "PASS deterministic initial-freeze Currency recovery chain: refresh->dispatch\n"));
    return 0;
  } catch (const std::exception & error) {
    std::cerr << "FAIL deterministic Currency ROS recovery chain: " << error.what() << '\n';
    if (executor) {executor->cancel();}
    if (spin_thread.joinable()) {spin_thread.join();}
    if (rclcpp::ok()) {rclcpp::shutdown();}
    return 1;
  }
}
