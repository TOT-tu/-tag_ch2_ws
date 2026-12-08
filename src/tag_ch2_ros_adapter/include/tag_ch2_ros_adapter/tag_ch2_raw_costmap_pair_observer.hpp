#pragma once

#include "tag_ch2_ros_adapter/tag_ch2_online_admission.hpp"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>

namespace tag_ch2::ros_adapter
{

struct RawCostmapPairObserverRequest
{
  std::uint64_t run_id{};
  std::string session_id;
  std::uint64_t decision_id{};
  std::uint64_t batch_id{};
  std::uint64_t freeze_id{};
  std::uint64_t map_epoch{};
  std::uint64_t frozen_content_version{};
  std::uint64_t current_content_version{};
  std::string observation_stage;
  FullCurrencyStatus currency_status{FullCurrencyStatus::INDETERMINATE};
  bool raw_cost_changed{};
  bool occupancy_changed{};
  bool geometry_incompatible{};
  std::chrono::steady_clock::time_point freeze_steady_time{};
  std::chrono::steady_clock::time_point invalidation_steady_time{};
  std::size_t planner_query_count{};
  std::chrono::steady_clock::duration planner_query_elapsed{};
  std::size_t check_attempt_sequence{};
  std::string terminal_result_status;
  std::string deduplication_reason;
  std::shared_ptr<const CostRecord> frozen_cost;
  std::shared_ptr<const CostRecord> current_cost;
};

struct RawCostmapPairObserverStats
{
  std::size_t accepted{};
  std::size_t written{};
  std::size_t dropped_queue_full{};
  std::size_t dropped_record_limit{};
  std::size_t dropped_episode_limit{};
  std::size_t dropped_missing_pair{};
  std::size_t queue_high_watermark{};
  std::size_t queued{};
  std::size_t written_bytes{};
  std::chrono::steady_clock::duration write_time{};
  std::size_t dropped_write_failure{};
  std::size_t pair_write_failure{};
  std::size_t event_write_failure{};
  std::size_t filename_conflicts{};
  std::size_t reserved_bytes{};
  std::size_t outstanding_bytes{};
  std::size_t payload_reused{};
};

// Shared across observer instances belonging to one episode. This preserves
// the episode payload budget even when the production node rebuilds an
// observer for a new Decision.
struct RawCostmapPairObserverEpisodeBudget
{
  explicit RawCostmapPairObserverEpisodeBudget(std::size_t limit) : max_bytes(limit) {}
  const std::size_t max_bytes;
  mutable std::mutex mutex;
  std::size_t reserved_bytes{};
  // A payload identity is shared across observer instances in one episode.
  // The first accepted event owns the bounded bytes; later events retain
  // their event metadata and reference the immutable payload path.
  std::unordered_map<std::string, std::filesystem::path> payload_paths;
};

enum class RawCostmapPairObserverEventFailureInjection
{
  NONE,
  OPEN,
  WRITE,
  FLUSH,
  CLOSE
};

// Bounded asynchronous diagnostic sink. It owns no Currency truth and never
// changes a decision result; it only retains immutable CostRecord payloads
// observed at the Currency gate and writes complete pair files off-thread.
class RawCostmapPairObserver final
{
public:
  RawCostmapPairObserver(
    std::filesystem::path output_directory,
    std::size_t max_record_bytes = 256U * 1024U,
    std::size_t max_episode_bytes = 2U * 1024U * 1024U,
    std::size_t max_queue_records = 8U,
    std::shared_ptr<RawCostmapPairObserverEpisodeBudget> episode_budget = nullptr,
    RawCostmapPairObserverEventFailureInjection event_failure_injection =
    RawCostmapPairObserverEventFailureInjection::NONE);
  ~RawCostmapPairObserver();

  RawCostmapPairObserver(const RawCostmapPairObserver &) = delete;
  RawCostmapPairObserver & operator=(const RawCostmapPairObserver &) = delete;

  bool enqueue(RawCostmapPairObserverRequest request);
  void flush();
  RawCostmapPairObserverStats stats() const;

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace tag_ch2::ros_adapter
