# TAG_CH2 Native Reconstruction Gate 4–6 Report

Status: `COMPLETE_PENDING_GPT_REVIEW` (offline implementation and regression)

## Gate 4

Implemented the shared `IFrontierSelectionPolicy` contract and identity-bearing
selection context in the Explorer. Native MRTSP delegates to the existing
ordering implementation. TAG_CH2 has an asynchronous selection bridge. Normal,
Escape and preemption selection now use the same policy boundary while the
Explorer retains goal safety and dispatch ownership.

## Tests actually run

In `autonomous-exploration-benchmark:jazzy-harmonic`, with source-only mount and
an isolated `/tmp` workspace:

```text
colcon build --executor sequential --packages-select frontier_exploration_ros2 \
  --cmake-args -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON \
  -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
ctest --test-dir <workspace>/build/frontier_exploration_ros2 --output-on-failure
```

Result: `10/10 PASS`, including the new policy bridge test. `NDEBUG` was not
defined in the generated compile commands. The first run had two Escape
failures because the normal empty snapshot was passed to the policy; the source
fix binds the Escape snapshot and the affected tests were rerun.

The verified Explorer checkpoints are `9f72ca90dbc018ace951f83fdd94ffc34df57c68`
(Gate 4), `0388c68017d09f7dfc5c9c3e9103d9d325ca8813` (Gate 5 strategy
labels), and `c8fa41ec3376b3ae7e80ce42f0f640f9bfef9d0c` (cancellation/late
result isolation), `08a204bd8f3a000da1cde9b1198da000b1ed789c` (K=4/K=8
selection timing), and `959ffb4a4147249786fdffb9b763c110652b8dfc` (strategy
bridge timing; remote `tag-ch2-dev` matches the latter).

## Boundaries

No Bookstore, Gazebo, Explorer Start, NavigateToPose, ComputePathToPose or real
ROS session was run. Algorithm and Explorer full cross-package regression, the
K=4/K=8 performance comparison, and asynchronous cancellation race matrix are
Offline Gate 5/6 regression is complete. Native historical runtime behavior
remains `NOT_VERIFIED`.

The strategy adapters are transport-only labels: `HeuristicDpPolicy` records a
zero-query contract and `RiskSensitiveRefinementPolicy` records the two-stage
budget contract while the existing TAG_CH2 online backend remains responsible
for the actual DP, Admission, currency and query semantics. They have been
covered by the policy bridge test. They remain unauthorized for a real run.

The production Native MRTSP timing fixture measured approximately `0.099 ms`
per K=4 selection and `0.310 ms` per K=8 selection in the isolated Jazzy
Debug container (bounded horizon 4, three repeated calls). These are offline
selection timings, not Nav2 or end-to-end episode timings.

An offline `PRODUCTION_RUNTIME_COMPONENT_MANIFEST.json` now records the
Explorer, TAG_CH2 backend and external planner roles. It intentionally marks
all runtime components as `NOT_STARTED`/`NOT_VERIFIED_IN_THIS_STAGE`; the
manifest is not evidence of a deployed or native historical runtime.

## Joint Debug regression

The current three-package source tree built successfully in the Jazzy image with
`CMAKE_BUILD_TYPE=Debug`, `BUILD_TESTING=ON` and exported compile commands.
`tag_ch2_path_refinement` passed 16/16; `frontier_exploration_ros2` passed
10/10; and `tag_ch2_ros_adapter` passed 24/24. The adapter run mounted the
existing historical evidence directory read-only; both first-slot tests passed
once that required input was available. `NDEBUG` was absent from the Debug
compile commands.
