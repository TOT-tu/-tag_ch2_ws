# TAG_CH2-E2-PILOT-EPISODE-METRIC-BOUNDARY-CLOSEOUT

Status: `EPISODE_METRIC_BOUNDARY_CLOSEOUT_COMPLETE_PENDING_GPT_REVIEW`

This is an offline closeout. No Bookstore, Gazebo, Explorer Start, Nav2 Action,
or formal episode was run (`BOOKSTORE_START=0`, `GAZEBO_START=0`,
`REAL_EXPLORER_START=0`, `COMPUTE_PATH_TO_POSE=0`, `NAVIGATE_TO_POSE=0`).

## Implementation

Algorithm files changed are `scripts/e2/collect_episode_metrics.py`,
`scripts/e2/test_episode_metric_boundary.py`, `scripts/e2/run_e2_experiment.sh`,
`scripts/e1/run_e1_online.sh`, the three G0 contract/checklist documents, and
this report/result/design. Explorer's observation-only change is committed
separately in `frontier_exploration_ros2`.

The Explorer emits Start, first natural frontier exhaustion, and confirmed
return-success events from production callbacks. The event timestamp is the
node ROS clock in integer nanoseconds. Return UUID and dispatch identity come
from the accepted return goal context. Collector and Explorer use the same
episode ID; a readiness check runs before Start.

## Tests

| Requirement | Result | Evidence |
|---|---|---|
| Source-stamped event schema and return callback | PASS | Explorer Debug CTest, 165 tests, including `ReturnSuccessInvokesEpisodeBoundaryObserverOnce` |
| Collector event handling and bounded odometry association | PASS | `python3 scripts/e2/test_episode_metric_boundary.py`, 3/3 |
| Episode metrics | PASS | production `episode_interval_metrics()` through `EpisodeMetricAccumulator` |
| Negative cases | PASS | wrong episode, duplicate/zero event time, backward odometry, bracket/time bounds |
| E2→E1 identity | PASS | `E2_EPISODE_ID` export and explicit E1/Explorer/collector arguments; regression suite |
| Existing algorithm scripts | PASS | E2 readiness, metrics, monitor, E1 analyzer/runner/capture tests |
| Controlled ROS transport | NOT_RUN | prohibited by this task's no-runtime boundary |
| Real Bookstore metric provenance | NOT_YET_OBSERVED | requires a separately authorized Pilot |

Actual commands and concise logs are in the evidence repository directory
`pilot_episode_metric_boundary_closeout_20261204/`.

## Metric semantics

The synthetic production fixture yields `explore_time_s=100`,
`return_time_s=25`, `total_time_s=125`, `explore_distance_m=24`,
`return_distance_m=6`, and `total_distance_m=30`. These values are obtained
after event parsing and bounded odometry interpolation, not by directly
injecting the final metric fields. In a real run, missing or invalid event or
odometry evidence remains `NOT_MEASURED`.

## Identity and reproducibility

`ALGORITHM_TESTED_SOURCE_SHA` and `EXPLORER_TESTED_RUNTIME_SHA` are recorded in
the result JSON and evidence manifest. The Explorer Debug build used Jazzy
image `autonomous-exploration-benchmark:jazzy-harmonic`; it completed with
`Summary: 165 tests, 0 errors, 0 failures, 0 skipped`. Host ROS Humble was not
used as ROS evidence. No deployment binary was generated for a real run.

`RUNTIME_DEPENDENCY_GIT_COVERAGE` is PASS for the project-owned scripts,
launch/configuration and tests included in the two commits; Docker and ROS
system packages remain documented external dependencies.

## Remaining boundary

Offline production behavior is complete pending GPT review. It does not grant
Pilot permission and does not establish real Bookstore event transport,
odometry quality, or formal episode admission. The next real-runtime task must
rebuild/deploy the new Explorer revision and satisfy the ROS Runtime Policy V2
gates before Start.
