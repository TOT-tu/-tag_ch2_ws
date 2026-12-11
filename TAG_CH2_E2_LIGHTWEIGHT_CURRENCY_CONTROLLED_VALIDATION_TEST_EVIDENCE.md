# Lightweight Currency Production Admission — Test Evidence

## Test matrix

| Test | Status | Evidence |
|---|---|---|
| T5 Candidate identity | PASS | Current ROS Adapter `admit_cost()` plus same-input candidate identity mutation; invalid identity is rejected |
| T6 Planner qualification | PASS | Same-input Raw-only production observation: Strict=`DIAGNOSTIC_ONLY`; invalid Planner/action/path/cleanup cases rejected; Lightweight remains non-certified |
| T7 Matrix/DP provenance | PASS | Core Debug Decision Cycle regression 17/17; no non-certified result is labeled CURRENT |
| Fair Strict/Lightweight | PASS | Same Candidate, identity, Raw event, Planner response, path, cleanup and budget; no direct `ONLINE_ESTIMATE` injection |
| Full Adapter regression | PARTIAL | 23/28 passed; 5 unrelated historical fixture tests lack required input files in the isolated container |
| Debug assertion coverage | PASS | Jazzy Debug compile; no `NDEBUG` in compile commands |

## Actual production path exercised

The test uses `observe_full_currency()`, `adapt_planner_execution_result()`, `gate_planner_result_by_currency()`, `build_planner_observation()`, and production `admit_cost()`. The Raw-only event is a real costmap store update with unchanged occupancy, Candidate, geometry, endpoint, parameters, and Planner identity. The resulting observation has Raw change plus its version-fence change and is not strictly current; production admission returns `DIAGNOSTIC_ONLY`.

The test-only Lightweight evaluator accepts only that narrow Raw-only fence pattern after checking identity, action success, valid path, finite cost, and cleanup. It returns `raw_only_non_certified_estimate`; it is not linked into production and cannot return `B3_CURRENT`.

## Key output

```text
PASS T5_CANDIDATE_IDENTITY_REJECTED
PASS T6_SAME_INPUT_PRODUCTION_ADMISSION strict=DIAGNOSTIC_ONLY
PASS T6_LIGHTWEIGHT_BOUNDARY non_certified_estimate=true
PASS T7_INVALID_RESULT_AND_CLEANUP_REJECTED
DECISION_OUTPUT_AVAILABLE strict=false lightweight=true
DECISION_QUALITY_VERIFIED strict=false lightweight=false
REFERENCE_NOT_AVAILABLE
```

## Jazzy verification

```text
image=autonomous-exploration-benchmark:jazzy-harmonic
image_id=sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59
ROS_DISTRO=jazzy
nav2_msgs=/opt/ros/jazzy
frontier_exploration_ros2=/tmp/.../install/frontier_exploration_ros2
core_ctest=17/17 passed
adapter_target_test_tag_ch2_online_admission=passed
NDEBUG=not present
```

The complete Adapter CTest also reports five failures in pre-existing deterministic/recovery/C4 tests because their historical input files are not part of the isolated package input. Those failures are retained as partial regression evidence and are not attributed to this task.
