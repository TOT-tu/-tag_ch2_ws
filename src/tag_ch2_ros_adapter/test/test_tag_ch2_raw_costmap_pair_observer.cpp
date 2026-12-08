#include "tag_ch2_ros_adapter/tag_ch2_raw_costmap_pair_observer.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <thread>

namespace
{
using namespace tag_ch2::ros_adapter;
constexpr std::int64_t kSecond = 1000000000LL;

nav2_msgs::msg::Costmap costmap(std::uint8_t value = 0, double resolution = 1.0)
{
  nav2_msgs::msg::Costmap message;
  message.header.frame_id = "map"; message.header.stamp.sec = 10;
  message.metadata.size_x = 4; message.metadata.size_y = 4;
  message.metadata.resolution = resolution; message.data.assign(16, value);
  return message;
}

std::shared_ptr<const CostRecord> receive(MapSnapshotStore & store, const nav2_msgs::msg::Costmap & message)
{
  store.receive_cost(message, 10 * kSecond);
  return store.observe().cost;
}

void require(bool condition, const char * message)
{
  if (!condition) {throw std::runtime_error(message);}
}
}

int main()
{
  try {
    const auto root = std::filesystem::temp_directory_path() /
      "tag_ch2_raw_costmap_pair_observer_contract";
    std::filesystem::remove_all(root);
    MapSnapshotStore store;
    const auto a = receive(store, costmap(0));
    const auto b = receive(store, costmap(9));
    const auto a_again = receive(store, costmap(0));
    require(a->content_version != b->content_version && b->content_version != a_again->content_version,
      "A-B-A content versions were not separated");
    require(a->grid->value(0) == 0 && b->grid->value(0) == 9 && a_again->grid->value(0) == 0,
      "A-B-A payload was not preserved");

    RawCostmapPairObserver observer(root, 4096, 8192, 2);
    const auto now = std::chrono::steady_clock::now();
    RawCostmapPairObserverRequest request;
    request.run_id = 7; request.session_id = "session"; request.decision_id = 3;
    request.batch_id = 4; request.freeze_id = 5; request.map_epoch = a->epoch;
    request.frozen_content_version = a->content_version;
    request.current_content_version = b->content_version;
    request.observation_stage = "DECISION"; request.currency_status = FullCurrencyStatus::STALE;
    request.raw_cost_changed = true; request.freeze_steady_time = now;
    request.invalidation_steady_time = now; request.frozen_cost = a; request.current_cost = b;
    require(observer.enqueue(request), "valid pair was rejected");
    observer.flush();
    const auto stats = observer.stats();
    require(stats.accepted == 1 && stats.written == 1 && stats.written_bytes > 0,
      "valid pair was not written");
    require(std::filesystem::exists(root / "currency_invalidation_1_d3_f5_b4.bin"), "pair payload missing");
    std::ifstream event(root / "currency_invalidation_1_d3_f5_b4.json");
    const std::string event_text((std::istreambuf_iterator<char>(event)), {});
    require(event_text.find("TAG_CH2_CURRENCY_INVALIDATION_EVENT") != std::string::npos,
      "invalidation event missing");
    require(event_text.find("frozen_cost_sha256") != std::string::npos,
      "frozen hash missing");

    RawCostmapPairObserverRequest mismatch = request;
    mismatch.freeze_id = 99; mismatch.frozen_content_version = 999;
    require(observer.enqueue(mismatch), "mismatch event was rejected before classification");
    observer.flush();
    std::ifstream mismatch_event(root / "currency_invalidation_2_d3_f99_b4.json");
    const std::string mismatch_text((std::istreambuf_iterator<char>(mismatch_event)), {});
    require(mismatch_text.find("FROZEN_PAIR_IDENTITY_MISMATCH") != std::string::npos,
      "mismatched freeze identity formed a valid pair");

    RawCostmapPairObserver bounded(root / "bounded", 8, 8, 1);
    require(!bounded.enqueue(request), "oversized pair bypassed record limit");
    require(bounded.stats().dropped_record_limit == 1, "record-limit drop not counted");
    std::cout << "PASS raw costmap paired observer contract\n";
    return 0;
  } catch (const std::exception & error) {
    std::cerr << "FAIL " << error.what() << '\n'; return 1;
  }
}
