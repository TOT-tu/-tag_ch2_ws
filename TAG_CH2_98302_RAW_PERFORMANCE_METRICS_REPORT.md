# TAG_CH2-CH2-98302-METRICS-GAZEBO-POSE-AND-BASELINE-FREEZE

## 98302 raw-metric extraction

Status: `PASS` for descriptive performance extraction; `PARTIAL` for formal fixed-ROI coverage because the historical episode has no legally captured Gazebo initial pose.

The values below are read from the immutable raw episode files, not from screenshots or manually estimated trajectories. Time is ROS simulation time; distance is the validated odometry cumulative-distance plus bounded boundary-event interpolation.

| metric | 98302 Heuristic Lightweight ON |
|---|---:|
| episode id | `CH2_FORMAL_HEURISTIC_DP_ONLINE_S0_98302` |
| exploration time | 80.89 s |
| return time | 25.06 s |
| total task time | 105.95 s |
| exploration distance | 43.7527294989846 m |
| return distance | 15.97241185910869 m |
| total distance | 59.72514135809329 m |
| NavigateToPose dispatches | 10 |
| SUCCEEDED (status 4) | 1 |
| CANCELED (status 5) | 8 |
| ABORTED (status 6) | 1 |
| formal decision requests | 16 |
| planner submissions | 0 |
| Lightweight configuration | ON |
| Frontier Exhausted | PASS |
| Return Succeeded | PASS |
| Collector/full-map archive | PASS; 6 snapshots, no missing snapshots, all TF pairs PASS |
| cleanup | PASS; application stop, process cleanup and IDLE confirmation recorded |

Boundary order is `EXPLORATION_STARTED` at 31.22 s, `FRONTIER_EXHAUSTED` at 112.11 s, and `RETURN_SUCCEEDED` at 137.17 s. The interval file reports all distance/time association statuses as `PASS`, and the three distances satisfy the reported exploration-plus-return total within the stored floating-point precision.

Decision evidence shows no Planner refinement query was submitted. The episode therefore demonstrates normal rolling exploration with Lightweight enabled, not a Planner-query or two-stage-method performance result. The raw decisions include query-budget fallbacks, Lightweight non-certified estimates, and hard invalidations; those are retained as observed behavior.

## Historical identity and qualification limits

98302 used Algorithm runtime SHA `1b2c104aa8217d9105f44c302cc8029909565630` and Explorer SHA `11bf6c2a542d05c924d1902e1e72588f9932ece2`. These are historical runtime identities and must not be confused with the current report commit.

`episode/metrics/full_map_artifacts/artifact_manifest.json` is PASS, but `episode/gazebo_initial_entity_pose.json` was not produced. The post-run evaluator consequently cannot certify fixed-ROI coordinate registration. No synthetic pose file was created.

Evidence roots:

- `/home/robot/TAG_CH2_HEURISTIC_LIGHTWEIGHT_S0_REAL_PILOT_98302/episode`
- `episode/metrics/episode_interval_metrics.json`
- `episode/metrics/episode_boundary_events.jsonl`
- `episode/metrics/collector_status.json`
- `episode/decision_navigation_closure_summary.json`
- `episode/frontier_explorer.log`

Classification: `DESCRIPTIVE_PILOT_COMPARISON_ONLY`; not a statistical performance claim and not a formal Chapter 2 sample.
