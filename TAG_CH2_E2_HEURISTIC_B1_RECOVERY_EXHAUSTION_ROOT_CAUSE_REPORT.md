# TAG_CH2-E2 Heuristic B1 Recovery Exhaustion Root-Cause Diagnosis

## 1. Final diagnosis status

**DIAGNOSIS_COMPLETED_PENDING_GPT_REVIEW**

The earliest directly evidenced cause is a sequence of hard Currency invalidations during the Heuristic decision path, caused by rolling map/costmap input changes after the decision freeze. The final stop was then deterministically caused by the Explorer's two-failure recovery bound. The evidence does not prove that Currency is intrinsically over-sensitive, and it does not persist the exact cancellation reason for each NavigateToPose goal; those points remain qualified below.

No source, Runner, Currency condition, recovery bound, preemption setting, or cleanup path was modified. No Bookstore, Gazebo, Action, or new episode was started in this diagnosis task.

## 2. Source and evidence identity

- Algorithm report/document HEAD at diagnosis start: `acc3a2f71b1b606816c6652f7490e8a7e01d7192`.
- Algorithm source used by the real run: `b23e2bb377f5574ac4cc849f8bb7830254e36744`.
- Explorer source used by the real run: `3f598f89939748bc0351e417650d4c86bccd659b`.
- Run ID and Episode ID: `20261207211423`.
- Evidence root: `/home/robot/TAG_CH2_E2_EPISODE_ID_TYPE_FIX_AND_HEURISTIC_B1_RECOVERY_EVIDENCE_V2/runs/20261207211423/`.
- Runtime mode: `HEURISTIC_DP_ONLINE`, Bookstore, `query_budget=0`, `max_candidates=12`, `planning_horizon=8`, `dp_budget=32`, `phase1_alpha=0.4`.
- Persistent lifecycle gate: PASS; stable readiness: PASS.
- All original files were left unchanged. The evidence tree contained 45 files at indexing time. A relative-path/size inventory and SHA-256 pass were generated during diagnosis; root-only `episode/runner_exit_diagnostics.jsonl` was hashed but not readable by the current user, so its contents are `NOT_VERIFIED`.

Selected original evidence hashes:

| File | SHA-256 |
|---|---|
| `episode/frontier_explorer.log` | `7c4b5229b6f596d1cadfb72515575e36e49be03f252600a03a3a5f2fe76e8e4d` |
| `episode/benchmark.log` | `5eff0f480ebf02c7b9efe08d1fe003ac753afd178173fdd64f5393062b3bf2d2` |
| `episode/decision_navigation_closure_summary.json` | `341b661415c9160e7845f9dcc1340a889965c413bb65f6d55de834879a492892` |
| `episode/decision_3_traces.json` | `ad1dbfe02ce12a0acc2942371db186d5d5a0eaba6ae84868286a0a141129d269` |
| `episode/decision_5_traces.json` | `8614d038622a8974cc94af209a4a715d84a3e4cac7ee6f288811164b11941ca8` |
| `episode/decision_6_traces.json` | `51f17c6ed5fd74259264e463cdd1e0450008774e0e75613552edda7e7f7bdef4` |
| `episode/oracle_cleanup_status.json` | `4e9891a858b74872786a429fb3544a075d0db41d4caeb32d717235f05b1c0d72` |
| `episode/persistent_lifecycle_gate_validation.json` | `22888fcb99440e8b3a0fbe22f6a9085907ff083a9e1aec22e067e4666f7b26a7` |
| `outer_capture/runner_stdout.log` | `d768183ae59e2088d6aefa7e9e0379d5c968a6ebbef4cce2d103fbdd6d989d54` |

The complete machine-readable event timeline is [TAG_CH2_E2_HEURISTIC_B1_EVENT_TIMELINE.csv](TAG_CH2_E2_HEURISTIC_B1_EVENT_TIMELINE.csv).

## 3. Time-base rules and evidence limits

The Explorer and benchmark logs use system wall epoch timestamps such as `1796649329.33`. Currency traces use steady-clock offsets from their own freeze, not absolute wall time. The Episode Boundary event also records ROS simulation time (`27.510 s`) independently. These clocks were not numerically merged without an explicit source timestamp; the CSV preserves the time basis.

Decision request/result ordering is directly observed in the Explorer log, while mapping a request line to a failed decision ID is derived from the ordered decision audits and closure summary. Currency change flags, geometry, content versions, and steady offsets are directly observed in the trace JSON. Recovery counts are derived from the current production state transitions because the runtime log does not print the counter.

## 4. Six-decision timeline

| Decision | Batch / opportunity | Attempt | Result | Currency evidence | Action effect |
|---|---:|---:|---|---|---|
| D1 | batch 1 / 1 | 1 observed | status 2, `QUERY_BUDGET_EXHAUSTED`, baseline DP cache hit | Initial freeze CURRENT; no changed flags | dispatch 1, goal `d9bcea3d...` |
| D2 | batch 2 / 1 | 2 observed | status 2, `QUERY_BUDGET_EXHAUSTED`, baseline DP cache hit | Initial freeze CURRENT; no changed flags | dispatch 2, goal `f833e622...` |
| D3 | batch 3 / 1 | 3 derived | status 3, `FINAL_OUTPUT_CURRENCY_CHECK:NONRECOVERABLE_CURRENCY_INVALIDATION` | 21.101 ms after freeze: STALE from `occupancy_changed` and `geometry_incompatible` | no dispatch; derived recovery count 1 |
| D4 | batch 4 / 1 | 4 observed | status 2, `QUERY_BUDGET_EXHAUSTED`, baseline DP cache hit | Initial freeze CURRENT; no changed flags | dispatch 3, goal `0f59164f...`; successful dispatch resets recovery count |
| D5 | batch 5 / 1 | 5 derived | status 3, `DECISION_CURRENCY_CHECK:NONRECOVERABLE_CURRENCY_INVALIDATION` | 22.390 ms after freeze: STALE from occupancy, raw cost, and geometry changes | no dispatch; derived recovery count 1 |
| D6 | batch 6 / 1 | 6 derived | status 4, `DECISION_CURRENCY_CHECK:INPUT_REFRESH_REQUIRED:RAW_COST_OR_GEOMETRY_CHANGED` | 18.752 ms after freeze: STALE from `raw_cost_changed` | no dispatch; derived recovery count 2; exhaustion follows |

All six audits report `submitted_queries=0`, `query_cleanup_confirmed=true`, and the same Explorer session. D1/D2/D4 selected `FALLBACK_SELECTED` goals because the zero-query Heuristic path reused the baseline DP result; that is not evidence of extra Planner queries.

## 5. Currency invalidation details

### D3: occupancy content and geometry change

- Frozen occupancy geometry: `213 x 257`, origin `(-1.69588, -1.31049)`.
- Current occupancy geometry: `226 x 257`, origin `(-2.08694, -1.31049)`.
- Occupancy content version: `19 -> 19` in the observed fence, while the geometry comparison changed.
- Raw cost: unchanged; epoch: `0 -> 0`; candidate receive count: `6 -> 6`; candidate identity, endpoint, source, and parameter flags: unchanged.
- The production admission therefore rejected the final result because the occupancy geometry was incompatible. The trace does not contain the underlying map cells, so it cannot prove whether the changed geometry represented meaningful local information or ordinary rolling-map growth.

### D5: occupancy, raw cost, and geometry change

- Frozen occupancy: `309 x 295`, origin `(-6.17456, -1.31049)`.
- Current occupancy: `312 x 298`, origin `(-6.32045, -1.31049)`.
- Frozen cost: `309 x 295`, origin `(-6.17456, -1.31049)`.
- Current cost: `311 x 298`, origin `(-6.28636, -1.31049)`.
- Occupancy content `28 -> 30`; raw cost content `30 -> 31`; epoch remained `0`; candidate receive count remained `10`; candidate and endpoint identity flags remained unchanged.
- This was a nonrecoverable Currency result in the active production decision path, not a query cleanup failure.

### D6: raw cost change only

- Occupancy geometry was exactly unchanged at `312 x 298`, origin `(-6.34182, -1.31049)`.
- Raw cost content version changed `32 -> 33`; cost geometry was reported equal; occupancy content remained `31`; epoch remained `0`; candidate receive count remained `12`.
- This was the only observed invalidation classified as input-refresh eligible by the decision cycle, producing `INPUT_REFRESH_REQUIRED:RAW_COST_OR_GEOMETRY_CHANGED`.

No decision showed `source_missing`, endpoint mismatch, candidate identity mismatch, planner configuration change, local parameter change, or epoch change. The evidence proves normal asynchronous input changes occurred during the frozen decision windows; it does not prove that the changes were semantically irrelevant.

## 6. Why the robot stopped and why all three goals were canceled

Nav2 logs explicitly report client-requested cancellation for all three goals, followed by controller cancellation and optimizer reset. They do not report an abort or action-server failure. The three goals and observed starts were:

| Dispatch | Goal UUID | Nav2 start → target | Cancellation / terminal |
|---:|---|---|---|
| 1 | `d9bcea3d3f66a28794a777a275321900` | approximately `(0.00,0.00) → (2.17,1.12)` | client cancel, terminal status 5 |
| 2 | `f833e622eeca6a1fdc2a798f2ae3b232` | approximately `(1.15,0.48) → (1.36,4.19)` | client cancel, terminal status 5 |
| 3 | `0f59164f87ba55bfef16d26aa8ba1648` | approximately `(1.80,2.69) → (-0.56,4.71)` | client cancel, terminal status 5 |

The robot therefore did move between goals; it did not stop because the first goal could not move. It stopped after the third client cancellation because D5 and D6 then exhausted the single navigation opportunity's recovery bound, leaving no new goal to dispatch.

The Explorer source has a TAG_CH2 trusted-terminal preemption path that requests `TAG_CH2_PREEMPTION_REQUIRES_TRUSTED_TERMINAL` before creating a replacement decision. The observed sequence—client cancel, trusted status 5, then a new decision request—matches that coupling. However, the cancel reason is logged at DEBUG (`callbacks.log_debug(reason)`), while the real run used INFO logs; the raw evidence does not contain the exact reason for each cancel. Therefore the three cancellations are classified as **Explorer-initiated and preemption-compatible, exact reason NOT_VERIFIED**. They must not be labeled definitively as Visible Gain Preemption.

## 7. Recovery counter, refreeze, and 200 ms timer

Two different budgets are involved:

1. The Explorer recovery bound is `max_attempts = 2` whenever `tag_ch2_baseline_fallback_enabled=true`. A trusted goal dispatch resets `tag_ch2_recovery_failure_count_` to zero.
2. The online Decision node sets `decision_config_.max_refreezes = 0U`. D5 and D6 consequently emit `MAX_REFREEZES_REACHED` in their refreeze trace; no same-cycle refreeze was attempted or acquired.

The derived counter sequence is:

```text
D1 dispatch -> counter 0
D2 dispatch -> counter 0
D3 invalid -> counter 1
D4 dispatch -> counter 0
D5 invalid -> counter 1
D6 input-refresh invalid -> counter 2
next try_send_next_goal() -> EXPLORATION_RECOVERY_EXHAUSTED
```

The 200 ms timer is only installed for the recoverable D6 result. D3 and D5 are `STATUS_NO_VALID_DECISION` with nonrecoverable Currency reasons and do not enter the timer path. For D6, `receiveTagCh2DecisionResult()` sets recovery waiting, increments the counter, cancels the decision, and creates a 200 ms wall timer. The timer callback clears recovery waiting and calls `try_send_next_goal()`. At that point the first scheduler gate checks the already-reached recovery bound and stops before creating a new Candidate Batch or Decision. Thus “200 ms recovery produced no valid decision” is not evidence that a new decision was tried and failed; the callback was gated by the bound.

The trace has no timer callback timestamp. D6 result to exhaustion is approximately `256.9 ms`, so the configured 200 ms delay is consistent with the observed interval, but the exact callback execution is `NOT_VERIFIED`.

## 8. Root-cause classification

| Question | Classification | Finding |
|---|---|---|
| Hard Currency invalidation caused the decision failures | ROOT_CAUSE_CONFIRMED | D3/D5/D6 traces contain the exact changed flags and terminal stages |
| Two-failure recovery bound caused final stop | ROOT_CAUSE_CONFIRMED | Source bound is 2 with baseline fallback enabled; D5/D6 are the consecutive failures after D4 reset |
| Currency is intrinsically too sensitive | HYPOTHESIS_SUPPORTED | Invalidations occur 18.752–22.390 ms after freeze and include rolling geometry growth, but raw map cells are absent |
| 200 ms is too short | NOT_VERIFIED | D6 was gated by the bound; no callback timestamp or post-wait decision exists |
| Recovery bound 2 alone is the upstream cause | CONTRIBUTING_FACTOR_CONFIRMED | It converts D5/D6 input churn into immediate stop, but does not create the Currency changes |
| Preemption caused the Currency invalidations | NOT_VERIFIED / POSSIBLE_CONTRIBUTOR | Cancellation timing and source path are compatible, but direct debug cancel reasons were not persisted |
| Input refresh failed to establish a stable new freeze | ROOT_CAUSE_CONFIRMED for D5/D6 in-cycle behavior | `max_refreezes=0U`; D5/D6 traces explicitly end with `MAX_REFREEZES_REACHED` |
| Algorithm/Explorer identity mismatch | EXCLUDED_BY_EVIDENCE | Runtime source identities match; all query counts are zero and cleanup is confirmed per decision |
| Nav2 readiness or action terminal uncertainty | EXCLUDED_BY_EVIDENCE | Persistent readiness passed; all three action terminals are status 5 |
| E1 cleanup missed because the outer container was stopped | CONTRIBUTING_FACTOR_CONFIRMED | E1 trap outputs are absent, outer runner final status is absent, and the container ended with exit 137 after external stop |

The best-supported causal chain is therefore:

```text
rolling map/costmap updates during frozen decision
  -> D3/D5/D6 Currency hard invalidation
  -> D5 then D6 consecutive recovery failures after D4 reset
  -> D6 200 ms callback re-enters scheduler
  -> recovery bound check stops before a new decision
  -> last NavigateToPose already canceled, so robot remains stopped
```

## 9. Screenshot alignment

The benchmark log confirms movement through the three goal start positions and repeated costmap resizing. The evidence does not include the user screenshot, odometry stream, a persisted ROS-time sample at the screenshot, RViz state, or a direct mapping from the screenshot's approximately `46.10 s` to an event. The visible green path and `idle` panel therefore cannot be tied conclusively to a specific dispatch or to the formal Explorer control state.

Status: **SCREENSHOT_RUNTIME_ALIGNMENT_NOT_VERIFIED**.

## 10. Why E1 did not produce complete Cleanup Summary

The production E1 script installs `trap cleanup EXIT INT TERM`; its cleanup function would create `process_cleanup_summary.txt`, send application STOP through the persistent control socket, and terminate recorded process identities. In this run:

- `oracle_cleanup_status.json` says `ORACLE_IDLE_CONFIRMED`.
- `process_cleanup_summary.txt` is absent.
- `cleanup_stop.log` is absent.
- `runtime_monitor.log` is empty and `runtime_stop_trigger.json` is absent.
- `outer_capture/runner_exit_status.json` is absent after the container-level stop.
- `episode/runner_exit_diagnostics.jsonl` exists but is mode `0600 root:root`, so its contents are inaccessible to this diagnostic user.
- The exact container was later stopped/removed and host residual scanning found no target processes.

The most supported explanation is that the E1 monitor did not self-terminate after `EXPLORATION_RECOVERY_EXHAUSTED`; the task-side container was then stopped externally. Docker stop terminated the outer capture process and eventually the container cgroup before the normal E1 EXIT/INT/TERM cleanup path completed. This explains why Oracle and host-level cleanup evidence exists while application Stop and E1 process cleanup evidence does not. The exact signal delivery sequence is **NOT_VERIFIED** because the root-only runner diagnostics cannot be read.

## 11. Minimal repair priorities (no repair applied)

### Priority 1 — make the failure chain observable and preserve the stop path

- Production location: `scripts/e1/monitor_e1_runtime.py` and the E1 control/monitor handoff; the stop reason is already emitted by Explorer, but the monitor did not produce a terminal `runtime_stop_trigger.json` in this run.
- Evidence: Explorer reached `EXPLORATION_RECOVERY_EXHAUSTED`, while `runtime_monitor.log`, application Stop, and cleanup summary were absent.
- Minimal scope: make a terminal Explorer stop reason a first-class monitor termination condition and ensure E1 performs its normal STOP/cleanup before the outer capture/container safety deadline.
- Risk: premature stop if a transient diagnostic line is mistaken for a terminal state.
- Tests: offline monitor terminal-state test, E1 trap/cleanup test, and a controlled no-Gazebo terminal-stop integration test.
- Fairness: does not change Heuristic/Ours selection or Currency semantics.
- New Bookstore run: required to verify real cleanup sequencing, but not authorized in this diagnosis task.

### Priority 2 — repair the production input-refresh/refreeze contract before changing retry count

- Production locations: `src/tag_ch2_ros_adapter/src/tag_ch2_online_decision_node.cpp` and `src/tag_ch2_path_refinement/src/tag_ch2_decision_cycle.cpp`.
- Evidence: D5/D6 refreeze traces end at `MAX_REFREEZES_REACHED`; runtime node explicitly sets `max_refreezes=0U`. D6 is marked input-refresh eligible but cannot acquire a refreeze in the same decision.
- Minimal scope: define and test one explicit policy for a raw-cost/geometry refresh—either a new formal batch/new decision handoff or a bounded in-cycle refreeze—without silently relaxing identity or geometry checks.
- Risk: accepting stale matrices, mixing candidate batches, or creating unfair extra computation if the contract is weakened.
- Tests: synthetic traces for D3/D5/D6 flag combinations, refreeze identity tests, and a production-node result-path test proving the selected policy reaches Explorer only with a valid new freeze.
- Fairness: must be applied symmetrically to Heuristic and Ours, with query-budget accounting unchanged.
- New Bookstore run: required after implementation.

### Priority 3 — preserve exact Explorer cancel cause in production evidence

- Production location: `frontier_explorer_core_dispatch.cpp`, `issue_active_goal_cancel()` and its event/audit path.
- Evidence: Nav2 records client-requested cancel, but the reason is emitted only through DEBUG and is absent from the run's INFO log.
- Minimal scope: persist the cancel reason, dispatch ID, and preemption flag in the existing runtime event/audit without changing cancellation policy.
- Risk: audit schema drift or false attribution if the reason is recorded before the cancel handshake is accepted.
- Tests: preemption-flow tests for accepted/rejected cancel and reason-to-dispatch association.
- Fairness: diagnostic-only; no strategy or threshold change.
- New Bookstore run: not needed for the logging unit tests; required for runtime confirmation.

Changing the recovery bound from 2 to 4 is **not** recommended as the first repair. The current evidence shows that the scheduler has no valid same-cycle refreeze and that the timer callback is immediately gated by the bound; increasing the number could merely prolong repeated invalidations without establishing a valid freeze.

## 12. Remaining unverified items

- Exact cancel reason for each NavigateToPose request.
- Exact timer callback timestamp and whether it completed normally.
- Underlying occupancy/costmap cell content and semantic significance of each update.
- Odometry trace and screenshot-to-runtime alignment.
- Exact E1 signal/exit sequence because the runner diagnostic is root-only unreadable.
- Application-level STOP and identity-by-identity E1 cleanup.

## 13. Delivery self-audit

- `RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS` for this report's production-source references and existing project entrypoints; no new runtime code or scripts were added.
- `ACCEPTANCE_EVIDENCE_INTEGRITY: PASS` for the diagnosis claims that are explicitly marked `OBSERVED`, `DERIVED_FROM_SOURCE`, `NOT_VERIFIED`, or `HYPOTHESIS_SUPPORTED`; no unobserved cancel reason, timer callback, or cleanup state is promoted to fact.
- `SKILL_SOURCE_PATH: /home/robot/.agents/skills/tag-ch2-delivery/SKILL.md`.
- `SKILL_SOURCE_SHA256: 1f5869bfe21f08498673e081fb62416ffa93b826e05d0a3b28a773772c2007f2`.
- `SKILL_ACTIVE_PATH: /home/robot/.agents/skills/tag-ch2-delivery/SKILL.md`.
- `SKILL_ACTIVE_SHA256: 1f5869bfe21f08498673e081fb62416ffa93b826e05d0a3b28a773772c2007f2`.
- `SKILL_POLICY_MARKER_FOUND: PASS`; `SKILL_CONTENT_MATCH: PASS`; `SKILL_RUNTIME_ACTIVATION: VERIFIED_BY_READ`.
