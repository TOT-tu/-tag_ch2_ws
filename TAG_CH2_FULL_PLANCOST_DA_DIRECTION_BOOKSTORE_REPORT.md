# TAG_CH2-FULL-PLANNER-COST-DA-DIRECTION-BOOKSTORE-V1

## Final delivery status

`INCOMPLETE（真实 S0 Pilot 已执行，但未满足完整探索验收）`

The implementation and the authorized single Bookstore engineering pilot were
completed within scope. The pilot did not reach
`FRONTIER_EXHAUSTED → RETURN_SUCCEEDED → STOP → CLEANUP`; therefore this is not
a successful full-exploration result and must not be used as evidence of method
quality or superiority.

The application and container were stopped and cleaned up. No second real
Bookstore run, formal research episode, Word-document edit, or automatic next
experiment was started.

## 1. Identity, versions, and delivery boundary

| Item | Value |
|---|---|
| Task | `TAG_CH2-FULL-PLANNER-COST-DA-DIRECTION-BOOKSTORE-V1` |
| Algorithm branch | `feature/ch2-full-plancost-da-direction-bookstore-v1` |
| Algorithm base | `b57249d94b3aa1304d7d80aa4f1b6c930d833094` |
| Algorithm delivered HEAD | `7c6dea87208c60221ee13ee9aba4a4ee9f16b56b` |
| Explorer branch | `feature/ch2-full-plancost-da-direction-bookstore-v1` |
| Explorer base | `11bf6c2a542d05c924d1902e1e72588f9932ece2` |
| Explorer delivered HEAD | `517a5b79d186f64155fef1e3431c7194bbaa6631` |
| Production identity | `FULL_PLANCOST_DA_DIRECTION_V1` |
| Deployment manifest SHA-256 | `aec881610cd7c3e88eaea1b9ba48a4ef326892550869212fbd5f0b115cf56f61` |
| Runtime image | `autonomous-exploration-benchmark:jazzy-harmonic` |
| Runtime image ID | `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59` |
| Build | ROS 2 Jazzy Debug |

The five unrelated pre-existing untracked documents in the Algorithm
repository were not staged or modified.

## 2. Implemented method

The new method is separate from `TWO_STAGE_OURS_ONLINE`, risk ranking,
sensitivity ranking, LazySP selection, and the legacy/Paper Layered strategies.
It provides four independent identities:

- `FULL_PLANCOST_DP_V1`
- `FULL_PLANCOST_DA_V1`
- `FULL_PLANCOST_DIRECTION_V1`
- `FULL_PLANCOST_DA_DIRECTION_V1`

For a frozen candidate set of size `M`, the production cycle enumerates exactly
`M²` legal directed relations: robot-to-frontier (`M`) and distinct
frontier-to-frontier (`M(M-1)`). It uses trusted Nav2 path polyline lengths in
metres, keeps physical path length separate from the unified access-cost
record, and runs the existing exact-K DP only after a complete matrix. DA and
direction are then evaluated inside the fixed-first exact-K cost band. Missing,
ordinary failed, stale, timed-out, or untrusted relations do not become
`+inf` unless the planner supplied a trusted explicit unreachable result.

The real run used `M=4`, `K=8`, `distance_weight=1`, `sensor_range_m=0`,
`gain_exponent=0`, `tau=0.1`, and `orientation_weight=0.2`. No risk or
sensitivity computation selected a query. The trace field `phase=PHASE2` is a
legacy trace label; it does not mean that the old two-stage algorithm ran.

## 3. Build and offline verification matrix

| Requirement | Result | Evidence |
|---|---|---|
| Host Debug core build | PASS | `build/host_full_plancost_v1` |
| Core CTest | PASS | 18/18, assertions enabled |
| Full production decision-cycle test | PASS | 9 legal relations, 9 submitted, 9 resolved |
| Frozen offline replay | PASS | 26 Problems × 4 modes = 104 records; 3640 `M²` replays |
| Physical-distance provenance | PASS | C3 reference planner path lengths; no Euclidean substitution |
| Sensitivity use in full modes | PASS | zero sensitivity queries in all four modes |
| ROS Jazzy Debug build | PASS | isolated verified container and manifest |
| ROS core CTest | PASS | 18/18 |
| ROS adapter CTest | PARTIAL | 26/28; two historical C4 fixture tests lack external fixture directory |
| Explorer CTest | PASS | 12/12 |
| ROS deterministic/recovery chains | PASS | 1/1, 1/1, 1/1 |
| Real G0–G8 gate | PARTIAL | readiness passed; G3 retained partial due absent historical fixtures |

The offline replay did not invoke a live Planner and does not constitute an
independent formal experiment.

## 4. Real Bookstore S0 pilot

### 4.1 Run accounting

- No-Gazebo engineering preflight: run `86160`, completed without Start or
  ComputePathToPose.
- Run ID `86161` was rejected by the identity registry before container/Gazebo
  creation because that ID was already reserved. It was not a real attempt.
- Exactly one real Start was confirmed: run ID `86162`, episode
  `CH2_FORMAL_FULL_PLANCOST_DA_DIRECTION_V1_S0_86162`.
- Explorer Start was sent and confirmed once. No repeated Start was issued.

Raw evidence is intentionally outside Git at:

`/home/robot/TAG_CH2_FULL_PLANCOST_DA_DIRECTION_BOOKSTORE_S0_20261216_86162`

### 4.2 G0–G8 gate result

| Gate | Result | Finding |
|---|---|---|
| G0 identity | PASS | Algorithm/Explorer SHA and run identity matched |
| G1 Debug/manifest | PASS | Required binaries loaded; manifest validated; adapter fixture caveat retained |
| G2 core checks | PASS | Decision-cycle core 18/18 |
| G3 ROS integration | PARTIAL | Adapter 26/28 only because two historical external fixtures are absent |
| G4 production behavior | PASS | Full and partial/failure classifications observed; deterministic recovery chains pass |
| G5 real decision | PASS | One complete physical Planner matrix, exact-K DP, and DA+direction execution |
| G6 parameter gate | PASS | Runtime readback verified expected parameters and node identities |
| G7 runtime identity | PASS | Persistent lifecycle, container identity, display and cleanup checks pass |
| G8 readiness | PASS | Stable readiness, TF, costmap/occupancy and lifecycle evidence pass |

The pilot acceptance itself is `FAIL`: readiness does not compensate for the
missing completion chain.

## 5. Decision, Planner, and Currency evidence

There were 6 formal decision requests and 48 Planner submissions. The aggregate
counts were:

- 43 trusted planning-result observations;
- 40 `B3_CURRENT` admissions;
- 3 `DIAGNOSTIC_ONLY` admissions;
- 5 `NO_RESULT` relations;
- 40 actual matrix updates;
- 0 baseline fallbacks;
- 0 lightweight outputs.

Decision 1 had `M=3`, expected and resolved `9/9` relations, status
`FULL_MATRIX_RESOLVED`, 9 `B3_CURRENT` admissions, working-matrix revision 9,
and final digest `ad09935221816d3f`. Exact-K selected sequence `[1,3,2]` with
first target source index `0` / target `1`. The observed fixed-first values
were:

| First target | Fixed-first cost | DA | Direction cosine | Combined score |
|---:|---:|---:|---:|---:|
| 1 | 4.47914 | -0.990856 | 0 | -0.362054 |
| 2 | 4.45582 | -1.64313 | 0 | -0.600392 |
| 3 | 4.82166 | -1.81881 | 0 | -0.664584 |

The direction term was neutral because no valid motion history existed
(`motion_heading_valid=false`); a default angle was not fabricated.

Decision 2 submitted 2 relations and stopped at a post-query Currency check:
`HARD_INVALIDATION:POST_QUERY_CURRENCY_CHECK:INPUT_REFRESH_REQUIRED:FORMAL_MAP_OR_COST_CHANGE`.
Decision 3 submitted 1 relation and decision 4 submitted 4 relations, with the
same post-query invalidation. Decisions 5 and 6 submitted 16 relations each,
but ordinary Planner failures left 2 and 3 unresolved relations respectively.
The production full strategy correctly refused to treat those ordinary
failures as trusted unreachable edges and did not dispatch a new decision.

This proves `DECISION_OUTPUT_AVAILABLE=YES` for the first decision only. It does
not prove `DECISION_QUALITY_VERIFIED=YES`; there is no trusted independent
quality reference for this online pilot.

## 6. Navigation and event timeline

The first selected goal was dispatched once. It entered `EXECUTING`, was
intentionally canceled by the configured preemption rule when the frontier was
within `0.49 m` of the `0.50 m` threshold, and reached terminal status `5`
(`CANCELED`). There was no success or abort, no return goal, and no next-goal
gap to measure. Dispatch-to-terminal wall time was approximately `6.487469 s`.
The navigation observer recorded no dropped records, with callback maximum
latency about `6.47 ms` and shutdown flush complete. Navigation was not the
primary stop cause.

The event sequence was:

1. G0–G8 readiness and persistent lifecycle confirmation passed.
2. One Explorer Start was accepted.
3. Decision 1 resolved a complete matrix and dispatched one goal.
4. The goal was canceled by near-completion preemption.
5. Decision 2 first exposed a post-query Currency hard invalidation.
6. Decisions 3 and 4 repeated bounded input-refresh invalidation.
7. Decisions 5 and 6 encountered ordinary Planner failures and produced
   partial matrices.
8. Explorer emitted
   `EXPLORATION_SESSION_STOP_REQUESTED` with
   `EXPLORATION_RECOVERY_EXHAUSTED:NONREFRESH_FAILURE_LIMIT`.
9. Explicit Stop and cleanup completed; the application and container were
   removed, but exploration completion was not confirmed.

The required terminal facts are therefore:

`FRONTIER_EXHAUSTED=FALSE`, `RETURN_SUCCEEDED=FALSE`,
`STOP=CONFIRMED`, `CLEANUP=CONFIRMED`.

## 7. Failure analysis

### First abnormal event

The first abnormal event after the successful initial decision was the second
decision's post-query Currency rejection. Its recorded category was
`INPUT_REFRESH_REQUIRED:FORMAL_MAP_OR_COST_CHANGE`. Bounded Currency records
before the final check still reported current inputs, but the final transition
was only represented in the decision JSON and Explorer log, not by a detailed
final Currency observation. The raw costmap-pair observer recorded
`accepted=0,written=0` in all six decisions, so the exact raw-only causal chain
is not fully observable. The benchmark log does show map/costmap geometry
changes during the interval; this report does not promote that correlation to
proof of an exact raw-only cause.

### Direct stop cause

Explorer stopped because its bounded recovery budget was exhausted:
`EXPLORATION_RECOVERY_EXHAUSTED:NONREFRESH_FAILURE_LIMIT`, categorized as
`RECOVERY_BUDGET_EXHAUSTED`.

### Why recovery did not resume

The strict production Currency policy rejected post-query input changes. The
full strategy refused partial matrices and untrusted ordinary Planner
failures. No baseline fallback was used (`0`), and the bounded redecision/recovery
budget ended. This is not correctly summarized as “Currency failed” alone:
ordinary GridBased planning failures independently produced unresolved edges in
decisions 5 and 6.

### Navigation classification

There is no evidence of a long `ACTIVE` stall or an `ABORTED` navigation goal.
The only goal was canceled through the configured preemption path. Navigation
was a downstream incomplete-progress symptom, not the first stop cause.

## 8. Acceptance and evidence integrity

| Claim | Status |
|---|---|
| `FULL_EXPLORATION_ACCEPTANCE` | FAIL |
| `OURS_METHOD_PARTICIPATION` | `CONFIRMED_FOR_ONE_FULL_MATRIX_DECISION_ONLY` |
| `DECISION_OUTPUT_AVAILABLE` | YES for decision 1 only |
| `DECISION_QUALITY_VERIFIED` | NO |
| `CORE_READINESS_EVIDENCE_COMPLETE` | PASS |
| `FULL_DIAGNOSTIC_EVIDENCE_COMPLETE` | PARTIAL |
| `RUNTIME_DEPENDENCY_GIT_COVERAGE` | PASS for project-owned code/config/test/runner dependencies |
| `ACCEPTANCE_EVIDENCE_INTEGRITY` | PASS; failure is reported without relabeling |
| Coverage evaluation | `NOT_VERIFIED` |
| New formal scientific episode/data | NO |
| Engineering runtime evidence | YES, one pilot |

Full diagnostic evidence remains partial because the raw costmap observer did
not capture accepted/written pairs, the final Currency transition lacks a
detailed observation, and the coverage evaluator did not produce a verified
coverage result. The raw evidence manifest also records absent persistent probe
files that were not required for the successful persistent lifecycle gate.

## 9. Evidence index

The machine-readable report and evidence index are committed next to this file.
The large raw evidence remains external and is referenced by absolute path.
Key raw SHA-256 values are included in
`TAG_CH2_FULL_PLANCOST_DA_DIRECTION_BOOKSTORE_EVIDENCE_INDEX.json`.

Important evidence groups are:

- Decision: `episode/decision_1.json` through `decision_6.json` and matching
  `*_traces.json`.
- Planner/matrix: `episode/decision_navigation_closure_summary.json` and
  `analysis/TAG_CH2_OURS_ENDGAME_PLANNER.csv` / `...MATRICES.csv`.
- Currency: decision JSONs, `episode/tag_ch2_online.log`, and
  `analysis/TAG_CH2_OURS_ENDGAME_DECISIONS.csv`.
- Navigation: `episode/nav_diagnostic/navigate_status.jsonl`,
  `navigate_feedback.jsonl`, `analysis/TAG_CH2_OURS_ENDGAME_NAVIGATION.csv`.
- Unified timeline: `analysis/TAG_CH2_OURS_ENDGAME_EVENT_TIMELINE.csv`.
- Stop/cleanup: `episode/runtime_stop_trigger.json`, `frontier_explorer.log`,
  `cleanup_stop.log`, and `process_cleanup_summary.txt`.

## 10. Required next work, not performed in this task

Before any further real run, perform offline tests and a bounded engineering
fix for: (1) detailed observation of the post-query Currency transition and
raw-costmap pairs; (2) stable-map/refreeze and recovery semantics without
silently relaxing production admission; (3) ordinary Planner failure and map
geometry diagnostics; and (4) tests covering the real runner's recovery and
cleanup path. Only after those results are independently reviewed should a new
runtime authorization be considered. This delivery stops here.
