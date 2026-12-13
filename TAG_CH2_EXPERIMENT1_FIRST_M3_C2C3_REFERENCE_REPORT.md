# TAG_CH2 Experiment 1: first Bookstore M=3 C1/C2/C3 reference audit

## Outcome and qualification

**Status: INCOMPLETE / REFERENCE_STATUS_MATRIX_COMPLETE.** All nine authorized `ComputePathToPose` goals were submitted once and reached trustworthy terminal states. Eight yielded finite paths; `(3,2)` yielded `NO_VALID_PATH` (Nav2 error 208). An independent verifier reproduced all eight costs and generated a complete **status** matrix. The production C3 diagnostic explicitly reports `formal_reference_matrix=false`, `diagnostic_only=true`, `l3_granted=false`; this report does not promote it to L3. Individual Action execution durations were not saved by the production audit, so the required per-query timing acceptance item remains `NOT_VERIFIED`. No further Action is authorized in this task.

The matrix is suitable for review as a **controlled fixed-Problem reference candidate**. It is not proof that the original online planner used the same Costmap, nor a complete finite-cost matrix. Future exact-K evaluation must handle the unavailable edge and wait for GPT review. M=6 reference querying is **not authorized or executed**.

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`: production C2/C3 Python came from clean Algorithm source SHA `4fbf3fad0a12c146d36a242011260c6f64fa612d`; the actual Jazzy image ID, probe hashes, C1 inputs, C2/C3 outputs and query proofs are recorded outside Git. The newly added independent verifier ran after the real Actions and did not change their execution source. Its versioned code and the summary are included in this delivery.

`ACCEPTANCE_EVIDENCE_INTEGRITY: FAIL`: 28 indexed C1 files were rehashed against the untouched original index, both C1 Problems passed strict reload, each C3 audit and execution proof was read and bound to a C1 relation, and the paths were recomputed. Per-query timing and L3 qualification remain open. `C1_SOURCE_MAP_ASSOCIATION=NOT_VERIFIED` throughout. This FAIL describes the unmet full acceptance contract; it does not invalidate the recorded Action outcomes.

## Source and original C1 evidence

| Item | Recorded identity or result |
| --- | --- |
| Algorithm at start and at C2/C3 execution | `4fbf3fad0a12c146d36a242011260c6f64fa612d` (`main`, local and remote at start) |
| Algorithm source at original C1 capture | `3c7bf1921d64d88f0701214768416767f2e34629` |
| Explorer at start and at C1 capture | `11bf6c2a542d05c924d1902e1e72588f9932ece2` (`tag-ch2-dev`, local and remote at start) |
| C1 episode/run | `85002`, one Bookstore episode, two distinct Candidate Batches |
| M=3 Problem | `5b0099ccfddc4278ebda0e75c9c7619f5e6c863cfc8698aed5488324dff9eee1`, configured K=8, effective K=3, 9 legal directed relations |
| M=6 Problem | `954080848dfea73aae1edd38b592535bed06ad1cee8f4c0d9be93f0de014982c`, configured K=8, effective K=6, 36 legal directed relations |
| Original index | `/home/robot/TAG_CH2_EXPERIMENT1_FIRST_BOOKSTORE_REAL_C1_PILOT_20261213/evidence_index.json`, SHA-256 `8f892708cfa29871134c58596bfacab5c4cab7d9e2af2eb891cd542ae5101f67`; 28/28 entries had matching size and hash |
| C1 input qualification | `C1_RAW_EVIDENCE_INTACT=PASS`, `C1_STRICT_LOADER_PASS=PASS_BOTH`, `POST_CAPTURE_SELECTION_VERIFIED=PASS`, `CONTROLLED_REFERENCE_INPUT_ELIGIBLE=PASS`, `STRICT_ONLINE_MAP_ASSOCIATION_VERIFIED=NOT_VERIFIED` |

Strict `read_c1_problem` checked the manifests, all source file hashes, grid content and geometry, robot pose, candidate order, query configuration and complete relation sets. It fenced source files before and after reading. The original runner's `NO_ELIGIBLE_PROBLEM` arose from an absolute scene path interpreted in a different container path. The post-capture adapter reloaded the **same two original Problem IDs** and selected both using the pre-query Candidate Batch rule. Its `PROBLEM_DATA_PASS` does not overwrite the original runner result. Planner cost, risk and sensitivity were not selection inputs.

The runner's capture-window monotonic timestamps `7473853965915` to `7479276988082` give **5.423022167 s**, measured after the Capture trigger response and around Explorer Start/Stop. The Exporter uses its own steady-clock Capture start; its second asynchronous export completed at **9.507670371 s**. The Exporter finishes queued export work during cleanup after Runner Stop. Distinct start events and work completion explain why the durations cannot be equated; the exact offset between the two starts is not independently established. Both are far below the 90 s cap. `UNEXPECTED_EXPORTER_EXIT` is the Exporter's initialized default terminal reason; the saved run shows two exports and clean child/process cleanup, with no separate abnormal-exit evidence. Exact process-level cause of that text remains `NOT_VERIFIED`.

## C2 controlled environment

Executed production `scripts/c2/run_c2_1.sh` once with the original M=3 directory and an external evidence directory. Result: `PASS`, context `14c2292d72273327f540fe50508e1b464f58f5da4b9e2fcdfbf04f27d059f913`, zero `ComputePathToPose`, zero `NavigateToPose`, zero clear calls, cleanup `PASS`. The fixed map publisher and TF, planner Action service, planner and Global Costmap Persistent GetState each had one owned instance; both lifecycle states were ACTIVE (`3`). Map roundtrip and runtime parameter comparison passed. The controlled ROS domain was 184. Image: `autonomous-exploration-benchmark:jazzy-harmonic`, ID `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`; ROS distribution Jazzy. `ACTUAL_RMW=NOT_VERIFIED` by direct runtime query in this task.

C1 OccupancyGrid is the frozen source for the C2 map; controlled OccupancyGrid identity and content are stored in the C2 Context. C1 Raw and C2 Global Costmap have identical geometry: `203×139`, resolution `0.05000000074505806 m`, origin `(-1.210851719475654,-1.252579348005356)`, yaw `0`, frame `map`. Their cost values differ in **1,723 / 28,217 cells (6.106%)**. C1 Raw hash `cd091af82d6e3fb46721c673fc9deb78b0e685ccb466fa02ddbffb33d2a7b9df`; C2 controlled hash `4bb5d055b20107bcb59cc69220538fb5feccb1b15c84cd2d9b5e5611b12a8f6b`. The category transitions and endpoint-neighborhood differences are in the original `map_comparison.json`. This is a `CONTROLLED_INPUT_VARIANT`, with `strict_map_association=NOT_VERIFIED`.

## C3 real query and independent matrix

The zero-Action prepare mode passed after a read-only worktree `.git` mount correction. The first prepare invocation stopped before starting an environment or sending any Action. The formal `EXECUTE_FULL_M2` production coordinator ran once on the frozen M=3 input in isolated ROS domain 198, with a 600 s batch deadline and a hard nine-submission cap. Context `a52708cb19e90a822cc39ed19cf748fd6bf08ed4aea30798c5776d93faef007d`, batch `d40a9cad-2550-4ccd-9fea-a3f0b48d0c7a`, planner configuration identity `71fa7289f58fb08f48f66eeba2d52aab228a134458941b7a009070a93a84776e`, planner implementation identity `e51d4539c35828cda9ed52fb280128a8cb23732bca0af6e671184e2115fc7bd5`. All nine relation requests used C1 endpoints, `GridBased`, and explicit start poses. Batch query wall time was **28.826814763 s**. Nine attempts were committed, nine Action submissions confirmed, no timeout or unknown Action state, and cleanup passed. Each Action has an accepted goal and a confirmed terminal state. The missing per-Action duration is recorded as `null` in the result JSON.

The independent verifier reads each raw path, adds endpoint corrections to the polyline length, applies the **C1 frozen cost parameters**, checks the Euclidean lower bound, and compares with the production cost. For this Problem `distance_weight=1`, `sensor_range_m=0`, `gain_exponent=0`; thus the cost equals endpoint-adjusted length. The verifier also checks C1 relation endpoints and identities, proof hashes, Planner error semantics and Action cleanup. A mutated relation and a mutated raw path were separately rejected (`DUPLICATE_OR_ILLEGAL_EDGE`, `COST_RECOMPUTATION_MISMATCH`).

| Query | Edge | Terminal/status | Independent refined length (m) | Reference cost | Qualification |
| ---: | :---: | --- | ---: | ---: | --- |
| 1 | 0→1 | SUCCEEDED / SUCCESS | 2.651654642873009 | 2.651654642873009 | L2 valid |
| 2 | 0→2 | SUCCEEDED / SUCCESS | 3.4310870485116953 | 3.4310870485116953 | L2 valid |
| 3 | 0→3 | SUCCEEDED / SUCCESS | 2.775720283392659 | 2.775720283392659 | L2 valid |
| 4 | 1→2 | SUCCEEDED / SUCCESS | 3.9703429802973904 | 3.9703429802973904 | L2 valid |
| 5 | 1→3 | SUCCEEDED / SUCCESS | 0.3862556395484703 | 0.3862556395484703 | L2 valid |
| 6 | 2→1 | SUCCEEDED / SUCCESS | 2.181377112170955 | 2.181377112170955 | L2 valid |
| 7 | 2→3 | SUCCEEDED / SUCCESS | 2.155454660843655 | 2.155454660843655 | L2 valid |
| 8 | 3→1 | SUCCEEDED / SUCCESS | 0.4383957446634806 | 0.4383957446634806 | L2 valid |
| 9 | 3→2 | ABORTED / NO_VALID_PATH, code 208 | — | `null` | L2 baseline verified; no finite cost |

Reference status matrix, rows/columns 0–3 (null denotes an illegal relation):

```text
[[null, SUCCESS, SUCCESS, SUCCESS],
 [null, null,    SUCCESS, SUCCESS],
 [null, SUCCESS, null,    SUCCESS],
 [null, SUCCESS, NO_VALID_PATH, null]]
```

The cost matrix is in the result JSON. Its `(3,2)` value is `null`, not zero or infinity. Independent Reference Matrix ID: `234fc6b0770ce31f9515d08bdd1f93f488b4b5dd77aa1a8924fbec4eedd587f2`, SHA-256 of sorted canonical JSON containing Problem, Context, Batch, cost matrix and status matrix. This ID identifies the **independently audited candidate matrix**, not a production L3 certification.

## Acceptance matrix and actual budgets

| ID | Production entry / evidence / actual assertion | Status |
| --- | --- | --- |
| A1 | `read_c1_problem`, original index and two C1 directories: 28 hashes match, both strict reload and source fences pass | PASS |
| A2 | Original runner, adapter selection manifest, revalidation: original failure and later two selected Problems kept separate | PASS |
| A3 | Strict C1 relation tables: M=3 nine unique legal edges, M=6 36 | PASS |
| A4 | Runner monotonic clock, Exporter events and cleanup: clock meanings and 90 s bound established; precise start offset and default terminal text cause not established | PARTIAL / NOT_VERIFIED fields |
| B1 | `run_c2_1.sh`, baseline capture: owned fixed map, TF, Planner, Costmap, lifecycle ACTIVE | PASS |
| B2 | C2 Context and map comparison: zero Actions, readback and configuration identity; 1,723 Raw/controlled cell differences preserved | PASS |
| C1 | C3 batch manifest and nine requests: C1 relations and explicit endpoints match | PASS |
| C2 | C3 coordinator, batch ledger and per-attempt audits: exactly nine submissions, one per relation | PASS |
| C3 | Raw Action audits and execution proofs: eight SUCCESS, one code-208 NO_VALID_PATH, all terminal; individual execution durations absent | PARTIAL |
| D1 | `verify_first_m3_reference.py`: raw path independent recomputation, C1 cost parameters, bounds and negative mutation checks | PASS |
| D2 | Complete status and partial finite-cost matrices, identity and provenance; production L3 false | PARTIAL / controlled candidate |
| D3 | C2, prepare and C3 cleanup audits: owned map/planner processes exit, graph services gone | PASS |

Environment starts: **3** (C2, successful prepare, formal C3). Pre-Docker prepare path failure: **1**. Gazebo starts **0**; Explorer starts **0**; `NavigateToPose` submissions **0**; C2 planner Actions **0**; C3 planner Actions **9**; M=6 Actions **0**. No code in Ours, C1 source data or production C2/C3 admission was changed.

## Reproduction and retained evidence

- Original C1 evidence: `/home/robot/TAG_CH2_EXPERIMENT1_FIRST_BOOKSTORE_REAL_C1_PILOT_20261213/`.
- New external evidence: `/home/robot/TAG_CH2_EXPERIMENT1_FIRST_M3_C2C3_REFERENCE_20261213/`; C2 `c2_zero_action/run/`, prepare `c3_prepare/run/`, C3 `c3_formal/run/`, formal command log `c3_formal_execution.log`, independent audit `independent_m3_reference.json`.
- C2 production command: `bash scripts/c2/run_c2_1.sh <original M3 Problem directory> <external C2 evidence directory>`.
- C3 production entry: `python3 scripts/c3/c3_c3_full_m2_action.py --problem /input/c1_problem --output /evidence/c3_formal/run --probe <verified probe> --expected-probe-sha a7cce0c456fc295c030fa9b68aab546ebb14e4280c29987f1d750fd03fea112c --algorithm-repo <clean worktree> --algorithm-sha 4fbf3fad0a12c146d36a242011260c6f64fa612d --frontier-repo <deployed Explorer> --frontier-sha 11bf6c2a542d05c924d1902e1e72588f9932ece2 --deployment-image-id sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59 --passive-probe <verified passive probe> --expected-passive-probe-sha 1aaf9deeb41361214f0612787915d39807cf9af3db9ec2bd1ad02d4b3b2dcb56 --complete-preflight-required --execute-full-m2 --max-action-submissions 9 --batch-deadline-s 600` inside the recorded Jazzy image with the clean Algorithm worktree, read-only C1 input, deployed overlay and external writable evidence. Angle-bracket values refer to the mounted paths recorded in the external run.
- Independent audit: `python3 scripts/experiment1/verify_first_m3_reference.py --problem <original M3 Problem directory> --run <external C3 run directory> --output <external independent_m3_reference.json>`.
- Small machine-readable summary: `TAG_CH2_EXPERIMENT1_FIRST_M3_C2C3_REFERENCE_RESULT.json`. Original detailed path points and ROS logs remain outside Git.

The result JSON contains a nine-file external evidence index with actual byte counts and SHA-256 values. The retained original C1 and C3 raw files were readable for this local audit; their contents are not included in GitHub. Remote raw-content readback is therefore `NOT_VERIFIED` for this delivery. `CORE_READINESS_EVIDENCE_COMPLETE=PASS` for the controlled C2/C3 graph, lifecycle, map and Action gates; `FULL_DIAGNOSTIC_EVIDENCE_COMPLETE=PARTIAL` because individual Action durations were not recorded.

Delivery skill source and active copy both have SHA-256 `1f5869bfe21f08498673e081fb62416ffa93b826e05d0a3b28a773772c2007f2` at `/home/robot/.agents/skills/tag-ch2-delivery/SKILL.md` and this repository's `.agents/skills/tag-ch2-delivery/SKILL.md`, respectively; content matched and the source was fully read. `SKILL_RUNTIME_ACTIVATION=READ_IN_SESSION`. The production runtime files were already Git tracked at the execution SHA. The only new project-owned formal dependency is the independent verifier, staged with this report and JSON; image, C1 bytes and raw ROS evidence remain identified external dependencies.

The absence of recorded per-Action duration and the production `diagnostic_only`/non-L3 classification prevent formal reference certification in this task. A later authorized review may decide whether the controlled status matrix suffices for a fixed-Problem analysis. This run alone does not establish online map equivalence, Ours participation, risk or sensitivity validity, performance superiority, or statistical sample sufficiency.
