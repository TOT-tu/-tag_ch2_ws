# TAG_CH2-E2-UNIFIED-NAVIGATION-DISPATCH-REFACTOR-AND-PARITY-GATE

Status: `COMPLETE_PENDING_GPT_REVIEW`

## Scope and architecture

This offline refactor preserves TAG_CH2 candidate selection, risk, sensitivity, DP,
planner-query budgets, and two-stage allocation. TAG_CH2 now publishes a selected
candidate identity plus a frozen endpoint echo. The Explorer resolves the pending
`FrontierLike`, obtains its current/request-time pose, applies the existing
`build_dispatch_goal_pose()` policy (heading, near-target replacement, map and
Costmap checks), and sends the resulting pose through the unchanged
`send_pose_goal()`/NavigateToPose lifecycle. Original MRTSP continues to use the
same builder and common action path.

The old adapter-side `make_tag_ch2_goal_pose()` helper and its standalone parity
test were removed; no second goal-pose implementation remains in the algorithm
adapter. A bounded request-time pose fallback is retained only when a result
arrives while the Explorer TF callback is temporarily unavailable; it does not
construct the endpoint and remains subject to the same Explorer safety gates.

## Changed files

Algorithm repository:

- `src/tag_ch2_ros_adapter/src/tag_ch2_online_decision_node.cpp`
- `src/tag_ch2_ros_adapter/CMakeLists.txt`
- removed `src/tag_ch2_ros_adapter/include/tag_ch2_ros_adapter/tag_ch2_goal_pose_semantics.hpp`
- removed `src/tag_ch2_ros_adapter/test/test_tag_ch2_goal_pose_parity.cpp`
- this report and `TAG_CH2_E2_UNIFIED_NAV_DISPATCH_RESULT.json`

Explorer repository:

- `include/frontier_exploration_ros2/frontier_explorer_core.hpp`
- `src/frontier_explorer_core_dispatch.cpp`
- `test/test_unified_navigation_dispatch.cpp`
- `test/test_control_service_and_idle.cpp` (updated synthetic fixture to provide
  the live-dispatch maps/request pose required by the production gate)
- `CMakeLists.txt`

## Tests and evidence

All tests were built and run in the Jazzy image
`autonomous-exploration-benchmark:jazzy-harmonic` (image ID recorded in the
evidence manifest), in an isolated `/tmp/tagch2_ws` workspace. The test
compile commands contain `-g` and zero `NDEBUG` definitions.

| Requirement | Production path | Actual test | Result |
|---|---|---|---|
| T1 Original/TAG final pose parity | `try_send_next_goal` / `accept_tag_ch2_decision` -> `build_dispatch_goal_pose` -> `send_pose_goal` | `test_unified_navigation_dispatch --gtest_filter=UnifiedNavigationDispatch.TagAndOriginalUseSameProductionGoalBuilder` | PASS |
| T2 endpoint/identity and status gate | `accept_tag_ch2_decision` lifecycle and pending frontier identity | same test plus `test_control_service_and_idle` | PASS |
| T3 special/near-target policy uses shared Explorer builder | `build_dispatch_goal_pose` (shared Original and TAG call) | parity production-path test | PASS |
| T4 query endpoint consistency | adapter endpoint echo; Explorer resolves pending identity and ignores message orientation | `test_control_service_and_idle` and adapter bridge regressions | PASS |
| T5 blocked target fails closed without silent substitution | `frontier_cost_status` before unified dispatch | `UnifiedNavigationDispatch.BlockedSelectedFrontierIsRejectedBeforeActionDispatch` | PASS |

Executed commands and result logs are in the external evidence directory:
`/home/robot/TAG_CH2_E2_UNIFIED_NAV_DISPATCH_REFACTOR_EVIDENCE_20261206/`.

- Explorer CTest: 9/9 PASS.
- ROS adapter scoped CTest: 22/22 PASS (two historical first-slot tests are
  excluded because their external C4 evidence directory is absent in this
  isolated workspace; they are unrelated to this refactor).
- Core algorithm CTest (`tag_ch2_path_refinement`): 16/16 PASS.
- No real ROS, Gazebo, Explorer Start, NavigateToPose, or ComputePathToPose was
  executed.

## Acceptance integrity and boundaries

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS` for the offline refactor requirements.
`REAL_ROS_VERIFIED: NOT_VERIFIED` by task contract. Runtime dependency coverage
is limited to tracked source, CMake, tests and the documented Jazzy external
image; no repository-external project script was required. The missing historical
C4 evidence is not treated as a source failure or as a new runtime result.

The next real-runtime stage must independently verify TF freshness and deployed
binary identities; this task grants no runtime or Action permission.
