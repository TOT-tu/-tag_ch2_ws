#pragma once

#include "tag_ch2_ros_adapter/tag_ch2_map_adapter.hpp"

#include <cstdint>
#include <chrono>
#include <memory>
#include <mutex>
#include <optional>
#include <string>

namespace tag_ch2::ros_adapter
{
template<typename Grid>
struct MapRecord
{
  const std::shared_ptr<const Grid> grid;
  const MapMetadata metadata;
  const std::uint64_t receive_version;
  const std::uint64_t content_version;
  const std::uint64_t epoch;
  const std::int64_t received_sim_time_ns;
  const std::chrono::steady_clock::time_point received_steady_time;
};
using OccupancyRecord = MapRecord<ValidatedOccupancyGrid>;
using CostRecord = MapRecord<ValidatedCostGrid>;

struct MapSnapshot
{
  const std::shared_ptr<const OccupancyRecord> occupancy;
  const std::shared_ptr<const CostRecord> cost;
  const std::uint64_t snapshot_id;
  const std::uint64_t epoch;
  const std::int64_t simulation_time_ns;
  const std::int64_t timestamp_delta_ns;
};

struct FreshnessPolicy
{
  std::optional<std::int64_t> max_occupancy_age_ns{5000000000LL};
  std::optional<std::int64_t> max_cost_age_ns{5000000000LL};
  std::optional<std::int64_t> max_timestamp_delta_ns{2000000000LL};
  std::int64_t future_tolerance_ns{250000000LL};
};

enum class SnapshotStatus
{
  VALID, WAITING_FOR_OCCUPANCY, WAITING_FOR_COST, FRAME_MISMATCH,
  STALE_OCCUPANCY, STALE_COST, TIMESTAMP_SKEW, FUTURE_OCCUPANCY, FUTURE_COST
};
const char * to_string(SnapshotStatus status);

struct CaptureResult
{
  SnapshotStatus status;
  std::shared_ptr<const MapSnapshot> snapshot;
  std::string reason;
};

struct VersionCounters
{
  std::uint64_t occupancy_receive{};
  std::uint64_t occupancy_content{};
  std::uint64_t cost_receive{};
  std::uint64_t cost_content{};
  std::uint64_t epoch{};
  std::uint64_t snapshots{};
};

struct MapStoreObservation
{
  std::shared_ptr<const MapSnapshot> current_snapshot;
  std::shared_ptr<const OccupancyRecord> occupancy;
  std::shared_ptr<const CostRecord> cost;
  VersionCounters versions;
};

enum class SnapshotCurrencyStatus
{
  CURRENT,
  EPOCH_CHANGED,
  OCCUPANCY_UNAVAILABLE,
  COST_UNAVAILABLE,
  OCCUPANCY_CONTENT_CHANGED,
  COST_CONTENT_CHANGED
};
const char * to_string(SnapshotCurrencyStatus status);

// Mutex-serialized ingestion/capture. Returned objects have no mutable alias.
// Invalid messages count as receives, invalidate that stream's current record,
// and throw; a new valid message is required before capture can succeed.
class MapSnapshotStore
{
public:
  explicit MapSnapshotStore(FreshnessPolicy policy = {});
  void receive_occupancy(const nav_msgs::msg::OccupancyGrid &, std::int64_t sim_now_ns);
  void receive_cost(const nav2_msgs::msg::Costmap &, std::int64_t sim_now_ns);
  void receive_occupancy(const nav_msgs::msg::OccupancyGrid &, std::int64_t sim_now_ns,
    std::chrono::steady_clock::time_point received_steady_time);
  void receive_cost(const nav2_msgs::msg::Costmap &, std::int64_t sim_now_ns,
    std::chrono::steady_clock::time_point received_steady_time);
  void observe_simulation_time(std::int64_t sim_now_ns);
  // For a ROS clock jump callback: reset without reading a clock while its
  // internal lock may be held. Clears both streams and fences old snapshots.
  void notify_time_reset();
  CaptureResult capture(std::int64_t sim_now_ns);
  VersionCounters counters() const;
  MapStoreObservation observe() const;
  bool is_current_epoch(const MapSnapshot &) const;
  SnapshotCurrencyStatus currency(const MapSnapshot &) const;

private:
  void observe_locked(std::int64_t sim_now_ns);
  FreshnessPolicy policy_;
  mutable std::mutex mutex_;
  std::optional<std::int64_t> last_sim_time_ns_;
  VersionCounters versions_;
  std::shared_ptr<const OccupancyRecord> occupancy_;
  std::shared_ptr<const CostRecord> cost_;
  // Exact content comparison remains available across an epoch reset, while
  // current records are cleared so epochs can never be paired.
  std::shared_ptr<const OccupancyRecord> previous_occupancy_;
  std::shared_ptr<const CostRecord> previous_cost_;
};
}  // namespace tag_ch2::ros_adapter
