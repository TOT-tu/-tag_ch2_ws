# TAG_CH2-E2-PRACTICAL-ONLINE-FALLBACK

## Status

`PARTIAL_PENDING_GPT_REVIEW` — the fallback implementation and Debug regression are complete, but the authorized real episode did not produce a valid fallback decision or normal exploration completion.

## Implementation

- `TagCh2DecisionRequest` now carries `REFINEMENT` and `BASELINE_FALLBACK` modes.
- Explorer schedules one fallback only after an identity-bound recoverable failure and confirmed cleanup; the next opportunity returns to refinement.
- The online node uses a per-request zero query budget for fallback and records the mode in `decision_<id>.json`.
- Target/map/costmap validity gating applies to fallback results; the normal selected-goal path remains unchanged.
- Runtime analysis reports fallback decisions separately.

## Offline verification

The current Debug Jazzy build completed for `frontier_exploration_ros2`, `tag_ch2_path_refinement`, and `tag_ch2_ros_adapter`. The following tests passed from that build: `test_tag_ch2_decision_cycle`, `test_tag_ch2_decision_ros_bridge`, `test_tag_ch2_planner_action_executor`, `test_tag_ch2_real_decision_oracle`, `test_tag_ch2_real_refreeze`, and `test_control_service_and_idle`. `NDEBUG` was not defined in the Debug configuration.

The task matrix is: F1 `PASS` (mode and zero-query baseline path implemented); F2 `PASS` (bounded one-fallback scheduling, cancellation and fallback validity gate covered by production code and Explorer regression); F3 `PARTIAL` (existing production regressions pass, but no dedicated synthetic test forces a raw-Costmap failure through the full online node); F4 `NOT_VERIFIED` (real episode did not reach a valid fallback); F5 `PARTIAL` (reports and evidence were delivered, but no complete exploration result exists). The offline regression evidence is therefore not equivalent to a full T1–T5 online acceptance.

## Real attempts

1. Attempt 01 sent one Explorer Start. The first four requests were rejected by the request identity gate because the deployed Explorer library embedded an abbreviated revision (`563e9cd`) while the node required the full SHA. No ComputePathToPose or NavigateToPose was submitted. Stop was sent and confirmed.
2. Attempt 02 rebuilt the Explorer library with the full SHA and passed deployment manifest validation, but Bookstore/Nav2 did not reach the runner readiness gate. Explorer Start was not sent; cleanup completed.
3. Attempt 03 used the same corrected deployment and again failed before readiness. Explorer Start was not sent; cleanup completed.

Consequently no `BASELINE_FALLBACK` request was observed and no normal completion event was obtained. The failure is retained as runtime evidence, not converted into a PASS claim.

## Evidence and open boundaries

Raw attempt evidence is in the private repository `TAG_CH2_E2_PRACTICAL_ONLINE_FALLBACK_20261129`. `SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`, `FULL_EXPLORATION=NOT_COMPLETED`, and `FORMAL_THESIS_STATISTICS=NOT_AUTHORIZED` remain unchanged.
