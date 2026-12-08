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

std::string sha256_text(const std::string & value)
{
  return sha256(std::vector<std::uint8_t>(value.begin(), value.end()));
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

std::size_t cost_size_estimate(const std::shared_ptr<const CostRecord> & record)
{
  if (!record || !record->grid) {return 0U;}
  constexpr std::size_t kHeaderBytes = 19U + 8U * 6U + 8U * 4U + 8U;
  return kHeaderBytes + record->grid->cell_count();
}

std::size_t pair_size_estimate(const RawCostmapPairObserverRequest & request)
{
  return cost_size_estimate(request.frozen_cost) + cost_size_estimate(request.current_cost);
}

std::string payload_identity(const RawCostmapPairObserverRequest & request)
{
  if (!request.frozen_cost || !request.current_cost || !request.frozen_cost->grid ||
    !request.current_cost->grid)
  {
    return {};
  }
  if (request.frozen_cost->epoch != request.map_epoch ||
    request.current_cost->epoch != request.map_epoch ||
    request.frozen_cost->content_version != request.frozen_content_version ||
    request.current_cost->content_version != request.current_content_version)
  {
    return {};
  }
  const auto & frozen_geometry = request.frozen_cost->grid->geometry();
  const auto & current_geometry = request.current_cost->grid->geometry();
  std::ostringstream key;
  key << request.frozen_cost->epoch << ':' << request.frozen_cost->content_version << ':'
    << request.current_cost->epoch << ':' << request.current_cost->content_version << ':'
    << frozen_geometry.width << ':' << frozen_geometry.height << ':' <<
    current_geometry.width << ':' << current_geometry.height << ':' <<
    frozen_geometry.resolution << ':' << current_geometry.resolution << ':' <<
    frozen_geometry.origin.x << ':' << frozen_geometry.origin.y << ':' <<
    current_geometry.origin.x << ':' << current_geometry.origin.y << ':' <<
    frozen_geometry.yaw << ':' << current_geometry.yaw << ':' <<
    request.frozen_cost->metadata.frame_id << ':' << request.current_cost->metadata.frame_id;
  return key.str();
}
}  // namespace

struct RawCostmapPairObserver::Impl
{
  struct Item {
    RawCostmapPairObserverRequest request;
    std::size_t reserved_bytes{};
    std::size_t event_sequence{};
    std::filesystem::path pair_path;
    bool payload_reused{};
  };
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
  std::size_t next_event_sequence{};
  std::shared_ptr<RawCostmapPairObserverEpisodeBudget> episode_budget;
  const RawCostmapPairObserverEventFailureInjection event_failure_injection;
  bool stopping{};
  std::thread worker;

  Impl(std::filesystem::path path, std::size_t record_limit, std::size_t episode_limit,
    std::size_t queue_limit, std::shared_ptr<RawCostmapPairObserverEpisodeBudget> budget,
    RawCostmapPairObserverEventFailureInjection failure_injection)
  : directory(std::move(path)), max_record_bytes(record_limit), max_episode_bytes(episode_limit),
    max_queue_records(queue_limit), episode_budget(std::move(budget)),
    event_failure_injection(failure_injection), worker([this] {run();})
  {
    std::filesystem::create_directories(directory);
    if (!episode_budget) {
      episode_budget = std::make_shared<RawCostmapPairObserverEpisodeBudget>(max_episode_bytes);
    }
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
        item = std::move(queue.front()); queue.pop(); --stats.queued;
        stats.outstanding_bytes -= item.reserved_bytes; ++active_writes;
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
    const auto stem = "currency_invalidation_r" + std::to_string(r.run_id) +
      "_s" + sha256_text(r.session_id).substr(0, 16) +
      "_d" + std::to_string(r.decision_id) + "_b" + std::to_string(r.batch_id) +
      "_f" + std::to_string(r.freeze_id) + "_o" + std::to_string(item.event_sequence);
    std::string pair_path = item.pair_path.empty() ? std::string{} : item.pair_path.string();
    std::string frozen_hash;
    std::string current_hash;
    std::string capture_status = "FROZEN_PAIR_NOT_AVAILABLE";
    std::size_t bytes = 0;
    const bool identity_ok = r.frozen_cost && r.current_cost &&
      r.frozen_cost->epoch == r.current_cost->epoch && r.frozen_cost->epoch == r.map_epoch &&
      r.frozen_cost->content_version == r.frozen_content_version &&
      r.current_cost->content_version == r.current_content_version;
    if (item.payload_reused) {
      if (std::filesystem::is_regular_file(item.pair_path)) {
        capture_status = "COMPLETE";
        bytes = 0U;
      } else {
        capture_status = "PAYLOAD_REUSE_UNAVAILABLE";
        pair_path.clear();
      }
      frozen_hash = sha256(frozen); current_hash = sha256(current);
    } else if (!frozen.empty() && !current.empty() && identity_ok) {
      std::vector<std::uint8_t> combined; combined.reserve(frozen.size() + current.size());
      combined.insert(combined.end(), frozen.begin(), frozen.end());
      combined.insert(combined.end(), current.begin(), current.end());
      const auto final_path = item.pair_path.empty() ? directory / (stem + ".bin") : item.pair_path;
      const auto temp_path = directory / (stem + ".bin.tmp." + std::to_string(item.event_sequence));
      if (std::filesystem::exists(final_path)) {
        std::lock_guard<std::mutex> lock(mutex); ++stats.filename_conflicts;
        capture_status = "WRITE_CONFLICT";
      } else {
        std::ofstream out(temp_path, std::ios::binary | std::ios::trunc);
        const bool open_ok = out.is_open();
        if (open_ok) {
          out.write(reinterpret_cast<const char *>(combined.data()), static_cast<std::streamsize>(combined.size()));
          out.flush(); out.close();
        }
        std::error_code ec;
        const bool length_ok = std::filesystem::is_regular_file(temp_path, ec) &&
          std::filesystem::file_size(temp_path, ec) == combined.size();
        if (open_ok && out.good() && length_ok) {
          std::filesystem::create_hard_link(temp_path, final_path, ec);
          if (!ec) {
            std::filesystem::remove(temp_path, ec);
            capture_status = "COMPLETE"; bytes = combined.size(); pair_path = final_path.string();
          } else if (std::filesystem::exists(final_path)) {
            std::lock_guard<std::mutex> lock(mutex); ++stats.filename_conflicts;
            capture_status = "WRITE_CONFLICT";
          }
        }
        if (capture_status != "COMPLETE") {
          std::filesystem::remove(temp_path, ec);
          std::lock_guard<std::mutex> lock(mutex);
          ++stats.dropped_write_failure; ++stats.pair_write_failure;
          capture_status = "WRITE_FAILED";
        }
      }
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
    RawCostmapPairObserverStats snapshot;
    {
      std::lock_guard<std::mutex> lock(mutex); snapshot = stats;
    }
    const auto write_geometry = [](std::ostringstream & out, const char * name,
      const std::shared_ptr<const CostRecord> & record) {
        out << ",\"" << name << "\":{";
        if (record && record->grid) {
          const auto & g = record->grid->geometry();
          out << "\"frame_id\":\"" << json_escape(record->metadata.frame_id)
            << "\",\"width\":" << g.width << ",\"height\":" << g.height
            << ",\"resolution\":" << g.resolution << ",\"origin_x\":" << g.origin.x
            << ",\"origin_y\":" << g.origin.y << ",\"origin_yaw\":" << g.yaw;
        }
        out << '}';
      };
    std::ostringstream event_text;
    event_text << "{\"event\":\"TAG_CH2_CURRENCY_INVALIDATION_EVENT\",\"run_id\":" << r.run_id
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
      << ",\"check_attempt_sequence\":" << r.check_attempt_sequence
      << ",\"terminal_result_status\":\"" << json_escape(r.terminal_result_status)
      << "\",\"deduplication_reason\":\"" << json_escape(r.deduplication_reason) << "\""
      << ",\"encoding\":\"TAG_CH2_RAW_COST_V1_CONCATENATED\""
      << ",\"pair_capture_status\":\"" << capture_status << "\",\"pair_evidence_path\":\""
      << json_escape(pair_path) << "\",\"payload_reused\":"
      << (item.payload_reused ? "true" : "false") << ",\"pair_drop_reason\":\""
      << (capture_status == "COMPLETE" ? "" : capture_status) << "\",\"frozen_cost_sha256\":\"" << frozen_hash
      << "\",\"current_cost_sha256\":\"" << current_hash << "\",\"pair_bytes\":" << bytes
      << ",\"diagnostic_queue_length\":" << snapshot.queued << ",\"write_elapsed_ns\":"
      << std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count()
      << ",\"dropped_count\":" << (snapshot.dropped_queue_full + snapshot.dropped_record_limit +
      snapshot.dropped_episode_limit + snapshot.dropped_write_failure);
    write_geometry(event_text, "frozen_geometry", r.frozen_cost);
    write_geometry(event_text, "current_geometry", r.current_cost);
    event_text << ",\"event_write_status\":\"EVENT_COMPLETE\"}\n";
    const auto event_serialized = event_text.str();
    const auto event_path = directory / (stem + ".json");
    const auto event_temp = directory / (stem + ".json.tmp." + std::to_string(item.event_sequence));
    std::string event_write_status = "EVENT_TEMP_OPEN_FAILED";
    if (event_failure_injection == RawCostmapPairObserverEventFailureInjection::OPEN) {
      std::error_code injection_ec;
      std::filesystem::create_directory(event_temp, injection_ec);
    }
    std::ofstream event(event_temp, std::ios::binary | std::ios::trunc);
    const bool event_open_ok = event.is_open();
    if (event_open_ok) {
      event << event_serialized;
      if (event_failure_injection == RawCostmapPairObserverEventFailureInjection::WRITE) {
        event.setstate(std::ios::badbit);
      }
      if (!event.good()) {event_write_status = "EVENT_WRITE_FAILED";}
      event.flush();
      if (event_failure_injection == RawCostmapPairObserverEventFailureInjection::FLUSH) {
        event.setstate(std::ios::badbit);
      }
      if (event_write_status == "EVENT_TEMP_OPEN_FAILED" && !event.good()) {
        event_write_status = "EVENT_FLUSH_FAILED";
      }
      if (event_failure_injection == RawCostmapPairObserverEventFailureInjection::CLOSE) {
        event.setstate(std::ios::failbit);
      }
      event.close();
      if (event_write_status == "EVENT_TEMP_OPEN_FAILED" && !event.good()) {
        event_write_status = "EVENT_CLOSE_FAILED";
      }
    }
    std::error_code ec;
    if (event_open_ok && event_write_status == "EVENT_TEMP_OPEN_FAILED") {
      if (!std::filesystem::is_regular_file(event_temp, ec)) {
        event_write_status = "EVENT_LENGTH_MISMATCH";
      } else if (std::filesystem::file_size(event_temp, ec) != event_serialized.size()) {
        event_write_status = "EVENT_LENGTH_MISMATCH";
      } else {
        std::filesystem::create_hard_link(event_temp, event_path, ec);
        if (!ec) {
          std::filesystem::remove(event_temp, ec);
          event_write_status = "EVENT_COMPLETE";
        } else if (std::filesystem::exists(event_path)) {
          event_write_status = "EVENT_TARGET_CONFLICT";
        } else {
          event_write_status = "EVENT_RENAME_FAILED";
        }
      }
    }
    if (event_write_status != "EVENT_COMPLETE") {
      std::filesystem::remove(event_temp, ec);
      std::lock_guard<std::mutex> lock(mutex);
      ++stats.dropped_write_failure; ++stats.event_write_failure;
    }
  }

  bool enqueue(RawCostmapPairObserverRequest request)
  {
    const auto bytes = pair_size_estimate(request);
    const auto key = payload_identity(request);
    std::lock_guard<std::mutex> lock(mutex);
    if (queue.size() >= max_queue_records) {++stats.dropped_queue_full; return false;}
    if (bytes > max_record_bytes) {++stats.dropped_record_limit; return false;}
    const auto event_sequence = next_event_sequence + 1U;
    const auto budget_key = directory.string() + "\n" + key;
    std::filesystem::path pair_path;
    bool payload_reused = false;
    {
      std::lock_guard<std::mutex> budget_lock(episode_budget->mutex);
      const auto existing = !key.empty() ? episode_budget->payload_paths.find(budget_key) :
        episode_budget->payload_paths.end();
      if (existing != episode_budget->payload_paths.end()) {
        pair_path = existing->second;
        payload_reused = true;
        ++stats.payload_reused;
      } else if (episode_budget->reserved_bytes + bytes > episode_budget->max_bytes) {
        ++stats.dropped_episode_limit; return false;
      } else if (!key.empty()) {
        const auto stem = "currency_invalidation_r" + std::to_string(request.run_id) +
          "_s" + sha256_text(request.session_id).substr(0, 16) +
          "_d" + std::to_string(request.decision_id) + "_b" + std::to_string(request.batch_id) +
          "_f" + std::to_string(request.freeze_id) + "_o" + std::to_string(event_sequence);
        pair_path = directory / (stem + ".bin");
        episode_budget->payload_paths.emplace(budget_key, pair_path);
        episode_budget->reserved_bytes += bytes;
      }
      stats.reserved_bytes = episode_budget->reserved_bytes;
    }
    if (!request.frozen_cost || !request.current_cost) {++stats.dropped_missing_pair;}
    ++stats.accepted; ++stats.queued; stats.outstanding_bytes += bytes;
    stats.queue_high_watermark = std::max(stats.queue_high_watermark, stats.queued);
    queue.push({std::move(request), payload_reused ? 0U : bytes, ++next_event_sequence,
      std::move(pair_path), payload_reused}); changed.notify_one(); return true;
  }

  void flush()
  {
    std::unique_lock<std::mutex> lock(mutex);
    drained.wait(lock, [this] {return queue.empty() && active_writes == 0U;});
  }
};

RawCostmapPairObserver::RawCostmapPairObserver(std::filesystem::path output_directory,
  std::size_t max_record_bytes, std::size_t max_episode_bytes, std::size_t max_queue_records,
  std::shared_ptr<RawCostmapPairObserverEpisodeBudget> episode_budget,
  RawCostmapPairObserverEventFailureInjection event_failure_injection)
: impl_(std::make_unique<Impl>(std::move(output_directory), max_record_bytes,
    max_episode_bytes, max_queue_records, std::move(episode_budget), event_failure_injection)) {}

RawCostmapPairObserver::~RawCostmapPairObserver() = default;
bool RawCostmapPairObserver::enqueue(RawCostmapPairObserverRequest request) {return impl_->enqueue(std::move(request));}
void RawCostmapPairObserver::flush() {impl_->flush();}
RawCostmapPairObserverStats RawCostmapPairObserver::stats() const
{std::lock_guard<std::mutex> lock(impl_->mutex); return impl_->stats;}

}  // namespace tag_ch2::ros_adapter
