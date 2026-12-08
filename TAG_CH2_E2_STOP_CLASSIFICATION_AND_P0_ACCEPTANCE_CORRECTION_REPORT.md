# TAG_CH2-E2-STOP-CLASSIFICATION-AND-P0-ACCEPTANCE-CORRECTION

Status: `COMPLETE_PENDING_GPT_REVIEW`

## Scope and result

This P0 retained the existing Run ID, Candidate Session, Currency, recovery,
DP, risk, sensitivity, Planner, fallback, preemption, Nav2, and benchmark
contracts. It made only two production corrections:

1. Explorer now classifies the three production control-stop reasons
   (`Stopping exploration`, `Stopping exploration and preparing node shutdown`,
   and `Stopping exploration and shutting down the node`) as
   `USER_OR_CONTROL_STOP` using exact matches.
2. Analyzer retains both `primary_explorer_stop_event` and
   `latest_explorer_stop_event`. The first trusted non-normal stop remains the
   causal stop when Runner cleanup later appends a normal Stop. Candidate
   Session status is separately reported as `VERIFIED`, `UNVERIFIED`, or
   `NOT_APPLICABLE`; Run ID verification remains independent.

No real Bookstore, Gazebo, Explorer Start, NavigateToPose, ComputePathToPose,
or formal Episode was executed. Counts are all zero as required.

## Current source and build identity

| item | identity |
|---|---|
| Algorithm production SHA | `3848bcc2fccbc73bc3b8fc09aa2f0664d1f5ea2a` |
| Explorer production SHA | `ec26b870c93dc75aa5c8e33da1f51a1a8bfa81e5` |
| Build | isolated Docker `autonomous-exploration-benchmark:jazzy-harmonic`, CMake Debug |
| Explorer embedded revision | `ec26b870c93dc75aa5c8e33da1f51a1a8bfa81e5` |
| Algorithm build revision | `3848bcc2fccbc73bc3b8fc09aa2f0664d1f5ea2a` |
| NDEBUG | `NOT_DEFINED` in actual C++ flags (`-g -Wall -Wextra -Wpedantic`) |

## Regression evidence

- Explorer CTest: 11/11 PASS.
- Path refinement CTest: 16/16 PASS.
- ROS adapter CTest: 26/26 PASS with the historical fixture mounted read-only.
- Stop classification filtered production C++ test: 1/1 PASS.
- Python targeted groups: 38/38 PASS (Analyzer 20, Runner exit diagnostics
  18; the two C4 scripts are included in the same command and passed).
- Current-SHA Currency A/B: both deterministic ROS runs exited 0; A recorded
  4 Currency records, B serialized 0; canonical decision-semantic diff count 0.

The first full adapter attempt with the new build used intentionally short
revision overrides and was correctly rejected by the source-revision gate;
the final build used full SHAs. The first unmounted-fixture run also failed at
the expected external fixture path; the complete read-only-mounted rerun is
the accepted result.

## Raw Costmap feasibility decision

`MapSnapshotStore` retains immutable shared pointers to both frozen/current
validated Costmap records, including cell contents, versions, epoch, receive
time, and geometry. This is sufficient to design a paired snapshot observer,
but current P0 remains metadata-only. The next controlled Bookstore should use
Option B from `TAG_CH2_RAW_COSTMAP_PAIRED_SNAPSHOT_FEASIBILITY.md` if spatial
change evidence is required. No production payload collector was added here.

The existing 256 KiB per-record and 2 MiB episode values are declared bounds;
they are not byte-enforced at runtime. The current enforced bound is the
32-record diagnostic ring. This is explicitly `BYTE_LIMIT_NOT_RUNTIME_ENFORCED`.

## Acceptance gates

G1/G10/G11/G19/G20: PASS, source and identity contracts verified.
G2/G3/G4/G5/G6/G7/G8/G9/G12/G13/G14: PASS, production C++ and Analyzer tests.
G15/G16/G17/G18: PASS, current-SHA Debug cross-repo regression.
G21: PASS, grouped Python counts are reported above.
G22/G23: PASS, current-SHA A/B canonical comparison.
G24: PASS with accurate qualification: record ring enforced; byte limits
declared only (`BYTE_LIMIT_NOT_RUNTIME_ENFORCED`).
G25: PASS, paired Raw Costmap feasibility reviewed; implementation deferred.
G26: PASS, readiness updated to offline complete / real authorization pending.
G27: PASS, all real-run counts are zero.
G28: PASS, no Currency decision or recovery semantics changed.
G29/G30: PASS after this task's explicit delivery commit and remote SHA check;
no next-stage run was started.

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

The formal entrypoints exercised here are the tracked Analyzer, ROS adapter
and Explorer production/test sources, plus the tracked CMake/package metadata
and Python regression tests. The Explorer production correction is committed
in the Explorer repository; the Analyzer and report artifacts are committed
in this Algorithm repository. Docker/Jazzy, ROS/Nav2 libraries, the read-only
historical fixture, and the large raw build/runtime logs remain external
dependencies whose identities and paths are recorded above; no untracked
project-owned script was required for the accepted result.
