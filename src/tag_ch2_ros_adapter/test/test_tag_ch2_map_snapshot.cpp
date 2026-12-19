#include "tag_ch2_ros_adapter/tag_ch2_map_snapshot.hpp"
#include "tag_ch2_path_refinement/tag_ch2_risk_features.hpp"

#include <cmath>
#include <functional>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <vector>

namespace
{
using namespace tag_ch2;
using namespace tag_ch2::ros_adapter;
constexpr std::int64_t kSecond = 1000000000LL;
constexpr double kPi = 3.14159265358979323846;

void check(bool condition, const char * message)
{
  if (!condition) {throw std::runtime_error(message);}
}

template<typename Function>
void rejected(Function function)
{
  try {function();} catch (const std::invalid_argument &) {return;}
  throw std::runtime_error("invalid input was accepted");
}

nav_msgs::msg::OccupancyGrid occupancy(double angle = 0)
{
  nav_msgs::msg::OccupancyGrid message;
  message.header.frame_id = "map";
  message.header.stamp.sec = 10;
  message.info.width = 5;
  message.info.height = 5;
  message.info.resolution = 1;
  message.info.origin.orientation.z = std::sin(angle / 2);
  message.info.origin.orientation.w = std::cos(angle / 2);
  message.data.assign(25, 0);
  return message;
}

nav2_msgs::msg::Costmap costmap(double angle = 0)
{
  nav2_msgs::msg::Costmap message;
  message.header.frame_id = "map";
  message.header.stamp.sec = 10;
  message.metadata.size_x = 5;
  message.metadata.size_y = 5;
  message.metadata.resolution = 1;
  message.metadata.origin.orientation.z = std::sin(angle / 2);
  message.metadata.origin.orientation.w = std::cos(angle / 2);
  message.data.assign(25, 0);
  return message;
}

RiskFeatureResult risk(const MapSnapshot & snapshot, Point2d a, Point2d b, double radius)
{
  FastCorridorWorkspace workspace;
  const auto & geometry = snapshot.occupancy->grid->geometry();
  return compute_corridor_risk(*snapshot.occupancy->grid, *snapshot.cost->grid,
    map_local_to_world(geometry, a), map_local_to_world(geometry, b), radius,
    65, {0.4, 0.2, 0.4}, workspace);
}
}  // namespace

int main()
{
  using namespace tag_ch2;
  using namespace tag_ch2::ros_adapter;
  static_assert(std::is_const_v<std::remove_reference_t<decltype(
    *std::declval<OccupancyRecord>().grid)>>);
  static_assert(std::is_const_v<std::remove_reference_t<decltype(
    *std::declval<CaptureResult>().snapshot)>>);
  unsigned cases = 0;
  auto test = [&](const char * name, const std::function<void()> & body) {
      body(); ++cases; std::cout << "PASS " << name << '\n';
    };
  try {
    test("occupancy_conversion_deep_copy_and_yaw", []() {
      for (double angle : {-kPi, -0.7, 0.0, 0.7, kPi}) {
        check(std::abs(adapt_occupancy_map(occupancy(angle)).grid->geometry().yaw - angle)
          < 1e-12, "occupancy yaw changed");
        check(std::abs(adapt_raw_costmap(costmap(angle)).grid->geometry().yaw - angle)
          < 1e-12, "costmap yaw changed");
      }
      auto message = occupancy(kPi / 4);
      message.info.origin.position.x = 3;
      message.info.origin.position.y = -7;
      message.info.origin.position.z = 0.2;
      message.info.map_load_time.sec = 2;
      message.data[12] = -1;
      auto adapted = adapt_occupancy_map(message);
      message.data[12] = 100;
      check(adapted.grid->value(12) == -1, "input message aliases immutable grid");
      check(adapted.metadata.frame_id == "map" && adapted.metadata.stamp_ns == 10 * kSecond &&
        adapted.metadata.map_load_time_ns == 2 * kSecond && adapted.metadata.origin_z == 0.2,
        "occupancy metadata lost");
      check(std::abs(adapted.grid->geometry().yaw - kPi / 4) < 1e-12, "yaw lost");
      check(adapted.grid->geometry().origin.x == 3, "origin lost");
    });
    test("raw_cost_conversion_preserves_all_uint8_codes", []() {
      auto message = costmap();
      message.metadata.size_x = 16;
      message.metadata.size_y = 16;
      message.metadata.update_time.sec = 3;
      message.metadata.map_load_time.sec = 2;
      message.data.resize(256);
      for (unsigned i = 0; i < 256; ++i) {message.data[i] = static_cast<std::uint8_t>(i);}
      auto adapted = adapt_raw_costmap(message);
      for (unsigned i = 0; i < 256; ++i) {
        check(adapted.grid->value(i) == i, "raw cost encoding changed");
      }
      message.data[255] = 0;
      check(adapted.grid->value(255) == 255 && adapted.metadata.update_time_ns == 3 * kSecond,
        "cost data aliases message or update metadata lost");
    });
    test("invalid_sizes_resolutions_lengths_encodings", []() {
      auto a = occupancy(); a.info.width = 0;
      rejected([&]() {(void)adapt_occupancy_map(a);});
      a = occupancy(); a.info.height = 0;
      rejected([&]() {(void)adapt_occupancy_map(a);});
      a = occupancy(); a.info.resolution = 0;
      rejected([&]() {(void)adapt_occupancy_map(a);});
      a = occupancy(); a.info.resolution = std::numeric_limits<float>::infinity();
      rejected([&]() {(void)adapt_occupancy_map(a);});
      a = occupancy(); a.data.pop_back();
      rejected([&]() {(void)adapt_occupancy_map(a);});
      a = occupancy(); a.data.push_back(0);
      rejected([&]() {(void)adapt_occupancy_map(a);});
      for (auto value : {-2, 101}) {
        a = occupancy(); a.data[0] = static_cast<std::int8_t>(value);
        rejected([&]() {(void)adapt_occupancy_map(a);});
      }
      auto c = costmap(); c.metadata.size_y = 0;
      rejected([&]() {(void)adapt_raw_costmap(c);});
      c = costmap(); c.data.pop_back();
      rejected([&]() {(void)adapt_raw_costmap(c);});
      c = costmap(); c.data.push_back(0);
      rejected([&]() {(void)adapt_raw_costmap(c);});
    });
    test("invalid_pose_quaternion_frame_and_time", []() {
      auto a = occupancy(); a.info.origin.position.x = std::numeric_limits<double>::infinity();
      rejected([&]() {(void)adapt_occupancy_map(a);});
      a = occupancy(); a.info.origin.position.z = std::numeric_limits<double>::quiet_NaN();
      rejected([&]() {(void)adapt_occupancy_map(a);});
      a = occupancy(); a.info.origin.orientation.w = 0;
      rejected([&]() {(void)adapt_occupancy_map(a);});
      a = occupancy(); a.info.origin.orientation.w = 2;
      rejected([&]() {(void)adapt_occupancy_map(a);});
      a = occupancy(); a.info.origin.orientation.x = std::sin(0.01);
      a.info.origin.orientation.w = std::cos(0.01);
      rejected([&]() {(void)adapt_occupancy_map(a);});
      a = occupancy(); a.info.origin.orientation.z = std::numeric_limits<double>::quiet_NaN();
      rejected([&]() {(void)adapt_occupancy_map(a);});
      a = occupancy(); a.header.frame_id.clear();
      rejected([&]() {(void)adapt_occupancy_map(a);});
      a = occupancy(); a.header.frame_id = "  ";
      rejected([&]() {(void)adapt_occupancy_map(a);});
      a = occupancy(); a.header.stamp.nanosec = 1000000000U;
      rejected([&]() {(void)adapt_occupancy_map(a);});
      a = occupancy(); a.header.stamp.sec = -1;
      rejected([&]() {(void)adapt_occupancy_map(a);});
      auto c = costmap(); c.metadata.update_time.sec = -1;
      rejected([&]() {(void)adapt_raw_costmap(c);});
      c = costmap(); c.metadata.origin.orientation.w = 0;
      rejected([&]() {(void)adapt_raw_costmap(c);});
      c = costmap(); c.header.frame_id.clear();
      rejected([&]() {(void)adapt_raw_costmap(c);});
    });
    test("waiting_and_frame_mismatch", []() {
      MapSnapshotStore store;
      check(store.capture(10 * kSecond).status == SnapshotStatus::WAITING_FOR_OCCUPANCY,
        "missing occupancy state");
      store.receive_occupancy(occupancy(), 10 * kSecond);
      check(store.capture(10 * kSecond).status == SnapshotStatus::WAITING_FOR_COST,
        "missing cost state");
      auto c = costmap(); c.header.frame_id = "odom";
      store.receive_cost(c, 10 * kSecond);
      auto capture = store.capture(10 * kSecond);
      check(capture.status == SnapshotStatus::FRAME_MISMATCH && !capture.snapshot,
        "mismatched frames paired");
    });
    test("timestamp_delta_freshness_future_and_policy", []() {
      FreshnessPolicy policy;
      policy.max_timestamp_delta_ns = kSecond;
      MapSnapshotStore store(policy);
      auto a = occupancy(); a.header.stamp.sec = 9;
      store.receive_occupancy(a, 10 * kSecond);
      store.receive_cost(costmap(), 10 * kSecond);
      auto capture = store.capture(10 * kSecond);
      check(capture.status == SnapshotStatus::VALID &&
        capture.snapshot->timestamp_delta_ns == kSecond, "timestamp delta or equality boundary");
      check(store.capture(16 * kSecond).status == SnapshotStatus::STALE_OCCUPANCY,
        "stale occupancy accepted");
      MapSnapshotStore skew(policy);
      a.header.stamp.sec = 8;
      skew.receive_occupancy(a, 10 * kSecond); skew.receive_cost(costmap(), 10 * kSecond);
      check(skew.capture(10 * kSecond).status == SnapshotStatus::TIMESTAMP_SKEW,
        "skew accepted");
      MapSnapshotStore stale_cost;
      auto c = costmap(); c.header.stamp.sec = 4;
      stale_cost.receive_occupancy(occupancy(), 10 * kSecond);
      stale_cost.receive_cost(c, 10 * kSecond);
      check(stale_cost.capture(10 * kSecond).status == SnapshotStatus::STALE_COST,
        "stale cost accepted");
      MapSnapshotStore future;
      a = occupancy(); a.header.stamp.sec = 11;
      future.receive_occupancy(a, 10 * kSecond); future.receive_cost(costmap(), 10 * kSecond);
      check(future.capture(10 * kSecond).status == SnapshotStatus::FUTURE_OCCUPANCY,
        "future occupancy accepted");
      MapSnapshotStore future_cost;
      future_cost.receive_occupancy(occupancy(), 10 * kSecond);
      c = costmap(); c.header.stamp.sec = 11; future_cost.receive_cost(c, 10 * kSecond);
      check(future_cost.capture(10 * kSecond).status == SnapshotStatus::FUTURE_COST,
        "future cost accepted");
      policy.max_cost_age_ns = -1;
      rejected([&]() {MapSnapshotStore invalid(policy);});
    });
    test("receive_content_versions_and_pointer_reuse", []() {
      MapSnapshotStore store;
      auto a = occupancy(); auto c = costmap();
      store.receive_occupancy(a, 10 * kSecond); store.receive_cost(c, 10 * kSecond);
      auto first = store.capture(10 * kSecond).snapshot;
      a.header.stamp.nanosec = 100; c.metadata.update_time.sec = 2;
      store.receive_occupancy(a, 10 * kSecond); store.receive_cost(c, 10 * kSecond);
      auto same = store.capture(10 * kSecond).snapshot;
      check(same->occupancy->receive_version == 2 && same->cost->receive_version == 2 &&
        same->occupancy->content_version == 1 && same->cost->content_version == 1,
        "metadata-only updates changed content versions");
      check(same->occupancy->grid == first->occupancy->grid &&
        same->cost->grid == first->cost->grid, "equal grids were not shared");
      a.data[12] = 100; c.data[12] = 255;
      store.receive_occupancy(a, 10 * kSecond); store.receive_cost(c, 10 * kSecond);
      auto changed = store.capture(10 * kSecond).snapshot;
      check(changed->occupancy->content_version == 2 && changed->cost->content_version == 2 &&
        first->occupancy->grid->value(12) == 0 && first->cost->grid->value(12) == 0,
        "content versions or old snapshot changed");
      check(first->occupancy->metadata.stamp_ns == 10 * kSecond &&
        first->cost->metadata.update_time_ns == 0, "old snapshot metadata overwritten");
      a.info.origin.position.x = 1;
      store.receive_occupancy(a, 10 * kSecond);
      check(store.counters().occupancy_content == 3, "geometry update not versioned");
      check(first->snapshot_id != same->snapshot_id, "snapshot IDs repeated");
    });
    test("same_epoch_out_of_order_headers_do_not_replace_newer_maps", []() {
      MapSnapshotStore store;
      auto newest_occupancy = occupancy();
      auto newest_cost = costmap();
      newest_occupancy.header.stamp.sec = 12;
      newest_cost.header.stamp.sec = 12;
      newest_occupancy.data[4] = 80;
      newest_cost.data[4] = 254;
      store.receive_occupancy(newest_occupancy, 12 * kSecond);
      store.receive_cost(newest_cost, 12 * kSecond);

      auto older_occupancy = occupancy();
      auto older_cost = costmap();
      older_occupancy.header.stamp.sec = 11;
      older_cost.header.stamp.sec = 11;
      older_occupancy.data[4] = 20;
      older_cost.data[4] = 1;
      store.receive_occupancy(older_occupancy, 12 * kSecond);
      store.receive_cost(older_cost, 12 * kSecond);

      const auto capture = store.capture(12 * kSecond);
      check(capture.status == SnapshotStatus::VALID &&
        capture.snapshot->occupancy->metadata.stamp_ns == 12 * kSecond &&
        capture.snapshot->cost->metadata.stamp_ns == 12 * kSecond &&
        capture.snapshot->occupancy->grid->value(4) == 80 &&
        capture.snapshot->cost->grid->value(4) == 254,
        "an older same-epoch header replaced a newer map record");
      check(store.counters().occupancy_receive == 2 &&
        store.counters().cost_receive == 2 &&
        store.counters().occupancy_content == 1 &&
        store.counters().cost_content == 1,
        "ignored out-of-order receives changed content versions or were not counted");
    });
    test("all_geometry_fields_participate_in_exact_content_comparison", []() {
      MapSnapshotStore store;
      auto a = occupancy();
      store.receive_occupancy(a, 10 * kSecond);
      a.info.width = 1; a.info.height = 25;
      store.receive_occupancy(a, 10 * kSecond);
      a.info.resolution = 0.5;
      store.receive_occupancy(a, 10 * kSecond);
      a.info.origin.position.y = 1;
      store.receive_occupancy(a, 10 * kSecond);
      a.info.origin.orientation.z = std::sin(0.3);
      a.info.origin.orientation.w = std::cos(0.3);
      store.receive_occupancy(a, 10 * kSecond);
      check(store.counters().occupancy_content == 5, "geometry field ignored");
    });
    test("invalid_receive_counts_and_invalidates_stream_without_touching_frozen_data", []() {
      MapSnapshotStore store;
      store.receive_occupancy(occupancy(), 10 * kSecond);
      store.receive_cost(costmap(), 10 * kSecond);
      auto frozen = store.capture(10 * kSecond).snapshot;
      auto a = occupancy(); a.data[0] = -2;
      rejected([&]() {store.receive_occupancy(a, 10 * kSecond);});
      check(store.counters().occupancy_receive == 2 && store.counters().occupancy_content == 1,
        "invalid receive counter wrong");
      check(store.capture(10 * kSecond).status == SnapshotStatus::WAITING_FOR_OCCUPANCY &&
        frozen->occupancy->grid->value(0) == 0, "invalid input reused current or mutated old grid");
    });
    test("clock_rollback_epoch_fences_and_old_snapshot_survives", []() {
      MapSnapshotStore store;
      store.receive_occupancy(occupancy(), 10 * kSecond);
      store.receive_cost(costmap(), 10 * kSecond);
      auto old = store.capture(10 * kSecond).snapshot;
      check(store.capture(0).status == SnapshotStatus::WAITING_FOR_OCCUPANCY,
        "old epoch maps leaked through rollback");
      check(store.counters().epoch == 1 && !store.is_current_epoch(*old), "epoch did not change");
      auto a = occupancy(); a.header.stamp.sec = 0;
      auto c = costmap(); c.header.stamp.sec = 0;
      store.receive_occupancy(a, 0);
      check(store.capture(0).status == SnapshotStatus::WAITING_FOR_COST, "old cost crossed epoch");
      store.receive_cost(c, 0);
      auto current = store.capture(0).snapshot;
      check(current && current->epoch == 1 && old->epoch == 0 &&
        current->occupancy->content_version == 1 && current->cost->content_version == 1,
        "epoch or same-content versions wrong");
      check(old->occupancy->metadata.stamp_ns == 10 * kSecond, "old snapshot overwritten");
      // A queued old-epoch stamp cannot become a usable new-epoch pair.
      store.receive_cost(costmap(), 0);
      check(store.capture(0).status == SnapshotStatus::FUTURE_COST,
        "queued pre-reset message accepted as a current pair");
    });
    test("risk_zero_missing_and_expected_three_feature_score", []() {
      MapSnapshotStore store;
      auto a = occupancy(); auto c = costmap();
      store.receive_occupancy(a, 10 * kSecond); store.receive_cost(c, 10 * kSecond);
      auto frozen = store.capture(10 * kSecond).snapshot;
      auto zero = risk(*frozen, {1.5, 2.5}, {3.5, 2.5}, 0);
      check(zero.status == RiskFeatureStatus::VALID && zero.risk_score == 0.0, "zero risk missing");
      check(risk(*frozen, {0, 2}, {2, 2}, 0.1).status == RiskFeatureStatus::TRUNCATED,
        "truncated propagation");
      auto empty = risk(*frozen, {1, 1}, {1, 1}, 0);
      check(empty.status == RiskFeatureStatus::EMPTY_CORRIDOR && !empty.risk_score,
        "empty propagation");
      a.data[11] = 80; a.data[12] = -1; a.data[13] = 20;
      c.data[11] = 0; c.data[12] = 127; c.data[13] = 254;
      store.receive_occupancy(a, 10 * kSecond); store.receive_cost(c, 10 * kSecond);
      auto actual = risk(*store.capture(10 * kSecond).snapshot, {1.5, 2.5}, {3.5, 2.5}, 0);
      check(std::abs(*actual.risk_score - 0.4) < 1e-12 &&
        std::abs(*actual.occupied_ratio - 1.0 / 3) < 1e-12 &&
        std::abs(*actual.unknown_ratio - 1.0 / 3) < 1e-12 && actual.cost_exposure == 0.5,
        "adapted three feature score differs");
      c.data.assign(25, 255); store.receive_cost(c, 10 * kSecond);
      auto missing = risk(*store.capture(10 * kSecond).snapshot, {1.5, 2.5}, {3.5, 2.5}, 0);
      check(missing.status == RiskFeatureStatus::NO_VALID_COST && !missing.risk_score &&
        missing.occupied_ratio.has_value(), "no-valid-cost propagation");
      check(risk(*frozen, {1.5, 2.5}, {3.5, 2.5}, 0).risk_score == 0.0,
        "new messages changed old snapshot risk");
    });
    test("explicit_clock_jump_notification_clears_both_streams", []() {
      MapSnapshotStore store;
      store.receive_occupancy(occupancy(), 10 * kSecond);
      store.receive_cost(costmap(), 10 * kSecond);
      auto old = store.capture(10 * kSecond).snapshot;
      store.notify_time_reset();
      check(!store.is_current_epoch(*old) && store.counters().epoch == 1 &&
        store.capture(0).status == SnapshotStatus::WAITING_FOR_OCCUPANCY,
        "clock callback did not fence records");
      check(old->occupancy->grid->value(12) == 0, "clock callback changed old snapshot");
    });
    test("different_resolution_origin_and_yaw_use_existing_spatial_mapping", []() {
      auto a = occupancy(0.3);
      a.info.origin.position.x = 3; a.info.origin.position.y = -7;
      auto c = costmap(0.3 + kPi / 2);
      c.metadata.resolution = 0.5; c.metadata.size_x = 10; c.metadata.size_y = 10;
      const auto geometry = adapt_occupancy_map(a).grid->geometry();
      const auto origin = map_local_to_world(geometry, {5, 0});
      c.metadata.origin.position.x = origin.x; c.metadata.origin.position.y = origin.y;
      c.data.assign(100, 0); c.data[75] = 0; c.data[55] = 127; c.data[35] = 254;
      MapSnapshotStore store;
      store.receive_occupancy(a, 10 * kSecond); store.receive_cost(c, 10 * kSecond);
      auto result = risk(*store.capture(10 * kSecond).snapshot, {1.5, 2.5}, {3.5, 2.5}, 0);
      check(result.status == RiskFeatureStatus::VALID && result.cost_exposure == 0.5 &&
        result.cost_features.mapped_cost_indices ==
        std::vector<std::optional<std::size_t>>({75U, 55U, 35U}), "dual map geometry ignored");
    });
    test("independent_streams_mutex_serialized_receivers", []() {
      MapSnapshotStore store;
      std::thread first([&]() {
        for (int i = 0; i < 100; ++i) {store.receive_occupancy(occupancy(), 10 * kSecond);}
      });
      std::thread second([&]() {
        for (int i = 0; i < 100; ++i) {store.receive_cost(costmap(), 10 * kSecond);}
      });
      first.join(); second.join();
      auto result = store.capture(10 * kSecond);
      check(result.status == SnapshotStatus::VALID &&
        store.counters().occupancy_receive == 100 && store.counters().cost_receive == 100 &&
        store.counters().occupancy_content == 1 && store.counters().cost_content == 1,
        "stream versions raced");
    });
    std::cout << "B2.1 adapter/snapshot cases passed: " << cases << '\n';
    return 0;
  } catch (const std::exception & error) {
    std::cerr << "B2.1 failure after " << cases << " cases: " << error.what() << '\n';
    return 1;
  }
}
