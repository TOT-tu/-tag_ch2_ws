#include "tag_ch2_ros_adapter/tag_ch2_raw_costmap_pair_observer.hpp"

#include <chrono>
#include <algorithm>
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

void require(bool condition, const std::string & message)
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
    std::size_t bin_count = 0U, json_count = 0U;
    for (const auto & entry : std::filesystem::directory_iterator(root)) {
      if (entry.path().extension() == ".bin") {++bin_count;}
      if (entry.path().extension() == ".json") {++json_count;}
    }
    require(bin_count == 1U && json_count == 1U, "pair payload identity files missing");
    const auto event_path = *std::find_if(
      std::filesystem::directory_iterator(root), std::filesystem::directory_iterator{},
      [](const auto & entry) {return entry.path().extension() == ".json";});
    std::ifstream event(event_path.path());
    const std::string event_text((std::istreambuf_iterator<char>(event)), {});
    require(event_text.find("TAG_CH2_CURRENCY_INVALIDATION_EVENT") != std::string::npos,
      "invalidation event missing");
    require(event_text.find("frozen_cost_sha256") != std::string::npos,
      "frozen hash missing");

    RawCostmapPairObserverRequest mismatch = request;
    mismatch.freeze_id = 99; mismatch.frozen_content_version = 999;
    require(observer.enqueue(mismatch), "mismatch event was rejected before classification");
    observer.flush();
    const auto mismatch_path = *std::find_if(
      std::filesystem::directory_iterator(root), std::filesystem::directory_iterator{},
      [](const auto & entry) {return entry.path().extension() == ".json" &&
        entry.path().filename().string().find("_f99_") != std::string::npos;});
    std::ifstream mismatch_event(mismatch_path.path());
    const std::string mismatch_text((std::istreambuf_iterator<char>(mismatch_event)), {});
    require(mismatch_text.find("FROZEN_PAIR_IDENTITY_MISMATCH") != std::string::npos,
      "mismatched freeze identity formed a valid pair");

    // A-T1/A-T2/A-T4/A-T7: repeated preparation observations retain event
    // metadata but reserve the immutable payload only once.
    RawCostmapPairObserver repeated(root / "repeated_preparation", 4096, 300, 64);
    for (std::size_t i = 0; i < 32U; ++i) {
      auto repeated_request = request;
      repeated_request.decision_id = 20U;
      repeated_request.freeze_id = 100U + i;
      repeated_request.observation_stage = i == 0U ? "PREPARATION_RETRY" : "TERMINAL_RETRY";
      require(repeated.enqueue(std::move(repeated_request)), "repeated preparation event was rejected");
    }
    repeated.flush();
    const auto repeated_stats = repeated.stats();
    require(repeated_stats.accepted == 32U && repeated_stats.written == 32U,
      "repeated preparation events were not retained as metadata");
    require(repeated_stats.payload_reused == 31U && repeated_stats.written_bytes > 0U &&
      repeated_stats.dropped_episode_limit == 0U,
      "repeated preparation exhausted the bounded payload budget");

    // A-T10: a full queue rejects only the diagnostic record and never
    // changes any decision state (the observer has no decision callback).
    RawCostmapPairObserver full_queue(root / "queue_full", 4096, 8192, 0);
    require(!full_queue.enqueue(request) && full_queue.stats().dropped_queue_full == 1U,
      "full observer queue was not explicitly accounted");

    // A-T11/A-T12: missing records remain traceable as events and cannot form
    // a fabricated pair.
    RawCostmapPairObserver missing(root / "missing_records", 4096, 8192, 4);
    auto missing_frozen = request; missing_frozen.decision_id = 44U; missing_frozen.frozen_cost.reset();
    require(missing.enqueue(std::move(missing_frozen)), "missing Frozen event was rejected");
    auto missing_current = request; missing_current.decision_id = 45U; missing_current.current_cost.reset();
    require(missing.enqueue(std::move(missing_current)), "missing Current event was rejected");
    missing.flush();
    require(missing.stats().dropped_missing_pair == 2U,
      "missing Frozen/Current records were not counted");
    for (const auto & entry : std::filesystem::directory_iterator(root / "missing_records")) {
      if (entry.path().extension() != ".json") {continue;}
      std::ifstream event(entry.path());
      const std::string text((std::istreambuf_iterator<char>(event)), {});
      require(text.find("FROZEN_PAIR_NOT_AVAILABLE") != std::string::npos,
        "missing record event did not preserve its drop reason");
    }

    // A-T13: an incompatible geometry is retained with qualification data;
    // it is never silently treated as a valid same-grid comparison.
    const auto incompatible = receive(store, costmap(11, 2.0));
    RawCostmapPairObserver geometry(root / "geometry", 4096, 8192, 4);
    auto geometry_request = request;
    geometry_request.decision_id = 46U;
    geometry_request.current_cost = incompatible;
    geometry_request.current_content_version = incompatible->content_version;
    geometry_request.geometry_incompatible = true;
    require(geometry.enqueue(std::move(geometry_request)), "geometry event was rejected");
    geometry.flush();
    require(geometry.stats().written == 1U,
      "geometry-incompatible event was not retained");

    RawCostmapPairObserver collision(root, 4096, 2U * 1024U * 1024U, 2);
    require(collision.enqueue(request), "collision probe was rejected before worker check");
    collision.flush();
    require(collision.stats().filename_conflicts >= 1U,
      "existing event identity was silently overwritten");
    require(collision.stats().event_write_failure >= 1U,
      "existing event target did not surface an event persistence failure");

    // A-T16: the same decision identity is scoped by run_id and cannot
    // overwrite a prior run's payload.
    auto other_run = request; other_run.run_id = 8U; other_run.decision_id = 3U;
    require(collision.enqueue(std::move(other_run)), "different-run event was rejected");
    collision.flush();
    require(collision.stats().filename_conflicts >= 1U && collision.stats().written == 2U,
      "same decision in another run did not preserve the existing identity");

    const std::vector<std::pair<RawCostmapPairObserverEventFailureInjection, const char *>> failures = {
      {RawCostmapPairObserverEventFailureInjection::OPEN, "open"},
      {RawCostmapPairObserverEventFailureInjection::WRITE, "write"},
      {RawCostmapPairObserverEventFailureInjection::FLUSH, "flush"},
      {RawCostmapPairObserverEventFailureInjection::CLOSE, "close"}};
    for (const auto & failure : failures) {
      const auto failure_root = root / (std::string("event_failure_") + failure.second);
      RawCostmapPairObserver fault_observer(failure_root, 4096, 2U * 1024U * 1024U, 2,
        nullptr, failure.first);
      require(fault_observer.enqueue(request), "fault-injection request was rejected");
      fault_observer.flush();
      const auto fault_stats = fault_observer.stats();
      require(fault_stats.written_bytes > 0U && fault_stats.event_write_failure == 1U,
        "event failure was not surfaced for injected " + std::string(failure.second));
      require(fault_stats.pair_write_failure == 0U,
        "pair write was incorrectly classified for injected event " + std::string(failure.second));
      require(std::filesystem::exists(failure_root /
        "currency_invalidation_r7_s3f3af1ecebbd1410_d3_b4_f5_o1.bin"),
        "pair payload was not retained when event write failed");
      require(std::filesystem::directory_iterator(failure_root) != std::filesystem::directory_iterator{},
        "event failure directory unexpectedly empty");
    }

    const auto shared_root = root / "shared_episode";
    auto budget = std::make_shared<RawCostmapPairObserverEpisodeBudget>(250);
    RawCostmapPairObserver first(shared_root, 4096, 250, 4, budget);
    RawCostmapPairObserver second(shared_root, 4096, 250, 4, budget);
    auto first_request = request; first_request.batch_id = 40;
    auto second_request = request; second_request.batch_id = 41;
    require(first.enqueue(first_request), "first observer did not reserve episode bytes");
    require(second.enqueue(second_request), "recreated observer did not preserve episode budget");
    first.flush(); second.flush();
    require(second.stats().payload_reused == 1U,
      "identical payload was not reused across observer recreation");
    const auto before_third = second.stats();
    auto different_payload = request;
    different_payload.current_cost = a_again;
    different_payload.current_content_version = a_again->content_version;
    require(!second.enqueue(different_payload), "episode budget reset across observer recreation");
    require(second.stats().dropped_episode_limit == before_third.dropped_episode_limit + 1,
      "episode-level budget drop was not recorded");

    const auto concurrent_root = root / "concurrent";
    RawCostmapPairObserver concurrent(concurrent_root, 4096, 2U * 1024U * 1024U, 32);
    std::vector<std::thread> producers;
    for (std::size_t t = 0; t < 4; ++t) {
      producers.emplace_back([&concurrent, request, t]() mutable {
        for (std::size_t i = 0; i < 4; ++i) {
          request.decision_id = t + 1U; request.batch_id = t * 10U + i;
          concurrent.enqueue(request);
        }
      });
    }
    for (auto & producer : producers) {producer.join();}
    concurrent.flush();
    const auto concurrent_stats = concurrent.stats();
    require(concurrent_stats.accepted == 16U && concurrent_stats.written == 16U,
      "concurrent observer writes lost or duplicated events");

    RawCostmapPairObserver performance(root / "performance", 4096, 2U * 1024U * 1024U, 64);
    std::vector<long long> enqueue_us;
    enqueue_us.reserve(40);
    for (std::size_t i = 0; i < 40; ++i) {
      auto perf_request = request; perf_request.decision_id = 100 + i; perf_request.batch_id = i;
      const auto started = std::chrono::steady_clock::now();
      require(performance.enqueue(std::move(perf_request)), "performance enqueue unexpectedly dropped");
      enqueue_us.push_back(std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now() - started).count());
    }
    performance.flush();
    std::sort(enqueue_us.begin(), enqueue_us.end());
    std::cout << "PERF enqueue_samples=" << enqueue_us.size()
      << " median_us=" << enqueue_us[enqueue_us.size() / 2]
      << " p95_us=" << enqueue_us[(enqueue_us.size() * 95U) / 100U]
      << " max_us=" << enqueue_us.back()
      << " worker_written=" << performance.stats().written
      << " worker_write_time_ns=" << performance.stats().write_time.count()
      << " queue_high_watermark=" << performance.stats().queue_high_watermark
      << " written_bytes=" << performance.stats().written_bytes
      << " reserved_bytes=" << performance.stats().reserved_bytes
      << " dropped_queue_full=" << performance.stats().dropped_queue_full
      << " dropped_record_limit=" << performance.stats().dropped_record_limit
      << " dropped_episode_limit=" << performance.stats().dropped_episode_limit
      << " dropped_write_failure=" << performance.stats().dropped_write_failure << '\n';

    RawCostmapPairObserver bounded(root / "bounded", 8, 8, 1);
    require(!bounded.enqueue(request), "oversized pair bypassed record limit");
    require(bounded.stats().dropped_record_limit == 1, "record-limit drop not counted");
    std::cout << "PASS raw costmap paired observer contract\n";
    return 0;
  } catch (const std::exception & error) {
    std::cerr << "FAIL " << error.what() << '\n'; return 1;
  }
}
