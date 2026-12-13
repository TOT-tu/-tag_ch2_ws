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
  std::cout << "SC-T3 PASS: production sampling state transitions verified\n";
  return 0;
}
