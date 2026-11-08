#include "tag_ch2_ros_adapter/tag_ch2_map_snapshot.hpp"

#include <limits>
#include <stdexcept>
#include <utility>

namespace tag_ch2::ros_adapter
{
namespace
{
std::uint64_t next(std::uint64_t value)
{
  if (value == std::numeric_limits<std::uint64_t>::max()) {
    throw std::overflow_error("snapshot version counter exhausted");
  }
  return value + 1;
}

template<typename Grid>
bool same_content(const std::shared_ptr<const MapRecord<Grid>> & previous,
  const AdaptedMap<Grid> & current)
{
  if (!previous || previous->metadata.frame_id != current.metadata.frame_id ||
    previous->metadata.origin_z != current.metadata.origin_z ||
    !grid_geometry_exactly_equal(previous->grid->geometry(), current.grid->geometry()) ||
    previous->grid->cell_count() != current.grid->cell_count())
  {
    return false;
  }
  for (std::size_t i = 0; i < current.grid->cell_count(); ++i) {
    if (previous->grid->value(i) != current.grid->value(i)) {return false;}
  }
  return true;
}
}  // namespace

const char * to_string(SnapshotStatus status)
{
  switch (status) {
    case SnapshotStatus::VALID: return "VALID";
    case SnapshotStatus::WAITING_FOR_OCCUPANCY: return "WAITING_FOR_OCCUPANCY";
    case SnapshotStatus::WAITING_FOR_COST: return "WAITING_FOR_COST";
    case SnapshotStatus::FRAME_MISMATCH: return "FRAME_MISMATCH";
    case SnapshotStatus::STALE_OCCUPANCY: return "STALE_OCCUPANCY";
    case SnapshotStatus::STALE_COST: return "STALE_COST";
    case SnapshotStatus::TIMESTAMP_SKEW: return "TIMESTAMP_SKEW";
    case SnapshotStatus::FUTURE_OCCUPANCY: return "FUTURE_OCCUPANCY";
    case SnapshotStatus::FUTURE_COST: return "FUTURE_COST";
  }
  return "UNKNOWN";
}

const char * to_string(SnapshotCurrencyStatus status)
{
  switch (status) {
    case SnapshotCurrencyStatus::CURRENT: return "CURRENT";
    case SnapshotCurrencyStatus::EPOCH_CHANGED: return "EPOCH_CHANGED";
    case SnapshotCurrencyStatus::OCCUPANCY_UNAVAILABLE: return "OCCUPANCY_UNAVAILABLE";
    case SnapshotCurrencyStatus::COST_UNAVAILABLE: return "COST_UNAVAILABLE";
    case SnapshotCurrencyStatus::OCCUPANCY_CONTENT_CHANGED:
      return "OCCUPANCY_CONTENT_CHANGED";
    case SnapshotCurrencyStatus::COST_CONTENT_CHANGED: return "COST_CONTENT_CHANGED";
  }
  return "UNKNOWN";
}

MapSnapshotStore::MapSnapshotStore(FreshnessPolicy policy) : policy_(std::move(policy))
{
  for (auto duration : {policy_.max_occupancy_age_ns, policy_.max_cost_age_ns,
      policy_.max_timestamp_delta_ns, std::optional<std::int64_t>(policy_.future_tolerance_ns)})
  {
    if (duration && *duration < 0) {
      throw std::invalid_argument("freshness limits must be non-negative");
    }
  }
}

void MapSnapshotStore::observe_locked(std::int64_t now)
{
  if (now < 0) {throw std::invalid_argument("simulation time must be non-negative");}
  if (last_sim_time_ns_ && now < *last_sim_time_ns_) {
    versions_.epoch = next(versions_.epoch);
    occupancy_.reset();
    cost_.reset();
  }
  last_sim_time_ns_ = now;
}

void MapSnapshotStore::observe_simulation_time(std::int64_t now)
{
  std::lock_guard<std::mutex> lock(mutex_);
  observe_locked(now);
}

void MapSnapshotStore::notify_time_reset()
{
  std::lock_guard<std::mutex> lock(mutex_);
  versions_.epoch = next(versions_.epoch);
  occupancy_.reset();
  cost_.reset();
  last_sim_time_ns_.reset();
}

void MapSnapshotStore::receive_occupancy(
  const nav_msgs::msg::OccupancyGrid & message, std::int64_t now)
{
  receive_occupancy(message, now, std::chrono::steady_clock::now());
}

void MapSnapshotStore::receive_occupancy(
  const nav_msgs::msg::OccupancyGrid & message, std::int64_t now,
  std::chrono::steady_clock::time_point received_steady_time)
{
  std::lock_guard<std::mutex> lock(mutex_);
  observe_locked(now);
  versions_.occupancy_receive = next(versions_.occupancy_receive);
  AdaptedMap<ValidatedOccupancyGrid> current;
  try {
    current = adapt_occupancy_map(message);
  } catch (...) {
    occupancy_.reset();
    throw;
  }
  if (occupancy_ && occupancy_->epoch == versions_.epoch &&
    current.metadata.stamp_ns < occupancy_->metadata.stamp_ns)
  {
    return;
  }
  occupancy_.reset();
  const bool same = same_content(previous_occupancy_, current);
  const auto version = same ? versions_.occupancy_content : next(versions_.occupancy_content);
  if (same) {current.grid = previous_occupancy_->grid;}
  occupancy_ = std::make_shared<const OccupancyRecord>(OccupancyRecord{
      current.grid, std::move(current.metadata), versions_.occupancy_receive,
      version, versions_.epoch, now, received_steady_time});
  versions_.occupancy_content = version;
  previous_occupancy_ = occupancy_;
}

void MapSnapshotStore::receive_cost(const nav2_msgs::msg::Costmap & message, std::int64_t now)
{
  receive_cost(message, now, std::chrono::steady_clock::now());
}

void MapSnapshotStore::receive_cost(
  const nav2_msgs::msg::Costmap & message, std::int64_t now,
  std::chrono::steady_clock::time_point received_steady_time)
{
  std::lock_guard<std::mutex> lock(mutex_);
  observe_locked(now);
  versions_.cost_receive = next(versions_.cost_receive);
  AdaptedMap<ValidatedCostGrid> current;
  try {
    current = adapt_raw_costmap(message);
  } catch (...) {
    cost_.reset();
    throw;
  }
  if (cost_ && cost_->epoch == versions_.epoch &&
    current.metadata.stamp_ns < cost_->metadata.stamp_ns)
  {
    return;
  }
  cost_.reset();
  const bool same = same_content(previous_cost_, current);
  const auto version = same ? versions_.cost_content : next(versions_.cost_content);
  if (same) {current.grid = previous_cost_->grid;}
  cost_ = std::make_shared<const CostRecord>(CostRecord{
      current.grid, std::move(current.metadata), versions_.cost_receive,
      version, versions_.epoch, now, received_steady_time});
  versions_.cost_content = version;
  previous_cost_ = cost_;
}

CaptureResult MapSnapshotStore::capture(std::int64_t now)
{
  std::lock_guard<std::mutex> lock(mutex_);
  observe_locked(now);
  auto missing = [](SnapshotStatus status) {return CaptureResult{status, {}, to_string(status)};};
  if (!occupancy_) {return missing(SnapshotStatus::WAITING_FOR_OCCUPANCY);}
  if (!cost_) {return missing(SnapshotStatus::WAITING_FOR_COST);}
  if (occupancy_->metadata.frame_id != cost_->metadata.frame_id) {
    return missing(SnapshotStatus::FRAME_MISMATCH);
  }
  const auto occupancy_stamp = occupancy_->metadata.stamp_ns;
  const auto cost_stamp = cost_->metadata.stamp_ns;
  if (occupancy_stamp > now && occupancy_stamp - now > policy_.future_tolerance_ns) {
    return missing(SnapshotStatus::FUTURE_OCCUPANCY);
  }
  if (cost_stamp > now && cost_stamp - now > policy_.future_tolerance_ns) {
    return missing(SnapshotStatus::FUTURE_COST);
  }
  if (policy_.max_occupancy_age_ns && now - occupancy_stamp > *policy_.max_occupancy_age_ns) {
    return missing(SnapshotStatus::STALE_OCCUPANCY);
  }
  if (policy_.max_cost_age_ns && now - cost_stamp > *policy_.max_cost_age_ns) {
    return missing(SnapshotStatus::STALE_COST);
  }
  const auto delta = occupancy_stamp >= cost_stamp ? occupancy_stamp - cost_stamp :
    cost_stamp - occupancy_stamp;
  if (policy_.max_timestamp_delta_ns && delta > *policy_.max_timestamp_delta_ns) {
    return missing(SnapshotStatus::TIMESTAMP_SKEW);
  }
  if (occupancy_->epoch != versions_.epoch || cost_->epoch != versions_.epoch) {
    throw std::logic_error("map records from different epochs");
  }
  const auto id = next(versions_.snapshots);
  auto snapshot = std::make_shared<const MapSnapshot>(MapSnapshot{
      occupancy_, cost_, id, versions_.epoch, now, delta});
  versions_.snapshots = id;
  return {SnapshotStatus::VALID, std::move(snapshot), "same-frame fresh complete maps"};
}

VersionCounters MapSnapshotStore::counters() const
{
  std::lock_guard<std::mutex> lock(mutex_);
  return versions_;
}

MapStoreObservation MapSnapshotStore::observe() const
{
  std::lock_guard<std::mutex> lock(mutex_);
  return {nullptr, occupancy_, cost_, versions_};
}

bool MapSnapshotStore::is_current_epoch(const MapSnapshot & snapshot) const
{
  std::lock_guard<std::mutex> lock(mutex_);
  return snapshot.epoch == versions_.epoch;
}

SnapshotCurrencyStatus MapSnapshotStore::currency(const MapSnapshot & snapshot) const
{
  std::lock_guard<std::mutex> lock(mutex_);
  if (snapshot.epoch != versions_.epoch) {
    return SnapshotCurrencyStatus::EPOCH_CHANGED;
  }
  if (!occupancy_) {
    return SnapshotCurrencyStatus::OCCUPANCY_UNAVAILABLE;
  }
  if (!cost_) {
    return SnapshotCurrencyStatus::COST_UNAVAILABLE;
  }
  if (snapshot.occupancy->content_version != occupancy_->content_version) {
    return SnapshotCurrencyStatus::OCCUPANCY_CONTENT_CHANGED;
  }
  if (snapshot.cost->content_version != cost_->content_version) {
    return SnapshotCurrencyStatus::COST_CONTENT_CHANGED;
  }
  return SnapshotCurrencyStatus::CURRENT;
}
}  // namespace tag_ch2::ros_adapter
