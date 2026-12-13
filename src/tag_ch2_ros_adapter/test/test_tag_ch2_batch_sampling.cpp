#include "tag_ch2_ros_adapter/tag_ch2_batch_sampling.hpp"
#include <cassert>
#include <iostream>

int main()
{
  using tag_ch2::ros_adapter::CandidateBatchSamplingState;
  CandidateBatchSamplingState state("DISTINCT_CANDIDATE_BATCH_FIRST_SUCCESS");
  assert(state.should_process("session:7"));
  state.record_success("session:7");
  assert(!state.should_process("session:7"));
  assert(state.should_process("session:8"));
  assert(state.unique_count() == 2);
  assert(state.successful_count() == 1);
  assert(state.duplicate_skip_count() == 1);

  CandidateBatchSamplingState legacy("LEGACY_SNAPSHOT_BASED");
  assert(legacy.should_process("session:7"));
  legacy.record_success("session:7");
  assert(legacy.should_process("session:7"));

  CandidateBatchSamplingState staged("FULL_EXPLORATION_STAGED_C1");
  assert(staged.should_process("session:10"));
  staged.record_success("session:10");
  assert(!staged.should_process("session:10"));
  assert(staged.should_process("session:11"));
  assert(staged.unique_count() == 2);
  assert(staged.successful_count() == 1);
  assert(staged.duplicate_skip_count() == 1);
  tag_ch2::ros_adapter::CandidateBatchSamplingState reservoir("FULL_EXPLORATION_STAGED_C1");
  for (int i = 1; i <= 60; ++i) {
    const auto observation = reservoir.observe_event("session:" + std::to_string(i));
    assert(observation.event_index == static_cast<std::size_t>(i));
    assert(!observation.duplicate);
  }
  assert(reservoir.event_count() == 60);
  assert(reservoir.middle_seen() == 54);
  const auto retained = reservoir.retained_event_indices();
  assert(retained.size() == 24);
  assert(retained[0] == 1 && retained[1] == 2);
  assert(retained[20] == 57 && retained[21] == 58 &&
    retained[22] == 59 && retained[23] == 60);
  const auto duplicate = reservoir.observe_event("session:60");
  assert(duplicate.duplicate);
  assert(duplicate.event_index == 0);
  std::cout << "SC-T3 PASS: production sampling state transitions verified\n";
  return 0;
}
