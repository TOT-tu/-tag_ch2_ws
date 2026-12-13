# TAG_CH2 Experiment 1 Bookstore M=6 reference capture

## Final status

`M6_CONTROLLED_REFERENCE_COMPLETE_PENDING_GPT_REVIEW`

The fixed M=6 Problem produced trustworthy terminal states for all 36 legal directed relations. There were 25 `SUCCESS` results and 11 `NO_VALID_PATH` results. There were no timeouts, unknown Action states, uncommitted relations, or cleanup failures. The 25 finite reference costs were independently recomputed from the saved raw paths and matched the production records. The 11 unavailable relations retain `null` cost; they are not converted to zero, infinity, or a fabricated finite value.

The production diagnostic remains `formal_reference_matrix=false`, `diagnostic_only=true`, and `l3_granted=false`. This report preserves those facts. The delivered matrix is an independently audited controlled reference candidate under this task contract; it is not an L3 certification and does not prove equivalence with the original online Explorer Costmap. `C1_SOURCE_MAP_ASSOCIATION=NOT_VERIFIED` remains unchanged.

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`

The explicit boundaries are the unverified C1 online map association, the noncomparable C1 Raw/C2 Costmap geometry, the production L3 rejection, and missing per-Action duration fields. The contract makes per-query timing optional when not reliably recorded; the Batch total is retained.

## Frozen identities and C1 input

| Item | Value |
|---|---|
| Algorithm source used by C2/C3 | `21ba2dbd02f52d4082ec96fb4160e219c791da39`, clean detached worktree |
| Explorer source | `11bf6c2a542d05c924d1902e1e72588f9932ece2`, `tag-ch2-dev`, clean |
| Episode / run | Bookstore Episode `85002` |
| M=6 Problem | `954080848dfea73aae1edd38b592535bed06ad1cee8f4c0d9be93f0de014982c` |
| Candidate / horizon | M=6, configured H=8, effective K=6 |
| C1 evidence root | `/home/robot/TAG_CH2_EXPERIMENT1_FIRST_BOOKSTORE_REAL_C1_PILOT_20261213/` |
| C1 evidence index | SHA-256 `8f892708cfa29871134c58596bfacab5c4cab7d9e2af2eb891cd542ae5101f67`; 28/28 indexed files readable and hash-matched |
| C1 loader | `read_c1_problem(..., check_hashes=True, require_report=True)`: PASS; source fence after load: PASS |

The strict loader confirmed the Problem ID, M=6 candidate pool, 36 relations, robot pose, map and Raw Costmap metadata, frozen endpoints, planner configuration, and source file hashes. The original C1 files were read-only during this task and remained unchanged. The original C1 source map association is retained as `NOT_VERIFIED`.

## C2 controlled environment

The existing `scripts/c2/run_c2_1.sh` entry was used once with the M=6 Problem. C2 result: `PASS`; Context ID `d013db1362f4a99be27a8f13b880ca6bb3ecde7c991d44c128c4d8630fe5d000`. C2 had zero `ComputePathToPose`, zero `NavigateToPose`, and zero clear calls. Planner and Global Costmap Persistent GetState gates were ACTIVE; fixed map, TF, Planner Action service, Costmap service and expected processes were unique. C2 cleanup returned `PASS` with no remaining map publisher and no remaining service servers.

Runtime identity: image `autonomous-exploration-benchmark:jazzy-harmonic`, image ID `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`, ROS Jazzy, isolated Docker `network none`, ROS domain 198, `ROS_LOCALHOST_ONLY=1`. `ACTUAL_RMW=NOT_VERIFIED` because no direct in-task RMW query was saved. The C3 source identity file records Algorithm clean and Explorer clean at the stated SHAs; planner configuration identity is `71fa7289f58fb08f48f66eeba2d52aab228a134458941b7a009070a93a84776e`, planner implementation identity is `e51d4539c35828cda9ed52fb280128a8cb23732bca0af6e671184e2115fc7bd5`.

C1 Raw Costmap and C2 controlled Costmap cannot be compared cell by cell. Both have width 203, height 178 and resolution `0.05000000074505806`; C1 Raw origin y is `-1.2817719789659356`, while C2 origin y is `-1.3054989931486634`. C1 Raw hash is `0cccaf9fd870aa6e9e185ce6ec651a6aadb82957cab13d1ac1ff2ffce0726292`; C2 controlled hash is `99c9680fc4292deba90a495484c2443e66d87dad7cea1e589bd9275f1ea33632`. The recorded comparison is `geometry_comparison=DIFFERENT`, `costmap_comparison_status=NOT_COMPARABLE_GEOMETRY`, `strict_map_association=NOT_VERIFIED`.

## C3 execution

The production `c3_c3_full_m2_action.py` entry was run once in `EXECUTE_FULL_M2` mode with `--max-action-submissions 36` and `--batch-deadline-s 1200`. The successful formal run used isolated ROS domain 198, the frozen M=6 Problem, explicit C1 start and goal endpoints, and the verified C3 probe SHA `a7cce0c456fc295c030fa9b68aab546ebb14e4280c29987f1d750fd03fea112c`. Passive graph probe SHA was `1aaf9deeb41361214f0612787915d39807cf9af3db9ec2bd1ad02d4b3b2dcb56`.

Batch ID: `5058f9af-ea00-480d-b4d6-a7939b27bfec`.

The Batch ledger contains 36 `QUERY_INTENT`, 36 `QUERY_SUBMISSION_OBSERVED`, 36 `ATTEMPT_COMMITTED`, one `BATCH_STOPPED`, and one `BATCH_COMPLETED` event. Total query wall time was `119.45992529000068 s`, below the 1200 s limit. Every Action was accepted, reached a confirmed terminal state, and had `cleanup=0`. The existing audit schema does not save a trustworthy per-Action start/end duration, so `query_duration_s=NOT_RECORDED` for every row; this does not block the M=6 contract.

| Query | Edge | Status / Action terminal | Reference length (m) | Reference cost | Path points |
|---:|:---:|:---|---:|---:|---:|
|1|0→1|SUCCESS / SUCCEEDED|4.023777388929480|4.023777388929480|159|
|2|0→2|SUCCESS / SUCCEEDED|5.649859885065351|5.649859885065351|223|
|3|0→3|SUCCESS / SUCCEEDED|5.999823254970474|5.999823254970474|236|
|4|0→4|SUCCESS / SUCCEEDED|6.561793154930613|6.561793154930613|253|
|5|0→5|NO_VALID_PATH / ABORTED|—|null|0|
|6|0→6|NO_VALID_PATH / ABORTED|—|null|0|
|7|1→2|SUCCESS / SUCCEEDED|2.997048303228423|2.997048303228423|118|
|8|1→3|SUCCESS / SUCCEEDED|8.770714143745526|8.770714143745526|347|
|9|1→4|SUCCESS / SUCCEEDED|9.293176026616766|9.293176026616766|362|
|10|1→5|NO_VALID_PATH / ABORTED|—|null|0|
|11|1→6|NO_VALID_PATH / ABORTED|—|null|0|
|12|2→1|SUCCESS / SUCCEEDED|3.060149438088792|3.060149438088792|120|
|13|2→3|SUCCESS / SUCCEEDED|10.035369650422060|10.035369650422060|397|
|14|2→4|SUCCESS / SUCCEEDED|10.544234027517103|10.544234027517103|412|
|15|2→5|NO_VALID_PATH / ABORTED|—|null|0|
|16|2→6|NO_VALID_PATH / ABORTED|—|null|0|
|17|3→1|SUCCESS / SUCCEEDED|8.660432144888299|8.660432144888299|344|
|18|3→2|SUCCESS / SUCCEEDED|9.947067705484768|9.947067705484768|396|
|19|3→4|SUCCESS / SUCCEEDED|1.952695270885913|1.952695270885913|68|
|20|3→5|SUCCESS / SUCCEEDED|5.931870125433427|5.931870125433427|235|
|21|3→6|SUCCESS / SUCCEEDED|12.966631664108665|12.966631664108665|516|
|22|4→1|NO_VALID_PATH / ABORTED|—|null|0|
|23|4→2|NO_VALID_PATH / ABORTED|—|null|0|
|24|4→3|NO_VALID_PATH / ABORTED|—|null|0|
|25|4→5|NO_VALID_PATH / ABORTED|—|null|0|
|26|4→6|NO_VALID_PATH / ABORTED|—|null|0|
|27|5→1|SUCCESS / SUCCEEDED|5.128190591354572|5.128190591354572|198|
|28|5→2|SUCCESS / SUCCEEDED|2.336855435839023|2.336855435839023|84|
|29|5→3|SUCCESS / SUCCEEDED|6.292972000038960|6.292972000038960|250|
|30|5→4|SUCCESS / SUCCEEDED|12.713578920032054|12.713578920032054|493|
|31|5→6|SUCCESS / SUCCEEDED|0.191486136880700|0.191486136880700|5|
|32|6→1|SUCCESS / SUCCEEDED|5.126851334913069|5.126851334913069|197|
|33|6→2|SUCCESS / SUCCEEDED|2.332839130564396|2.332839130564396|83|
|34|6→3|SUCCESS / SUCCEEDED|6.292937874506658|6.292937874506658|250|
|35|6→4|SUCCESS / SUCCEEDED|12.711306704040826|12.711306704040826|493|
|36|6→5|SUCCESS / SUCCEEDED|0.152786203065375|0.152786203065375|4|

For successful rows, the independent verifier reads the raw path, performs explicit binary64 left-to-right polyline accumulation, adds start and goal endpoint deviations, applies the frozen C1 unified cost parameters, and checks the Euclidean lower bound. All 25 rows matched. For `NO_VALID_PATH`, the verifier confirmed raw path empty, path point count zero, Action terminal `ABORTED`, Planner error code 208, and null reference cost. A mutated C1 request was rejected by the binding verifier as `DUPLICATE_OR_ILLEGAL_EDGE`.

## Matrices

Rows and columns are node IDs 0–6. `null` on a diagonal or in an illegal robot-return relation is structural; `null` on a legal relation means no finite path was obtained.

Status matrix:

```text
[[null, SUCCESS, SUCCESS, SUCCESS, SUCCESS, NO_VALID_PATH, NO_VALID_PATH],
 [null, null,    SUCCESS, SUCCESS, SUCCESS, NO_VALID_PATH, NO_VALID_PATH],
 [null, SUCCESS, null,    SUCCESS, SUCCESS, NO_VALID_PATH, NO_VALID_PATH],
 [null, SUCCESS, SUCCESS, null,    SUCCESS, SUCCESS,       SUCCESS],
 [null, NO_VALID_PATH, NO_VALID_PATH, NO_VALID_PATH, null, NO_VALID_PATH, NO_VALID_PATH],
 [null, SUCCESS, SUCCESS, SUCCESS, SUCCESS, null, SUCCESS],
 [null, SUCCESS, SUCCESS, SUCCESS, SUCCESS, SUCCESS, null]]
```

The complete machine-readable cost matrix, status matrix and matrix identity are in `TAG_CH2_EXPERIMENT1_BOOKSTORE_M6_REFERENCE_RESULT.json`. Independent matrix identity: `8c1524ada6a1bdfec59cf3b2521e1f66443fd033a9f048583d5f8ec10d8e9cf9`.

## Acceptance and budgets

| Requirement | Entry / actual assertion | Result |
|---|---|---|
| C1 strict M=6 input | Strict loader, source fence, 36 relation set, original hashes | PASS |
| C2 environment | `run_c2_1.sh`, Persistent lifecycle, unique graph, map roundtrip, parameter identity | PASS |
| C2 zero Action | Recorded `compute_path_submissions=0`, `navigate_submissions=0`, `clear_service_calls=0` | PASS |
| C3 plan | Production formal plan, 36 legal edges, unique requests and explicit starts | PASS |
| C3 Action budget | One Batch, 36 submissions, 36 confirmed terminals | PASS |
| C3 classifications | 25 SUCCESS, 11 code-208 NO_VALID_PATH, 0 timeout/unknown | PASS |
| Independent costs | Versioned verifier, 25/25 cost matches and lower-bound checks | PASS |
| Complete status matrix | 36/36 relations represented, no unqueried relation | PASS |
| Cleanup | C2 and C3 map/planner process and service cleanup | PASS |
| C1/C2 online map equivalence | Raw/C2 geometry differs; source association remains unverified | NOT_VERIFIED (boundary) |
| Production L3 | Actual diagnostic is `formal_reference_matrix=false`, `l3_granted=false` | NOT_GRANTED (preserved) |

Counts for this task: Gazebo 0; Explorer Start 0; NavigateToPose 0; C2 Planner Actions 0; C3 Planner Actions 36; M=3 Planner rechecks 0; M=6 formal Batch 1. The only non-Action recovery attempts were pre-Batch container/path/identity setup failures, all before any Action and all with cleanup evidence; the successful Batch was not retried.

## Evidence and delivery boundary

Detailed evidence remains outside Git at `/home/robot/TAG_CH2_EXPERIMENT1_BOOKSTORE_M6_REFERENCE_20261213/`. Key paths are `c2_zero_action/run/run_result.json`, `c2_zero_action/run/contexts/.../map_comparison.json`, `c3_prepare_final/run/run_result.json`, `c3_formal/run/run_result.json`, `c3_formal/run/c3_full_m2_query_diagnostic.json`, `c3_formal/run/exported_attempts/`, `c3_formal/run/evidence_export_manifest.json`, `c3_formal_execution_retry.log`, and `independent_m6_reference.json`. The original C1 root remains `/home/robot/TAG_CH2_EXPERIMENT1_FIRST_BOOKSTORE_REAL_C1_PILOT_20261213/`.

The repository contains the small report, result JSON, and generic independent verifier. The result JSON includes byte counts and SHA-256 values for nine key external evidence files. Large raw paths, per-attempt ROS audit files, Planner logs, and Docker evidence remain external. No Algorithm or Explorer behavior was changed; the verifier was generalized from M=3 to M^2 and re-ran successfully against the prior M=3 evidence as a regression.

This task does not authorize another Bookstore/Corridor episode, M=3/M=6 requery, batch Problem capture, or Experiment 2.
