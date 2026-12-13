# TAG_CH2-S1 Full Exploration Staged C1 First Pilot

**Status: `INCOMPLETE / PARTIAL_S1_FIRST_PILOT`**

This delivery records the implementation, offline acceptance, and the two-scene
real pilot evidence. It does not claim a complete exploration or a valid
Early/Middle/Late cohort.

## Scope and identity

- Algorithm HEAD at runtime: `9e101094e405f89a23ebc164195d2763128fd054`
- Explorer HEAD: `11bf6c2a542d05c924d1902e1e72588f9932ece2`
- Image: `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`
- Actual RMW: `rmw_fastrtps_cpp`
- Corrected S1 configuration ID: `e09e2121aecbed7f8c3e37ac0d7629e0530b076717b0692da5adcf6317542bb5`
- Raw evidence root: `/home/robot/TAG_CH2_S1_FULL_EXPLORATION_BOOKSTORE_20261213`

The current S1 capture entrypoint explicitly binds the common Explorer capture
to `original_mrtsp` and M=12 before the live parameter gate. This correction was
made after the only Corridor Start and therefore was not used to claim a second
formal Start.

## Offline acceptance

`python3 -m unittest discover -s scripts/experiment1 -p 'test_*.py' -v`: **50/50 PASS**.

`python3 scripts/c3/run_c4_1_c1_real_capture.py --self-test`: **PASS**.

`bash -n scripts/experiment1/s1_benchmark_launch.sh` and `git diff --check`:
**PASS**. The fresh Jazzy Debug build and C++ target tests were completed before
the final Python-only entrypoint correction; the C++ sources were unchanged by
that correction. The persistent runtime build was `BUILD_TESTING=OFF`, so a
late `ctest` there correctly reported **no tests found** and is not counted as
a CTest PASS.

## Real pilot result

### Bookstore S1

Two environment attempts were used and neither sent Explorer Start.

1. `attempt_01`, run `91001`: launcher `set -e` returned from a cleanup helper
   with status 1. `gazebo_starts=1`, `explorer_starts=0`, `NavigateToPose=0`.
2. `attempt_02`, run `91002`: readiness passed, but the live parameter gate
   rejected `dp_solver_candidate_limit=15` versus frozen M=12. No Explorer
   control Start, no Action, no candidate event.

Evidence: `attempt_01/runtime/readiness_failure_diagnosis.json`,
`attempt_02/runtime/effective_capture_configuration_validation.json`, and
`attempt_02/runtime/real_execution_summary.json` under the raw evidence root.

Bookstore status: **not accepted**.

### Corridor S1

The first two process-only retries failed before an environment attempt:
missing `c4_3_configuration`, then missing sourced `frontier_exploration_ros2.msg`.
They created no Gazebo and no Explorer process. The third identity, run `92003`,
passed readiness, parameter readback, exporter subscription, and Start.

The Explorer emitted one candidate batch and the exporter froze one C1 bundle:

- event count: 1 unique batch (`session_id` + `batch_id` deduplication);
- C1 candidate count: 2, effective horizon: 2;
- strict structural validation report: `PASS`;
- `source_map_association`: `NOT_VERIFIED`;
- ComputePathToPose submissions: 0;
- C2/C3 formal queries: 0;
- NavigateToPose submissions: 0.

The Explorer then remained at `TAG_CH2 decision requested; original MRTSP dispatch
is suspended`, waiting for a `TagCh2DecisionResult`. The S1 C1 exporter is an
observer/freeze component and does not provide a decision result. The run was
therefore stopped and cleaned up without claiming `FRONTIER_EXHAUSTED`,
`RETURN_SUCCEEDED`, or a valid full exploration. No second formal Start was
attempted.

Evidence: `corridor_attempt_01/runtime/explorer.log`,
`corridor_attempt_01/runtime/pre_start_gate.json`,
`corridor_attempt_01/c1_export/capture_summary.json`, and the `problem_*`
directory under the raw evidence root.

## Acceptance classification

| Layer | Result | Reason |
| --- | --- | --- |
| S1 staged-capture implementation | `PASS` | Bounded event/pool/selection implementation and 50 offline tests pass. |
| Bookstore real full exploration | `FAIL` | Both allowed environment attempts failed before Start. |
| Corridor real full exploration | `FAIL` | Start was delivered, but no natural frontier exhaustion or return was observed. |
| Staged C1 capture | `INCOMPLETE` | One event/C1 exists, but no complete sequence supports stage qualification. |
| C2/C3 compatibility preflight | `NOT_GRANTED` | No formal queries were submitted; source-map association was not verified. |

`DECISION_OUTPUT_AVAILABLE` and `DECISION_QUALITY_VERIFIED` are not claimed.
`OURS_METHOD_PARTICIPATION` is `NOT_TESTED`; this was a common-Explorer capture,
not a method-performance experiment.

## Evidence integrity

- `RUNTIME_DEPENDENCY_GIT_COVERAGE`: `PASS` for tracked production entrypoints,
  deployment probe, image, RMW, and binary hashes used by the pilot.
- `ACCEPTANCE_EVIDENCE_INTEGRITY`: `PARTIAL`; all raw evidence is retained and
  the failure is reproducible from logs, but the complete-exploration and
  staged-cohort requirements are not met.
- `CORE_READINESS_EVIDENCE_COMPLETE`: `PASS` for the one Corridor Start and
  `PASS`/`FAIL` diagnostics for the two Bookstore pre-Start attempts.
- `FULL_DIAGNOSTIC_EVIDENCE_COMPLETE`: `PARTIAL`; the killed Corridor wait did
  not produce the Runner's normal final summary, so the raw logs and exporter
  summary are retained and the stop/cleanup classification remains explicit.
- No raw maps, costmaps, ROS logs, or binary bundles are copied into Git.

Skill self-check: `SKILL_SOURCE_PATH=/home/robot/.agents/skills/tag-ch2-delivery/SKILL.md`;
`SKILL_SOURCE_SHA256=1f5869bfe21f08498673e081fb62416ffa93b826e05d0a3b28a773772c2007f2`;
`SKILL_ACTIVE_PATH` is the same path and `SKILL_CONTENT_MATCH=PASS`;
`SKILL_POLICY_MARKER_FOUND=PASS`; the active copy was reread for this delivery.
`SKILL_RUNTIME_ACTIVATION=UNVERIFIED` beyond this explicit reread.

No next Bookstore/Corridor run, C2/C3 query, or Experiment 2 evaluation was
started after the formal Start failure.
