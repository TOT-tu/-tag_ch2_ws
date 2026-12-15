# TAG_CH2-FULL-PLANNER-COST-DA-DIRECTION-BOOKSTORE-V1 — Stage 1

Status: `IN_PROGRESS（开发中，尚未交付）`

This stage implements the new production strategy and closes the ROS build/runtime
P0 gate. It does not claim a real Bookstore exploration result.

## Version and scope

- Algorithm branch: `feature/ch2-full-plancost-da-direction-bookstore-v1`
- Algorithm base: `b57249d94b3aa1304d7d80aa4f1b6c930d833094`
- Explorer branch: `feature/ch2-full-plancost-da-direction-bookstore-v1`
- Explorer base: `11bf6c2a542d05c924d1902e1e72588f9932ece2`
- New online identity: `FULL_PLANCOST_DA_DIRECTION_V1`
- No Gazebo, Nav2 Action, Explorer Start, or new research episode was run in Stage 1.

## Implemented behavior

1. Added four explicit full-matrix policies: DP-only, DA, direction-only, and
   DA+direction. Legacy and Paper Layered policies remain separate.
2. The production cycle enumerates exactly `M^2` legal directed relations: robot
   to every frontier and every distinct frontier-to-frontier relation. It does
   not invoke risk or sensitivity to choose query order.
3. Full mode uses an internal dynamic query bound of `M^2`; the legacy `query_budget`
   value cannot silently cap a normal full-matrix decision.
4. Planner physical path length is carried separately as
   `PLANNER_PATH_LENGTH_METRES`; it is required for full-mode DA/direction
   evaluation and is not substituted by an estimate.
5. Trusted explicit unreachable results resolve an edge to `+inf`; ordinary
   failure, timeout, stale identity, missing physical length, or uncertain
   cleanup leaves the matrix partial and produces no dispatchable full-mode
   decision.
6. Existing exact-K DP remains the solver. DA and direction are applied only to
   the fixed-first exact-K cost band after a resolved matrix.
7. Recent request robot poses provide a map-frame motion heading when two valid
   displaced poses exist; otherwise the direction term is explicitly neutral.
8. Explorer registration accepts the four new identities and routes them through
   the TAG_CH2 selection callback without changing frontier detection or Nav2
   goal control.
9. Added a dedicated full-plancost ROS launch/config pair with `M=4`, `K=8`,
   `distance_weight=1`, `sensor_range_m=0`, `gain_exponent=0`, `tau=0.1`, and
   `orientation_weight=0.2`.

## Verification matrix

| Item | Status | Evidence |
|---|---|---|
| Host Debug core build | PASS | `build/host_full_plancost_v1` |
| Host core CTest | PASS | 18/18, assertions enabled |
| Full production decision-cycle test | PASS | 9 legal relations, 9 submissions, 9 resolved, physical lengths recorded |
| Frozen 26-Problem full replay | PASS | 26 Problems × 4 modes, 104 records, 3640 total `M²` relation replays |
| Frozen replay physical-distance provenance | PASS | `OFFLINE_C3_REFERENCE_PLANNER_PATH_LENGTH_METRES`; no Euclidean substitution |
| Frozen replay sensitivity count | PASS | zero for all four full-matrix modes |
| ROS Jazzy Debug build | PASS | isolated Docker build with current Explorer source; Algorithm and Explorer SHA identities explicitly injected |
| ROS core CTest | PASS | 18/18, assertions enabled |
| ROS adapter CTest | PARTIAL | 26/28; the two failures are historical C4 tests blocked by absent external fixture directory |
| Explorer CTest | PASS | 12/12 |
| Deterministic ROS chain | PASS | 1/1 after current install was sourced and identities were injected |
| Two-consecutive recovery chain | PASS | 1/1 |
| Six-consecutive recovery chain | PASS | 1/1 |
| Historical C4 fixture tests | NOT_RUN in final gate | external `/home/robot/TAG_CH2_C1_FIXED_PROBLEM_VERIFY_20261115` is absent; not a source/build failure |
| Real G0–G8 gates | NOT_RUN | reserved for Stage 2 |
| Real Bookstore S0 pilot | NOT_RUN | reserved for Stage 2 |

The ROS P0 test command required both:

```text
-DFRONTIER_EXPLORATION_SOURCE_REVISION_OVERRIDE=11bf6c2a542d05c924d1902e1e72588f9932ece2
-DTAG_CH2_EXPECTED_EXPLORER_SOURCE_REVISION=11bf6c2a542d05c924d1902e1e72588f9932ece2
source <isolated-workspace>/install/setup.bash
```

The final identity build additionally used:

```text
-DTAG_CH2_BUILD_SOURCE_REVISION_OVERRIDE=b57249d94b3aa1304d7d80aa4f1b6c930d833094
```

The explicit source step is part of the runtime dependency identity and is not
optional evidence.

## Remaining acceptance work

- Run the required offline frozen-Problem evaluation using Planner-path-length
  provenance, with no new Planner queries. Completed in
  `TAG_CH2_FULL_PLANCOST_DA_DIRECTION_BOOKSTORE_OFFLINE_20261216/`; the
  existing C3 reference matrix is reused read-only and is not a new live
  Planner qualification.
- Complete the runtime-guide G0–G8 gate, including persistent lifecycle readiness,
  actual UID/GID/evidence-directory checks, and source/binary identity checks.
- Run exactly one authorized Bookstore S0 pilot with the new strategy, then Stop
  and Cleanup completely.
- Produce the final report, JSON, decision/planner/currency/navigation/timeline
  evidence index, and final Algorithm/Explorer SHAs.

This report deliberately remains `IN_PROGRESS`; build success is not treated as
algorithm validity or real-robot evidence.

## Stage delivery evidence

- `RUNTIME_DEPENDENCY_GIT_COVERAGE=PARTIAL`: the current Algorithm and Explorer
  source identities are injected into the ROS Debug build and the P0 chain
  tests pass, but the authorized real Bookstore pilot has not yet run.
- `ACCEPTANCE_EVIDENCE_INTEGRITY=PASS` for this stage's host/ROS build and
  offline evidence; `FULL_DIAGNOSTIC_EVIDENCE_COMPLETE=PARTIAL` because the
  external historical C4 fixture directory is absent and G0–G8 are reserved
  for the next stage.
- The adapter CTest exclusions are not hidden: both failed tests report a
  missing path under `/home/robot/TAG_CH2_C1_FIXED_PROBLEM_VERIFY_20261115/`.
  They were not converted to PASS and are not caused by the new full-plancost
  code. The Explorer suite remains 12/12 PASS.
- No new scientific episode, live Planner query, or real navigation result was
  created by Stage 1.
