#pragma once

#include <cstddef>
#include <deque>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace tag_ch2::ros_adapter
{
// Production sampling gate used by the fixed-problem exporter.  Keeping this
// state machine independent of ROS makes its safety transition testable.
class CandidateBatchSamplingState
{
public:
  explicit CandidateBatchSamplingState(std::string mode)
  : mode_(std::move(mode)), rng_(20261213U) {}

  struct Observation
  {
    std::size_t event_index{0};
    std::string action;
    std::string reason;
    std::size_t evicted_event_index{0};
    bool retained{false};
    bool duplicate{false};
  };

  // Assign an event index and apply the frozen S1 pool transition.  The
  // transition is based only on publication order and identity; no planner,
  // risk, or method result is consulted.
  Observation observe_event(const std::string & key)
  {
    if (unique_batches_.count(key) != 0) {
      ++duplicate_skip_count_;
      return {0, "DUPLICATE", "SESSION_BATCH_ALREADY_INDEXED", 0, false, true};
    }
    unique_batches_.insert(key);
    const auto index = ++event_count_;
    if (mode_ != "FULL_EXPLORATION_STAGED_C1") {
      return {index, "RETAIN_LEGACY", "NON_STAGED_MODE", 0, true, false};
    }
    if (index <= early_reserved_) {
      early_.push_back(index);
      return {index, "RETAIN_EARLY", "EARLY_RESERVED", 0, true, false};
    }
    latest_.push_back(index);
    if (latest_.size() <= latest_reserved_) {
      return {index, "RETAIN_LATEST", "LATEST_RESERVED", 0, true, false};
    }
    const auto moved = latest_.front();
    latest_.pop_front();
    ++middle_seen_;
    if (middle_.size() < middle_capacity_) {
      middle_.push_back(moved);
    } else if (middle_capacity_ != 0) {
      std::uniform_int_distribution<std::size_t> draw(0, middle_seen_ - 1);
      const auto slot = draw(rng_);
      if (slot < middle_capacity_) {
        const auto evicted = middle_[slot];
        middle_[slot] = moved;
        return {index, "RETAIN_LATEST", "LATEST_RESERVED_WITH_MIDDLE_REPLACEMENT",
          evicted, true, false};
      }
    }
    return {index, "RETAIN_LATEST", "LATEST_RESERVED", 0, true, false};
  }

  bool should_process(const std::string & key)
  {
    unique_batches_.insert(key);
    if ((mode_ == "DISTINCT_CANDIDATE_BATCH_FIRST_SUCCESS" ||
         mode_ == "FULL_EXPLORATION_STAGED_C1") &&
        successful_batches_.count(key) != 0) {
      ++duplicate_skip_count_;
      return false;
    }
    return true;
  }

  void record_success(const std::string & key) { successful_batches_.insert(key); }
  std::size_t unique_count() const { return unique_batches_.size(); }
  std::size_t successful_count() const { return successful_batches_.size(); }
  std::size_t duplicate_skip_count() const { return duplicate_skip_count_; }
  std::size_t event_count() const { return event_count_; }
  std::size_t middle_seen() const { return middle_seen_; }
  std::vector<std::size_t> retained_event_indices() const
  {
    std::vector<std::size_t> result;
    result.insert(result.end(), early_.begin(), early_.end());
    result.insert(result.end(), middle_.begin(), middle_.end());
    result.insert(result.end(), latest_.begin(), latest_.end());
    return result;
  }

private:
  std::string mode_;
  std::set<std::string> unique_batches_;
  std::set<std::string> successful_batches_;
  std::size_t duplicate_skip_count_{0};
  std::size_t event_count_{0};
  std::size_t middle_seen_{0};
  const std::size_t early_reserved_{2};
  const std::size_t middle_capacity_{18};
  const std::size_t latest_reserved_{4};
  std::vector<std::size_t> early_;
  std::vector<std::size_t> middle_;
  std::deque<std::size_t> latest_;
  std::mt19937 rng_;
};
}  // namespace tag_ch2::ros_adapter
