#include "tag_ch2_ros_adapter/tag_ch2_raw_costmap_pair_observer.hpp"

#include <openssl/sha.h>

#include <condition_variable>
#include <algorithm>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <mutex>
#include <queue>
#include <sstream>
#include <thread>
#include <vector>

namespace tag_ch2::ros_adapter
{
namespace
{
std::string json_escape(const std::string & value)
{
  std::ostringstream out;
  for (const char c : value) {
    if (c == '"' || c == '\\') {out << '\\';}
    out << c;
  }
  return out.str();
}

std::string sha256(const std::vector<std::uint8_t> & bytes)
{
  unsigned char digest[SHA256_DIGEST_LENGTH]{};
  SHA256(bytes.data(), bytes.size(), digest);
  std::ostringstream out;
  out << std::hex << std::setfill('0');
  for (const auto byte : digest) {out << std::setw(2) << static_cast<unsigned>(byte);}
  return out.str();
}

void append_u64(std::vector<std::uint8_t> & bytes, std::uint64_t value)
{
  for (unsigned i = 0; i < 8; ++i) {bytes.push_back(static_cast<std::uint8_t>(value >> (i * 8U)));}
}

void append_i64(std::vector<std::uint8_t> & bytes, std::int64_t value)
{
  append_u64(bytes, static_cast<std::uint64_t>(value));
}

void append_u8(std::vector<std::uint8_t> & bytes, std::uint8_t value) {bytes.push_back(value);}

std::vector<std::uint8_t> serialize_cost(const std::shared_ptr<const CostRecord> & record)
{
  std::vector<std::uint8_t> bytes;
  if (!record || !record->grid) {return bytes;}
  const auto & geometry = record->grid->geometry();
  bytes.reserve(96U + record->grid->cell_count());
  const char magic[] = "TAG_CH2_RAW_COST_V1";
  bytes.insert(bytes.end(), magic, magic + sizeof(magic) - 1U);
  append_u64(bytes, geometry.width); append_u64(bytes, geometry.height);
  append_i64(bytes, record->metadata.stamp_ns);
  append_i64(bytes, record->metadata.update_time_ns);
  append_u64(bytes, record->content_version); append_u64(bytes, record->epoch);
  for (const auto value : {geometry.resolution, geometry.origin.x, geometry.origin.y, geometry.yaw}) {
    static_assert(sizeof(double) == sizeof(std::uint64_t));
    std::uint64_t bits{}; std::memcpy(&bits, &value, sizeof(bits)); append_u64(bytes, bits);
  }
  append_u64(bytes, record->grid->cell_count());
  for (std::size_t i = 0; i < record->grid->cell_count(); ++i) {
    append_u8(bytes, record->grid->value(i));
  }
  return bytes;
}

std::size_t pair_size(const RawCostmapPairObserverRequest & request)
{
  const auto frozen = serialize_cost(request.frozen_cost);
  const auto current = serialize_cost(request.current_cost);
  return frozen.size() + current.size();
}
}  // namespace

struct RawCostmapPairObserver::Impl
{
  struct Item {RawCostmapPairObserverRequest request; std::size_t reserved_bytes{};};
  std::filesystem::path directory;
  const std::size_t max_record_bytes;
  const std::size_t max_episode_bytes;
  const std::size_t max_queue_records;
  mutable std::mutex mutex;
  std::condition_variable changed;
  std::condition_variable drained;
  std::queue<Item> queue;
  std::size_t active_writes{};
  RawCostmapPairObserverStats stats;
  std::size_t reserved_episode_bytes{};
  bool stopping{};
  std::thread worker;

  Impl(std::filesystem::path path, std::size_t record_limit, std::size_t episode_limit,
    std::size_t queue_limit)
  : directory(std::move(path)), max_record_bytes(record_limit), max_episode_bytes(episode_limit),
    max_queue_records(queue_limit), worker([this] {run();})
  {
    std::filesystem::create_directories(directory);
  }

  ~Impl()
  {
    flush();
    {
      std::lock_guard<std::mutex> lock(mutex); stopping = true;
    }
    changed.notify_all();
    worker.join();
  }

  void run()
  {
    for (;;) {
      Item item;
      {
        std::unique_lock<std::mutex> lock(mutex);
        changed.wait(lock, [this] {return stopping || !queue.empty();});
        if (queue.empty() && stopping) {return;}
        item = std::move(queue.front()); queue.pop(); --stats.queued; ++active_writes;
      }
      write(item);
      {
        std::lock_guard<std::mutex> lock(mutex);
        --active_writes; drained.notify_all();
      }
    }
  }

  void write(const Item & item)
  {
    const auto started = std::chrono::steady_clock::now();
    const auto & r = item.request;
    const auto frozen = serialize_cost(r.frozen_cost);
    const auto current = serialize_cost(r.current_cost);
    const auto sequence = stats.written + stats.dropped_queue_full + stats.dropped_record_limit +
      stats.dropped_episode_limit + 1U;
    // The node may create one observer per decision. Include the decision/freeze
    // identity so a later observer cannot overwrite an earlier pair on disk.
    const auto stem = "currency_invalidation_" + std::to_string(sequence) +
      "_d" + std::to_string(r.decision_id) + "_f" + std::to_string(r.freeze_id) +
      "_b" + std::to_string(r.batch_id);
    std::string pair_path;
    std::string frozen_hash;
    std::string current_hash;
    std::string capture_status = "FROZEN_PAIR_NOT_AVAILABLE";
    std::size_t bytes = 0;
    const bool identity_ok = r.frozen_cost && r.current_cost &&
      r.frozen_cost->epoch == r.current_cost->epoch && r.frozen_cost->epoch == r.map_epoch &&
      r.frozen_cost->content_version == r.frozen_content_version &&
      r.current_cost->content_version == r.current_content_version;
    if (!frozen.empty() && !current.empty() && identity_ok) {
      std::vector<std::uint8_t> combined; combined.reserve(frozen.size() + current.size());
      combined.insert(combined.end(), frozen.begin(), frozen.end());
      combined.insert(combined.end(), current.begin(), current.end());
      pair_path = (directory / (stem + ".bin")).string();
      std::ofstream out(pair_path, std::ios::binary); out.write(
        reinterpret_cast<const char *>(combined.data()), static_cast<std::streamsize>(combined.size()));
      if (out.good()) {capture_status = "COMPLETE"; bytes = combined.size();}
      frozen_hash = sha256(frozen); current_hash = sha256(current);
    } else if (!r.frozen_cost || !r.current_cost) {
      capture_status = "FROZEN_PAIR_NOT_AVAILABLE";
    } else if (!identity_ok) {
      capture_status = "FROZEN_PAIR_IDENTITY_MISMATCH";
    }
    const auto elapsed = std::chrono::steady_clock::now() - started;
    {
      std::lock_guard<std::mutex> lock(mutex);
      ++stats.written;
      stats.written_bytes += bytes;
      stats.write_time += elapsed;
    }
    std::ofstream event(directory / (stem + ".json"));
    event << "{\"event\":\"TAG_CH2_CURRENCY_INVALIDATION_EVENT\",\"run_id\":" << r.run_id
      << ",\"session_id\":\"" << json_escape(r.session_id) << "\",\"decision_id\":" << r.decision_id
      << ",\"batch_id\":" << r.batch_id << ",\"freeze_id\":" << r.freeze_id
      << ",\"map_epoch\":" << r.map_epoch << ",\"frozen_content_version\":"
      << r.frozen_content_version << ",\"current_content_version\":" << r.current_content_version
      << ",\"currency_stage\":\"" << json_escape(r.observation_stage) << "\",\"currency_result\":\""
      << full_currency_status_string(r.currency_status) << "\",\"raw_cost_changed\":"
      << (r.raw_cost_changed ? "true" : "false") << ",\"occupancy_changed\":"
      << (r.occupancy_changed ? "true" : "false") << ",\"geometry_incompatible\":"
      << (r.geometry_incompatible ? "true" : "false") << ",\"planner_query_count\":"
      << r.planner_query_count << ",\"planner_query_elapsed_ns\":"
      << std::chrono::duration_cast<std::chrono::nanoseconds>(r.planner_query_elapsed).count()
      << ",\"pair_capture_status\":\"" << capture_status << "\",\"pair_evidence_path\":\""
      << json_escape(pair_path) << "\",\"frozen_cost_sha256\":\"" << frozen_hash
      << "\",\"current_cost_sha256\":\"" << current_hash << "\",\"pair_bytes\":" << bytes
      << ",\"diagnostic_queue_length\":" << stats.queued << ",\"write_elapsed_ns\":"
      << std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count()
      << ",\"dropped_count\":" << (stats.dropped_queue_full + stats.dropped_record_limit +
      stats.dropped_episode_limit) << "}\n";
  }

  bool enqueue(RawCostmapPairObserverRequest request)
  {
    const auto bytes = pair_size(request);
    std::lock_guard<std::mutex> lock(mutex);
    if (queue.size() >= max_queue_records) {++stats.dropped_queue_full; return false;}
    if (bytes > max_record_bytes) {++stats.dropped_record_limit; return false;}
    if (reserved_episode_bytes + bytes > max_episode_bytes) {++stats.dropped_episode_limit; return false;}
    if (!request.frozen_cost || !request.current_cost) {++stats.dropped_missing_pair;}
    reserved_episode_bytes += bytes; ++stats.accepted; ++stats.queued;
    stats.queue_high_watermark = std::max(stats.queue_high_watermark, stats.queued);
    queue.push({std::move(request), bytes}); changed.notify_one(); return true;
  }

  void flush()
  {
    std::unique_lock<std::mutex> lock(mutex);
    drained.wait(lock, [this] {return queue.empty() && active_writes == 0U;});
  }
};

RawCostmapPairObserver::RawCostmapPairObserver(std::filesystem::path output_directory,
  std::size_t max_record_bytes, std::size_t max_episode_bytes, std::size_t max_queue_records)
: impl_(std::make_unique<Impl>(std::move(output_directory), max_record_bytes,
    max_episode_bytes, max_queue_records)) {}

RawCostmapPairObserver::~RawCostmapPairObserver() = default;
bool RawCostmapPairObserver::enqueue(RawCostmapPairObserverRequest request) {return impl_->enqueue(std::move(request));}
void RawCostmapPairObserver::flush() {impl_->flush();}
RawCostmapPairObserverStats RawCostmapPairObserver::stats() const
{std::lock_guard<std::mutex> lock(impl_->mutex); return impl_->stats;}

}  // namespace tag_ch2::ros_adapter
