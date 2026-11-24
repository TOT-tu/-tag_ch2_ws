# TAG_CH2-C4-3-C1-CLOSEOUT-1 Report

## Status

`COMPLETE` for the authorized offline production-integration scope. No ROS node, bookstore environment, Planner Action, Explorer episode, formal reference batch, or new L3 qualification was executed.

## Production changes

- The generic C1 capture runner now uses `target_problem_obtained`, records the matched Problem, separates strict C1 validity from target M/configuration checks, and emits the four specified final statuses. Export processing follows `capture_events.jsonl` append-line order instead of directory-name sorting.
- `TAG_CH2_C4_3_PILOT_CAPTURE_CONFIGURATION_V2.json` freezes the verified image/source identity, benchmark/SLAM/Nav2 file digests, actual Explorer parameter-file digest and relevant values, capture limits, exporter currency parameters, unified cost, risk parameters, planner settings and M-dependent horizon rule. Its identity is `83106101bf27b87191dee86a2f753ed888a3e841874131780193b5aeca00b5c3`.
- The Pilot capture module now provides pre-start episode registration, injected real-runner invocation, actual Exporter event parsing, strong capture metadata, bidirectional slot/episode uniqueness, attempt retention, production selection and fsync plus no-replace publication.
- The formal reference entry validates the complete frozen manifest and exact selected slot/Problem before the existing `c3_c3_full_m2_action.py` entry may run. `c4_3_pilot_pipeline.py` implements the conditional formal Batch, independent cost, L3 and A/B risk chain used by dependency-injected offline acceptance.
- `assemble_multiple()` now places a strict C1 case with complete metadata but no reference source in the formal diagnostic registry with a `case_id`; it creates neither a pending registration nor `experiment_input.json`.
- Graph confirmation is locked at the first stable confirmation. Submission classifications are mutually exclusive. Runner invocations are counted immediately at the runner call site. The production PREPARE helper prevents Coordinator execution when any required gate fails.

## Test acceptance

All mandatory tests correspond to the current source:

| Test | Result | Principal evidence |
|---|---|---|
| CL-T1 | PASS | M=2/3/4 status, no-match, Stop failure, non-target strict C1 |
| CL-T2 | PASS | historical real C1 plus actual Exporter JSONL shape through immutable freeze |
| CL-T3 | PASS | full production orchestration call trace and rejection branches |
| CL-T4 | PASS | actual `assemble_multiple()` no-reference branch |
| CL-T5 | PASS | historical Graph, unique classification, real invocation counter seam, PREPARE gates |
| CL-T6 | PASS | shell/import checks and actual no-ROS Docker create/start/exit/remove lifecycle |

The affected legacy preparation test and the full synthetic C3 coordinator regression also pass. Machine results are in `TAG_CH2_C4_3_C1_CLOSEOUT_1_TEST_RESULT.json`; small supporting evidence is in `TAG_CH2_C4_3_C1_CLOSEOUT_1_ARTIFACTS/`.

## Boundaries and open issues

`TAG_CH2_OPEN_ISSUES.md` now contains one current state per C4-3 issue ID. Production code and offline tests are complete, but actual nine-slot capture, effective online parameter verification, real new-case reference/risk qualification and production container cleanup remain `NEEDS_ONLINE_VALIDATION`. `A-OPEN-3` remains `OPEN`. `SOURCE_MAP_ASSOCIATION` remains `NOT_VERIFIED`.

## Git coverage

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`. The formal entry, capture/selection/assembly modules, C3 gate/counting changes, V2 configuration, tests, plan, ledger, report and machine evidence are included in the authorized repository change set. Historical real evidence and Docker/ROS system dependencies remain outside Git and are identified by paths and content/image identities; no production flow depends on an untracked project-owned script.

The final commit SHA and push verification are recorded in the delivery response because the commit does not exist while this report is authored.
