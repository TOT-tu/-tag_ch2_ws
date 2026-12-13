#pragma once

#include <cstddef>
#include <set>
#include <string>
#include <utility>

namespace tag_ch2::ros_adapter
{
// Production sampling gate used by the fixed-problem exporter.  Keeping this
// state machine independent of ROS makes its safety transition testable.
class CandidateBatchSamplingState
{
public:
  explicit CandidateBatchSamplingState(std::string mode)
  : mode_(std::move(mode)) {}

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

private:
  std::string mode_;
  std::set<std::string> unique_batches_;
  std::set<std::string> successful_batches_;
  std::size_t duplicate_skip_count_{0};
};
}  // namespace tag_ch2::ros_adapter
