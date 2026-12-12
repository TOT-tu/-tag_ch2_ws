# TAG_CH2-CH2-S0-REAL-MEASUREMENT-CHAIN-VALIDATION-AND-PLANNER-TIMING-AUDIT

Status: `INCOMPLETE` / `GAZEBO_S0_POSE_REAL_NOT_VERIFIED` / `S0_FIXED_ROI_MEASUREMENT_CHAIN_INCOMPLETE` / `OURS_PLANNER_TIMING_AUDIT_COMPLETE` / `FORMAL_BOOKSTORE_EXPERIMENT_STILL_BLOCKED`.

## Real S0 pilot

The single authorized real Bookstore start used run ID `98406`, episode `CH2_FORMAL_HEURISTIC_DP_ONLINE_S0_98406`, Algorithm runtime SHA `bc41bb089af8bf86f1bb8c2235b5f234196e165e`, Explorer SHA `11bf6c2a542d05c924d1902e1e72588f9932ece2`, world SHA `ff40af6491f64be438fbf6d40298d981ef7a5f5ffb7f4489aeee00d885121498`, image ID `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`, and actual RMW `rmw_fastrtps_cpp`.

G0–G5 passed: static identity, Docker/X11, Persistent lifecycle, stable readiness, Collector/observer and parameter readback. The actual parameters were Heuristic, M=12, K=8, Bq=0, Bdp=32, alpha=.4, Lightweight ON and Endgame OFF. The pose reader then queried `/world/default/pose/info` for unique entity `mogi_bot` before any Start. Gazebo Harmonic returned multiple JSON documents in the `gz topic --json-output -n 1` stream; the reader used single-document `json.loads`, produced `Extra data`, and failed closed. `START_REQUEST_STATE=NOT_SENT`; no Explorer Start, ComputePathToPose or NavigateToPose goal was submitted.

This is a valid safety-gate failure, not a successful measurement episode. Collector preserved `terminal_failure_last_valid` and `cleanup_final`, but correctly did not create `exploration_end` or `return_succeeded`. All process cleanup roles were confirmed; application Stop was not applicable because Start was never sent. The benchmark was started once and cleaned up once; no retry was performed after this failure.

Evidence root: `/home/robot/TAG_CH2_BOOKSTORE_S0_REAL_MEASUREMENT_VALIDATION_20261212_98406`. The first pre-Gazebo socket failure at run `98404` did not send Start; its evidence is retained separately. Preflight `98405` passed after the minimal fixes.

## Measurement qualification

| field | result |
|---|---|
| `RAW_MAP_METRIC_STATUS` | `PARTIAL` — terminal last-valid map exists, full required snapshot set is absent |
| `GAZEBO_INITIAL_POSE_STATUS` | `NOT_VERIFIED` — real topic observed, JSON stream parse failed |
| `WORLD_MAP_TRANSFORM_STATUS` | `NOT_VERIFIED` |
| `FIXED_ROI_METRIC_STATUS` | `NOT_MEASURED` |
| `COVERAGE_QUALIFICATION_STATUS` | `NOT_VERIFIED` |
| `ROI_MAP_OVERLAY` | `NOT_PRODUCED` — producing one would require unverified world/map registration |

No S0 position/yaw error is reported because no valid actual pose was parsed. The configured S0 `(1.23, 6.35, 0.11, -3.10)` is not used as an observed pose.

## Ours 98203 timing audit

The 27 Planner query records were independently read from `decision_*_traces.json`. Each of the 27 has `submitted_at_offset_ns` and `completed_at_offset_ns`; their end-to-end query interval is measurable. The durations are not the Planner server's internal CPU time.

| quantity | value |
|---|---:|
| query records | 27 |
| query phases | PHASE1 17; PHASE2 10 |
| status distribution | SUCCESS 11; FAILURE 3; STALE 13 |
| mean request-to-completion | 4.400068 ms |
| median | 3.955816 ms |
| P95 (inclusive empirical quantile) | 8.251736 ms |
| maximum | 8.585210 ms |
| sum of request-to-completion intervals | 118.801848 ms |
| Planner server internal processing time | `NOT_MEASURED` |
| decision total time | `NOT_MEASURED` |
| risk feature time | `NOT_MEASURED` |
| sensitivity time | `NOT_MEASURED` |
| DP time | `NOT_MEASURED` |
| query/navigation overlap | no trace evidence of query interval extending past `used_at_offset_ns`; this does not prove no system-level overlap |

The 27 intervals are request-to-result evidence from the decision trace. They must not be added to the 77.30 s exploration time as an alleged time penalty. The Heuristic/Ours pilot differences remain 3.59 s exploration time and approximately 7.3764 m exploration distance, descriptive only; neither difference identifies Planner overhead or proves superiority.

## Q1–Q15

1. **Q1 actual S0 pose?** `FAIL` — topic read was attempted, parse failed closed.
2. **Q2 before Start?** `PASS` — pose gate ran before Start; Start was not sent.
3. **Q3 actual pose/yaw error?** `NOT_MEASURED` — no valid actual pose.
4. **Q4 G0–G8?** `PARTIAL` — G0–G5 passed; G6 pose gate correctly blocked; G7 exploration not entered; G8 process cleanup passed.
5. **Q5 Heuristic exploration/return?** `NOT_RUN` — no Start.
6. **Q6 complete map/SHA?** `PARTIAL` — terminal last-valid map and TF artifact exist; required full six-snapshot archive is absent.
7. **Q7 ROI mapping?** `NOT_VERIFIED`.
8. **Q8 overlay misalignment?** `NOT_MEASURED` — no valid registration, so no overlay was produced.
9. **Q9 exploration-end ROI coverage?** `NOT_MEASURED`.
10. **Q10 return-end ROI coverage?** `NOT_MEASURED`.
11. **Q11 exploration time/distance?** `NOT_MEASURED` for this run.
12. **Q12 98203 query timing?** `PASS` for trace-level end-to-end intervals; not internal Planner CPU time.
13. **Q13 mean/P95/total?** `PASS` at trace-level: 4.400068 ms / 8.251736 ms / 118.801848 ms.
14. **Q14 Planner vs decision time?** `PARTIAL` — query interval is separable; internal Planner, risk, sensitivity, DP and full decision timings are absent.
15. **Q15 formal experiment ready?** `FAIL` — pose parser fix is implemented offline, but real S0 measurement and ROI qualification remain unverified; the 60-episode experiment remains blocked.

## Next instrumentation requirement

Future formal runs should record observation-only monotonic timestamps for Planner submit, goal response, result reception, risk extraction, sensitivity evaluation, DP start/end and decision completion, with no decision-policy change. A dedicated timing-overhead check is required before using these fields in formal performance analysis.

## Validation matrix

| validation item | status | evidence |
|---|---|---|
| Jazzy Debug affected build | PASS | deployment build log and bound manifest under `/home/robot/TAG_CH2_CH2_S0_MEASUREMENT_VALIDATION_DEPLOYMENT_20261212` |
| Path-refinement CTest | PASS | 17/17 |
| Relevant ROS adapter tests | PASS | 7/7, including admission, action executor, oracle, refreeze, deterministic chain and currency recovery |
| Measurement/coverage Python regression | PASS | 36/36, including multi-document Gazebo JSON parser fixture |
| Shell syntax and diff hygiene | PASS | `bash -n` and `git diff --check` |
| Real S0 pose and fixed-ROI chain | FAIL_CLOSED / NOT_VERIFIED | run `98406`, pose gate blocked before Start |

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS` for the current source/test/report set after the final commit. `ACCEPTANCE_EVIDENCE_INTEGRITY: PARTIAL` because the authorized real chain failed closed before Start and the fixed parser cannot receive a second Gazebo run under this contract.
