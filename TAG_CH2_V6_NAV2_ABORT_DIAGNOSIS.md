# TAG_CH2 V6 Nav2 abort diagnosis

## Evidence scope

Read-only analysis of V5 run `86207` from:
`/home/robot/TAG_CH2_V5_BOOKSTORE_ROLLING_DECISION_REAL_PILOT_20261216/attempt_01`.
No replay was allowed to publish ROS messages or start Gazebo in V6.

## First failure timeline

The first TAG_CH2 navigation goal was dispatched with UUID
`fcfa2b4796e64c910f508af90c257d86` at approximately
`1797398821.672`. The Explorer log records `tag_ch2_refinement finished with
status 6` at `1797398824.792410599` and the terminal dispatch record at
`1797398824.856488430`.

The paired benchmark evidence records:

1. NavigateToPose starts at `1797398821.674`.
2. The controller receives the goal at `1797398821.696`.
3. The controller publishes accepted paths at `1797398822.736` and
   `1797398823.776`.
4. Costmap resizing occurs repeatedly while the goal is active.
5. At `1797398824.767751704`, the internal
   `compute_path_to_pose` action server times out waiting for acknowledgement.
6. At `1797398824.790587616`, `follow_path` result retrieval fails during
   halt; at `1797398824.790817650`, NavigateToPose aborts its handle.
7. At `1797398824.792176748`, the goal is reported failed; controller
   cancellation succeeds at `1797398824.816`.

## What is established

The first observed abort is a Nav2 internal planning-action acknowledgement
timeout during BT/controller handling, not a proven TAG_CH2 Currency rejection.
The TAG_CH2 decision had already been accepted and dispatched. The later
decision-2 structural invalidation at approximately `1797398825.497` is a
consequence/next-cycle event, not the first abort cause.

There is evidence of concurrent planning activity: TAG_CH2 submitted its own
ComputePathToPose queries while the NavigateToPose BT path was active. The
logs establish temporal overlap and the action timeout, but do not prove which
executor, callback, or server scheduling path caused the acknowledgement to be
missed. Costmap resizing is concurrent evidence, not a demonstrated root cause.

## Required V6 classification

`NAV2_ABORT_ROOT_CAUSE_UNRESOLVED`.

The evidence is sufficient to reject the earlier explanation “all failures are
Currency failure” and to require explicit separation of Algorithm planner
queries from BT-internal planning. It is not sufficient to select a navigation
parameter change. V6 therefore keeps the action lifecycle, terminal evidence,
cleanup and first-goal validity gates, and does not claim that the Nav2 abort is
fixed.

## Recovery consequence

The V5 run later reached recovery exhaustion after the first abort, a canceled
second goal, and subsequent structural invalidations. That does not establish
that the recovery counter itself was the root cause. V6 must report typed
`MAP_REBUILD_REQUIRED`, `PLANNER_TEMPORARY_FAILURE`, `PARTIAL_MATRIX_UNUSABLE`,
`SAFETY_BLOCKED`, and cleanup/identity failures separately.

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS` for the V5 evidence path: the raw
evidence directory is outside the repository and is referenced by absolute path
and run ID. It is intentionally not copied into Git in this source-only task.

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS` for the diagnosis: the conclusion is
limited to timestamps and observed terminal events; no unobserved Nav2 cause is
presented as fact.
