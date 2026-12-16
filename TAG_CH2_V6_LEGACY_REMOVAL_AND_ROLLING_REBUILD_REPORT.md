# TAG_CH2 V6 legacy removal and rolling rebuild report

## Delivery identity

This delivery is source-only. No Gazebo, Explorer Start, Nav2 Action, or new
research Episode was started. The original MRTSP Explorer path and all historical
reports/raw evidence remain recoverable.

| Repository | Branch | Code checkpoint | Archive ref |
| --- | --- | --- | --- |
| Algorithm | `feature/ch2-v6-clean-rolling-exploration` | `1510dcce97c371aebdbbd3573863a1b2b1c9f8fa` | `archive/tag-ch2-legacy-before-v6` → `c461698ca0126b4f6ec07de00902473b2d741361` |
| Explorer | `feature/ch2-v6-clean-rolling-exploration` | `812757efbc79af5e1ede90ccce2f382302d0fc47` | `archive/tag-ch2-legacy-before-v6` → `79c63e292b2ed5022b680c7233f7b2c705d1d4d4` |

All V6 branch SHAs were pushed and checked with `git ls-remote`. The five
pre-existing user-owned untracked audit documents were preserved and not added.

## What changed

`tag_ch2_full_plancost.*` is an independent C++17 core contract. It performs:

1. candidate/source validation and `K_eff=min(K,M)`;
2. exactly `M` robot-to-frontier plus `M(M-1)` frontier-to-frontier queries;
3. typed `PLANNED`, `TRUSTED_UNREACHABLE`, or `UNKNOWN` result qualification;
4. source/session/batch/frame/epoch/action-terminal/cleanup checks;
5. path-length matrix construction using metres, exact-K DP, and the existing
   DA/orientation selector with `FRONTIER_PROXY`, slack `0.10`, and orientation
   weight `0.20`;
6. typed `DECISION_SELECTED`, `MAP_REBUILD_REQUIRED`,
   `PLANNER_TEMPORARY_FAILURE`, `PARTIAL_MATRIX_UNUSABLE`, `NO_SAFE_TARGET`,
   and `SAFETY_BLOCKED` outcomes;
7. bounded geometry rebuild that discards the partial matrix, performs cleanup,
   obtains fresh input, and re-queries from the beginning.

The V6 production entry no longer delegates to `run_decision_cycle_impl`.
FULL_PLANCOST Planner submission uses the V6 structural validity branch and
does not promote content-updated results to `B3_CURRENT`. Explorer receives a
typed status field and handles map rebuild/safety block separately from legacy
reason strings. The old deterministic/two-consecutive/six-consecutive Currency
CTest targets were retired from the V6 gate; their source/history remains in
the archive.

### V6 production call graph

```text
Explorer candidate batch + robot pose
  -> tag_ch2_online_decision_node
  -> V6 FULL_PLANCOST entry
  -> tag_ch2_full_plancost::run_full_plancost
  -> PlannerActionExecutor / Nav2 ComputePathToPose
  -> C_ij = physical planner path length (metres)
  -> compute_first_target_competition (exact-K)
  -> evaluate_distance_orientation (DA / direction)
  -> typed result + frozen endpoint
  -> Explorer identity/endpoint/cleanup gate
  -> NavigateToPose
```

The production entry does not call `run_decision_cycle_impl`. The remaining
compatibility graph is still visible through the old `DecisionOracle` adapter
types and is intentionally listed as a residual rather than hidden.

### Geometry recovery state map

```text
NO_CHANGE ------------------------------> continue current M^2 query
CONTENT_UPDATED (same geometry/frame/epoch) -> rolling matrix estimate
GEOMETRY_REBUILD_REQUIRED --------------> cleanup -> fresh input -> discard matrix -> re-query
FRAME_OR_EPOCH_INVALID -----------------> MAP_REBUILD_REQUIRED / no old target reuse
SOURCE_INVALID -------------------------> MAP_REBUILD_REQUIRED / safety stop path
UNKNOWN planner result -----------------> PARTIAL_MATRIX_UNUSABLE
```

### Source and complexity inventory

The independent V6 core is 668 added lines in its first implementation
checkpoint and has one bounded runner plus one targeted test executable. The
legacy dispatcher remains in `tag_ch2_decision_cycle.cpp` for compatibility;
it is not counted as V6 algorithm complexity and is not called by the V6 entry.
The ROS production node remains a larger transport/diagnostic integration
surface; no claim is made that a large-code reduction has already been
completed.

### Deleted/retired files and targets

The V6 branch deletes the confirmed obsolete test sources:

- `src/tag_ch2_ros_adapter/test/test_tag_ch2_deterministic_ros_chain.cpp`;
- `src/tag_ch2_ros_adapter/test/check_currency_diagnostics_json.py`;
- `src/tag_ch2_ros_adapter/test/test_tag_ch2_real_refreeze.cpp`.

The corresponding deterministic Currency targets and old Refreeze/Currency
diagnostic CTest registrations were removed. No public Planner action executor,
cleanup, candidate contract, exact-K DP, DA/orientation, map ingestion, or
Explorer navigation safety module was deleted.

## Evidence and replay

The V5 raw evidence was read-only inspected at:
`/home/robot/TAG_CH2_V5_BOOKSTORE_ROLLING_DECISION_REAL_PILOT_20261216/attempt_01`.
The replay observations were:

| Decision | Submitted | Matrix status | Result |
| ---: | ---: | --- | --- |
| 1 | 4 | `FULL_MATRIX_RESOLVED` | selected |
| 2 | 11 | `PARTIAL_MATRIX` | structural failure |
| 3 | 16 | `FULL_MATRIX_RESOLVED` | selected |
| 4 | 0 | `PARTIAL_MATRIX` | action failure/recovery |
| 5 | 2 | `PARTIAL_MATRIX` | structural failure |
| 6 | 4 | `PARTIAL_MATRIX` | structural failure |

This V5 evidence was not rewritten and was not treated as V6 runtime proof.
The first Nav2 abort remains `NAV2_ABORT_ROOT_CAUSE_UNRESOLVED`; details are in
`TAG_CH2_V6_NAV2_ABORT_DIAGNOSIS.md`.

## Acceptance states

| State | Result | Boundary |
| --- | --- | --- |
| `LEGACY_REMOVAL_VERIFIED` | `PARTIAL` | V6 entrypoint and three obsolete Currency-chain gates were removed, but old compatibility/plumbing sources remain and are not claimed deleted. |
| `FULL_PLANCOST_INDEPENDENT` | `PASS_CORE_PARTIAL_RUNTIME` | The algorithm core and production entry are independent of `run_decision_cycle_impl`; adapter compatibility still exposes old diagnostic types. No real ROS claim. |
| `MAP_REBUILD_RECOVERY_VERIFIED` | `PASS_SYNTHETIC` | Geometry width change, cleanup, fresh input and full re-query are covered by `test_tag_ch2_full_plancost`; no real replay was allowed to mutate ROS. |
| `NAV2_ABORT_DIAGNOSED` | `PASS_UNRESOLVED_ROOT_CAUSE` | First abort timeline and action overlap are established; a causal Nav2 fix is not inferred. |
| `REGRESSION_PASS` | `PASS` | Final Jazzy Debug build passed 19/19 core and 20/20 adapter tests after retiring the obsolete Currency/refreeze targets; exact command/evidence is recorded in the JSON report. |

Because the first state is deliberately `PARTIAL` and no real runtime was
authorized, this report does not claim a completed V6 real-exploration rebuild.
The safe next engineering step is to finish deleting/migrating the remaining
legacy compatibility graph, run the full acceptance build against that reduced
graph, and then run a separately authorized pilot. The next real Bookstore run
is **not admitted by this delivery**.

## Delivery-skill compliance

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS` for the source/build delivery: both
repositories, branches, archive refs, and SHAs are recorded; runtime evidence
is explicitly not claimed.

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`: synthetic tests exercise production core
behavior and typed state transitions; no empty collection, source string, or
build-only check is presented as real ROS evidence.

Skill source: `/home/robot/.agents/skills/tag-ch2-delivery/SKILL.md`.
Skill SHA recorded before work:
`1f5869bfe21f08498673e081fb62416ffa93b826e05d0a3b28a773772c2007f2`.
