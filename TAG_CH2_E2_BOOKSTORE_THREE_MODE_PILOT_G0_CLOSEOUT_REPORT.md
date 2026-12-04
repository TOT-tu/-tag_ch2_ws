# TAG_CH2-E2-BOOKSTORE-THREE-MODE-PILOT-G0-CLOSEOUT

## Status

`PILOT_G0_CLOSEOUT_PARTIAL_WITH_EVIDENCE`

This closeout corrects evidence attribution. It does not authorize a Bookstore run. Benchmark/Gazebo/SLAM/Nav2/Explorer Start/ComputePathToPose/NavigateToPose/formal episode counts are all zero.

## Corrections

1. `EVIDENCE_PERMISSION_PROVENANCE` is independently based on the prior controlled root-container/host-reader test, manifest SHA equality and remote readback. It is no longer derived from RMW fingerprint success. The evidence is controlled-container only; `REAL_BOOKSTORE_PERMISSION_BEHAVIOR=NOT_YET_OBSERVED`.
2. `COMPLETION_CLASSIFICATION` calls production `analyze_e1_runtime.analyze()` on a complete event fixture and a terminal-UUID/status failure fixture. Source-token inspection is not used as PASS evidence.
3. `ZERO_QUERY_DP_SEMANTICS` executes the current C++ `test_tag_ch2_decision_cycle`. Added assertions verify Bq=0, zero planner submissions, zero cost updates, a final DP attempt, a legal fallback-selected result, and a reason different from explicit `BASELINE_FALLBACK_SELECTED`. The explicit fallback test remains separate.
4. `EPISODE_METRIC_CALCULATION` executes production `episode_interval_metrics()` for the required 10/110/135 s and 1/25/31 m sample. `EPISODE_METRIC_PROVENANCE` remains `NOT_VERIFIED`: `collect_episode_metrics.py` records `/clock` and `/odom` samples but does not bind Start, natural frontier exhaustion and return UUID terminal events to the same episode boundary record. No metric is fabricated.

## Acceptance matrix

| Requirement | Status | Evidence |
|---|---|---|
| CONFIGURATION_VALID | PASS | production `validate_config`, closeout result |
| ZERO_QUERY_DP_SEMANTICS | PASS | current Debug `test_tag_ch2_decision_cycle` |
| ORIGINAL_MODE_SEMANTICS | PASS | production entry path and `--skip-tag-ch2` check |
| TWO_STAGE_MODE_CONFIGURATION | PASS | production config validator |
| EVIDENCE_PERMISSION_PROVENANCE | PASS (controlled) | prior permission evidence and remote readback |
| RUNTIME_FINGERPRINT_GATE | PASS | controlled production failure exits 78; child absent |
| COMPLETION_CLASSIFICATION | PASS (synthetic production) | `analyze()` positive and terminal failure fixtures |
| EPISODE_METRIC_PROVENANCE | NOT_VERIFIED | no event-to-sample production binding |
| FAIRNESS_CONFIGURATION | PASS | complete common YAML parameter matrix |
| RUN_IDENTITY_CONSISTENCY | PASS | execution plan uses identical run/episode IDs |
| DEPLOYMENT_PREFLIGHT | PASS | production manifest generator/validator tests |
| G0_EVIDENCE_REMOTE_READBACK | PASS | evidence repo `8db756b24f65e91b7b6938b543737259fae6c5c0`; local/remote SHA readback recorded |

Because Episode metric provenance remains `NOT_VERIFIED`, the offline gate is `PARTIAL`, not `PASS` and not `COMPLETE`.

## Test classification and commands

`SYNTHETIC_PRODUCTION_TEST`: `python3 scripts/e2/test_three_mode_pilot_contract.py --zero-query-test-binary <Debug>/test_tag_ch2_decision_cycle --output <result>`; `python3 scripts/e1/test_analyze_e1_runtime.py`; current C++ decision-cycle test.

`CONTROLLED_CONTAINER_TEST`: prior `pilot_prestart_evidence_permission_fix_20261204/`, referenced without modification.

`STATIC_CONFIGURATION_CHECK`: YAML fairness matrix, entry chain, target-coverage stop disabled and run-ID mapping.

`NOT_VERIFIED`: real Bookstore permission behavior, complete online event/metric provenance and real ROS episode.

The affected Python and shell regression suites, runtime guards, `py_compile`, `bash -n` and `git diff --check` passed. A Debug core build and current `test_tag_ch2_decision_cycle`/`test_tag_ch2_offline_evaluator` were run in an isolated temporary build directory.

## Identity and next blocker

The tested C++ source included the new zero-query assertions. Final documentation HEAD is separate from the tested source identity. Explorer runtime remains `7cbfeb61e448bb085af2dd8f31dc418bbe0f28e1`; Explorer source is unchanged. The two pre-existing untracked E1 files remain untouched.

Before real Pilot authorization, add a production event-boundary record (or explicitly bounded, auditable event-to-sample association) carrying the same episode ID, trusted simulation times and one consistent odometry accumulator for Start, natural no-frontier and return-success. Then rerun closeout and perform evidence-repo remote readback.
