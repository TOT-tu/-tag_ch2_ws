# TAG_CH2-C4-3-C2-A Explorer Readiness Recovery

Status: **COMPLETE**

Final classification:

- `EXPLORER_READINESS_RECOVERED`
- `REAL_EXPLORATION_EXECUTION_VERIFIED`
- `SINGLE_CAPTURE_CLOSED_LOOP_VERIFIED`

## Root cause and targeted recovery

The original run `...EXPORTER_RECOVERY_SINGLE_VERIFY_20261125_R2` did not demonstrate an Explorer algorithm failure. Its original `benchmark.log` records a Gazebo GUI rendering-window failure, segmentation fault, and required-process shutdown. The old runner nevertheless admitted Explorer Start from Planner ACTIVE plus a single raw Costmap message. Explorer then received only enough transient `/map` traffic to finalize its startup-rate estimate and produced no candidate or goal.

The production runner now fails closed until SLAM, Planner, Controller and BT Navigator are ACTIVE; `/map`, raw Costmap, and both Explorer Costmaps carry messages; simulation time advances; `map→odom→base_footprint` TF lookup succeeds; the `NavigateToPose` server is ready; and the complete state remains stable across a second observation. Start is accepted only from the parsed `accepted=true`, `scheduled=false`, `state=RUNNING` response. Explorer parameters are read through the already-discovered in-process ROS parameter services instead of a separate flaky CLI process.

The first environment used the previous offscreen display combination. It passed complete navigation readiness but was blocked before Explorer Start when the separate parameter CLI reported `Node not found`; Start/goal/Problem counts remained zero and the environment was fully removed. The authorized recovery restart used the historically successful X11/GPU deployment identity (`DISPLAY=:0`, GDM Xauthority, `NVIDIA_DRIVER_CAPABILITIES=all`, `LIBGL_ALWAYS_SOFTWARE=0`, no `QT_QPA_PLATFORM`).

## Tests and deployment

| Gate | Result | Actual command/evidence |
|---|---|---|
| XR-T1 | PASS | `python3 scripts/c4/tests/test_c4_3_explorer_readiness_recovery.py` |
| XR-T2 | PASS | XR test plus `test_c4_3_c2_a_exporter_recovery.py` and `test_c4_3_c2_a_pilot.py` |
| XR-T3 | PASS | Jazzy image/import/binary/launcher/validator preflight; image ID recorded in `deployment_identity.json` |
| Real engineering episode | PASS | external run `TAG_CH2_C4_3_C2_A_EXPLORER_READINESS_RECOVERY_20261126_R2` |

No Explorer C++ source or exploration algorithm was modified. The runtime algorithm source was frozen and pushed at `bd488e33270a76a926e3e9e25ed172db99de25ab`; Explorer remained `37db975e0ec26cba504a194b0d5dad2a22d6d012`.

## Real episode result

The full navigation gate was stable at 15.461 seconds: all four lifecycle nodes were ACTIVE, the `NavigateToPose` server was ready, the simulated clock advanced, both Explorer Costmaps and `/map` carried messages, and all required transforms were available. The only Explorer Start returned `accepted=true`, `scheduled=false`, `state=RUNNING`.

Explorer published and the Exporter received one non-empty batch (`session=frontier-explorer-1795676862121783025-1`, `batch_id=1`, `M=2`). Explorer dispatched one `NavigateToPose` goal and received acceptance. The Exporter produced three M=2 Problems; the production validator and a separate post-run invocation both returned PASS for all three, each with the exact four legal directed relations. Exporter terminal reason was `EXPORT_LIMIT_REACHED`.

Stop first returned `STOPPING` and the bounded confirmation returned `IDLE`. There were no active nonterminal goals and no post-Stop dispatch. Explorer and Exporter exited normally; benchmark received the owned SIGINT; both task containers were removed and no longer inspectable.

The immutable R2 runner summary used legacy labels `STRICT_TARGET_M_OBTAINED` and `target_candidate_count_obtained=1` even though record-level evidence correctly showed the accepted engineering Problem was M=2. The original file was not rewritten. Production code now emits `STRICT_ENGINEERING_PROBLEM_OBTAINED` and records actual observed M.

## Boundaries

- ROS environment starts: 2; pre-Start recovery restarts: 1.
- Explorer Starts: 1; formal Pilot episodes: 0.
- Navigate goals: 1/3; exported Problems: 3/3; capture duration: 2.881/90 seconds.
- C1 Exporter Action submissions: 0; C3 reference queries: 0.
- No new formal reference batch, L3 qualification, or formal risk export.
- `DATASET_ADMISSION=NOT_GRANTED`.
- `SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`.
- Explorer internal map callback count remains `UNKNOWN`; external audit counts are not relabeled as internal counters.

`TAG_CH2_OPEN_ISSUES.md` closes the actually verified Explorer readiness/candidate and cleanup blockers while retaining formal-Pilot, episode qualification, strict source association, and D0-EVAL closeout work.

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS` — the production runner, configuration validator, tests, report, ledger, and small structured evidence are tracked in this repository. Docker/ROS/Nav2, the fixed image, full logs, maps, binaries, and complete Problem directories remain external with explicit paths and content identities.

Recommended next stage: `NEW-PILOT-CAPTURE`, subject to GPT review and separate authorization. This task did not start it.
