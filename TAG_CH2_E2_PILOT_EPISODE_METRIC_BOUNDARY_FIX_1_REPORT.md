# TAG_CH2-E2-PILOT-EPISODE-METRIC-BOUNDARY-FIX-1

Status: `EPISODE_METRIC_BOUNDARY_FIX_1_COMPLETE_PENDING_GPT_REVIEW`

This is a bounded offline and controlled-ROS repair. No Bookstore, Gazebo,
Nav2, SLAM, Explorer Start, NavigateToPose, ComputePathToPose or formal
episode was executed.

## Repairs

1. The Explorer completion callback now attempts the production
   `FRONTIER_EXHAUSTED` event before the legacy completion topic. The event is
   marked published only after a valid ROS-sim timestamp and publisher are
   available, is reset on a new Start, and is emitted at most once per episode.
   The legacy completion topic remains independent. Return success now requires
   a recorded accepted return UUID with 32 hexadecimal characters; missing or
   invalid identity produces `RETURN_UUID_NOT_VERIFIED` and no success event.
2. `EpisodeMetricAccumulator` now enforces the event whitelist, identity,
   order, uniqueness, positive ROS-sim timestamps, dispatch ID, UUID and
   terminal status 4. Collector distance rows read the accumulator's single
   odometry state; duplicate/backward timestamps, frame changes and large
   discontinuities are retained as rejections and cannot be interpolated across
   invalid segments.
3. Time and distance admission are independent. Complete trusted event times
   remain measurable when odometry brackets are absent; distance remains
   `NOT_MEASURED`. `validate_completion_crosscheck()` compares the Collector
   return UUID with `analyze_e1_runtime.analyze()` output.
4. The complete positive test is now a discovered unittest and uses bounded
   0.50 s interpolation brackets. The suite has 10 executed tests, including
   return identity/status, duplicate/order, frame/discontinuity and independent
   time admission cases.
5. Collector writes a fresh, PID- and Episode-bound `collector_ready.json`.
   E1 refuses Explorer Start unless the current Collector reports event
   subscription, simulation clock, odometry and identity readiness and the ROS
   graph has a subscriber.

## Actual verification

| Check | Result | Evidence |
|---|---|---|
| Collector unit/negative suite | PASS | `python3 scripts/e2/test_episode_metric_boundary.py` — `Ran 10 tests`, exit 0 |
| G0 contract regression | PASS | `test_three_mode_pilot_contract.py`, all required checks PASS |
| E2/E1 and prior algorithm regressions | PASS | readiness, metrics, monitor, analyzer, runner and capture suites |
| Controlled ROS2 transport | PASS | Jazzy container, `test_episode_metric_ros_transport.py`; Publisher/Collector/QoS, `/clock`, `/odom`, 3 events, output files and ready state verified |
| Explorer production callback and return identity | PASS | Jazzy Debug CTest: `165 tests, 0 errors, 0 failures, 0 skipped` |
| Host ROS build | NOT_USED | host is Humble and lacks required Jazzy/Nav2 dependencies |
| Real Bookstore provenance | NOT_YET_OBSERVED | prohibited by this task |

The controlled ROS test produced `time_measurement_status=PASS`,
`distance_measurement_status=PASS`, total time 125 s and total odometry
distance 30 m. It used a synthetic publisher, so it proves
`CONTROLLED_ROS_TRANSPORT=PASS`, not `REAL_EXPLORER_TO_COLLECTOR=PASS`.

## Identity and contract

The corrected Explorer SHA is
`76f23ce8bcf4d7bc8f604776e75c11ee5a3dd17e`. The Pilot contract and all three
future command templates now use that SHA. Algorithm implementation tests were
run against `854ce6a4261c31e61141a4cdeb393c2f0b263917`; documentation/config
final HEAD is recorded separately. Three-mode budgets and fairness parameters
were not changed. Deployment binary SHA remains `NOT_GENERATED_FOR_OFFLINE_TASK`.

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`: all project-owned collector, tests,
scripts, launch/configuration and reports are in Git; Jazzy/Docker/ROS packages
are external dependencies recorded by command and image identity.

## Remaining boundary

`REAL_BOOKSTORE_METRIC_PROVENANCE=NOT_YET_OBSERVED`,
`REAL_EXPLORER_NAVIGATION=NOT_RUN`, `DATASET_ADMISSION=NOT_GRANTED`, and formal
thesis statistics remain unauthorized. GPT must independently review the
production callback path, the controlled transport evidence, the current
source identity and the readiness gate before any Pilot authorization.
