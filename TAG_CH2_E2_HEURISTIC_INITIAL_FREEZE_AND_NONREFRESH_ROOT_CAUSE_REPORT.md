# TAG_CH2-E2 Heuristic Initial Freeze / Non-refresh Root Cause Report

Status: PARTIAL / ROOT_CAUSE_NOT_FULLY_VERIFIED

Scope: offline evidence analysis, deterministic ROS validation, narrow reason-token mapping, Runner regex/test fix. Real Bookstore/Gazebo/Explorer Start/Nav2 Action were NOT RUN in this task.

## Evidence and versions

The immutable index is TAG_CH2_E2_HEURISTIC_INITIAL_FREEZE_AND_NONREFRESH_EVIDENCE_INDEX.csv. It contains 60 readable files for run 20261208000201 and 45 readable files for run 20261207211423, with relative path, size, SHA256, producer classification and timestamp.

- Current run: Algorithm runtime 976fca0a36a6dc6cd9690be37d7413c8bc7ac750; Explorer runtime d64f6aa5ca7367c389d67b7187360ec72375b604.
- Historical run: 20261207211423, prior version/rules; it is comparison evidence only.
- Original evidence was read-only and not modified.

## Direct stop conclusion

All three NavigateToPose goals reached terminal status 5 (CANCELED). The evidence does not establish Visible-Gain preemption, blocked-goal termination, near-goal completion, or Nav2 self-termination. The records support Explorer-originated decision cancellation/stop behavior, but the complete per-goal cancel request record is absent, so exact cancel reason is NOT_VERIFIED.

Direct execution stop: Explorer canceled active NavigateToPose goals. Subsequent session stop: Explorer emitted EXPLORATION_RECOVERY_EXHAUSTED:NONREFRESH_FAILURE_LIMIT. SUCCEEDED, natural frontier exhaustion, return-to-start, and Nav2 failure are not supported by the evidence.

Current dispatch mapping was Decision 1 -> dispatch 1, Decision 2 -> dispatch 2, Decision 4 -> dispatch 3. Goal UUIDs were unique and matched terminal records. Goal coordinates and odometry displacement are NOT_VERIFIED; no geometric conclusion is made.

## Decision reconstruction

The audit JSON contains identity, status, reason, cleanup and query fields. It does not contain the final ROS typed recoverable_raw_cost_change field; that field is NOT_VERIFIED rather than inferred from reason text.

Current run 20261208000201:

| Decision | Batch | Status | Reason/stage | submitted_q | cleanup | fallback | dispatch |
|---|---:|---:|---|---:|---|---|---|
| D1 | 1 | 2 | QUERY_BUDGET_EXHAUSTED / QUERY_SELECTION | 0 | true | false | no |
| D2 | 2 | 2 | QUERY_BUDGET_EXHAUSTED / QUERY_SELECTION | 0 | true | false | no |
| D3 | 3 | 3 | HARD_INVALIDATION / INITIAL_FREEZE_ACQUIRE / NONRECOVERABLE_CURRENCY_INVALIDATION | 0 | true | false | no |
| D4 | 4 | 2 | QUERY_BUDGET_EXHAUSTED / QUERY_SELECTION | 0 | true | false | yes, dispatch 3 |
| D5 | 5 | 3 | HARD_INVALIDATION / INITIAL_FREEZE_ACQUIRE / NONRECOVERABLE_CURRENCY_INVALIDATION | 0 | true | false | no |
| D6 | 6 | 3 | HARD_INVALIDATION / INITIAL_FREEZE_ACQUIRE / RECOVERABLE_RAW_COST_CHANGE | 0 | true | false | no |

D3/D5 diagnostics: STALE, raw cost changed, geometry incompatible; occupancy, candidate, epoch, endpoints, parameters, planner, source and fence flags false. The frozen/current costmap size/origin changed while frame, resolution and yaw remained compatible. D3/D5 were blocked by geometry incompatibility.

D6 diagnostics: STALE, raw cost changed, geometry compatible, all identity/fence/source flags false. It is the recoverable raw-cost case internally.

Historical run 20261207211423: D3 stopped at FINAL_OUTPUT_CURRENCY_CHECK; D5 stopped at DECISION_CURRENCY_CHECK with NONRECOVERABLE and MAX_REFREEZES_REACHED; D6 stopped at DECISION_CURRENCY_CHECK with INPUT_REFRESH_REQUIRED and MAX_REFREEZES_REACHED. Stages and refreeze rules differ, so this is not an exact replay.

## D6 root cause

The production chain is:

1. Algorithm/oracle creates raw reason RECOVERABLE_RAW_COST_CHANGE.
2. finalize_completed_request() publishes reason as stop:stage:raw-reason.
3. The typed ROS field is assigned from the raw result reason.
4. Explorer requires the typed field and a valid reason classification before entering Input Refresh.
5. The old classifiers required the token at the beginning of the reason. HARD_INVALIDATION:INITIAL_FREEZE_ACQUIRE:RECOVERABLE_RAW_COST_CHANGE therefore failed classification and was counted as non-refresh.
6. After D4 successful dispatch reset the counters, D5 and D6 became the two non-refresh failures and triggered the unchanged limit of 2.

The fix recognizes only exact tokens bounded by start/colon/parenthesis/space and end/colon/parenthesis/space. It retains the typed field, identity, cleanup and status gates. It does not change Currency, DP, unified cost, risk, Preemption, retry, timer or navigation parameters. The real episode did not persist the final typed ROS field, so the historical message value remains NOT_VERIFIED. The source-level mapping defect is confirmed by the stage-qualified reason shape, and the deterministic ROS chain verifies production Result -> Explorer subscription -> refresh re-entry -> new Decision -> Fake NavigateToPose dispatch for the typed refresh path.

## Counter reconstruction

D4 accepted dispatch is observed. The source clears both counters after successful dispatch. Derived current-run timeline:

| Event | Input-refresh count | Non-refresh count | Evidence |
|---|---:|---:|---|
| D1/D2 terminal failures | 0 | 0 | DERIVED_FROM_SOURCE |
| D3 failure | 0 | 1 | DERIVED_FROM_SOURCE |
| D4 successful dispatch | 0 | 0 | OBSERVED dispatch plus source reset |
| D5 failure | 0 | 1 | DERIVED_FROM_SOURCE |
| D6 failure | 0 | 2 | DERIVED_FROM_SOURCE |
| Stop | 0 | 2 | DERIVED_FROM_SOURCE |

H1, D4 did not clear: EXCLUDED. H2, D5/D6 each incremented: CONFIRMED as consequence of the classifier defect. H3, duplicate Result: NOT OBSERVED. H4, hidden additional increment: NOT OBSERVED in saved logs.

## Freeze strictness

This task does not enable local-region Currency. D3/D5 prove that map boundary/geometry changes can invalidate a frozen bundle when geometry is incompatible. D6 proves a raw-cost-only change with compatible geometry. The evidence proves full-input change and qualification results, but not that distant changes were irrelevant to the decision matrix. A candidate-relevant-region Currency design is DESIGN_DECISION_REQUIRED, with safety requirements for endpoints, relevant corridors, candidate identity, source/fence identity and Heuristic/Ours fairness.

Initial preparation timeout remains 5 seconds and max_refreezes remains 0. No waiting or retry parameter changed.

## Runner and test result

analyze_e1_runtime.py now recognizes the production parenthesized marker, legacy unparenthesized marker, and excludes negative prefixes. The actual monitor_e1_runtime.py path is exercised by tests. Historical E1 cleanup behavior was not rerun because no real runtime was authorized.

R1-R8 and R10: PASS. R9: PASS for the existing offline controlled cleanup/exit tests (27/27); no real E1 runtime was started. T12: NOT_RUN by task boundary. T1-T5: PASS at production oracle/unit scope as SYNTHETIC_ANALOGUE. T6-T7: PASS at source-backed deterministic scope. T8-T9: NOT_IMPLEMENTED as dedicated duplicate/old ROS-result replay cases. T10-T11: PASS.

Jazzy Debug isolated build: 3 packages built successfully with Explorer revision override and Algorithm expected revision. test_tag_ch2_decision_cycle PASS; targeted adapter tests 5/5 PASS; Python E1 tests 11/11 PASS; deterministic ROS chain PASS. The first direct ctest without sourcing the install overlay failed with a type-support lookup error; the corrected sourced-overlay run passed. Two unrelated historical C4 external-evidence tests failed because their old evidence path is absent and were not acceptance evidence. Debug build was used and no NDEBUG flag was introduced.

## Final decision

RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS for the submitted Algorithm code, Runner code, tests and small reports; Docker/ROS system dependencies remain external and are identified by TAG_CH2_BUILD_ENV.md. ACCEPTANCE_EVIDENCE_INTEGRITY: FAIL for full-task completion because T8/T9 are not implemented and the historical final ROS typed field is not persisted. SKILL_SOURCE_PATH: /home/robot/.agents/skills/tag-ch2-delivery/SKILL.md; SKILL_SOURCE_SHA256: 1f5869bfe21f08498673e081fb62416ffa93b826e05d0a3b28a773772c2007f2.

## Required conclusions

1. The three goals were Explorer-canceled; exact per-goal cancel subreason is NOT_VERIFIED, and no Nav2 self-failure is evidenced.
2. Both episodes show the same three-goal CANCELED pattern, with different Algorithm stages and recovery rules.
3. D3 failed because raw cost changed and geometry was incompatible; the other identity/fence fields were unchanged.
4. D5 failed for the same geometry-incompatible initial-freeze condition.
5. D6 internal reason was RECOVERABLE_RAW_COST_CHANGE; the final historical ROS typed flag is NOT_VERIFIED because it was not persisted.
6. D6 was misclassified by the old stage-qualified reason prefix mapping when the typed refresh result reached Explorer.
7. D4 did clear counters after the observed successful dispatch, by the production reset path.
8. D5 and D6 each entered the old non-refresh branch, producing count 2 after D4 reset.
9. No duplicate Result was observed; a dedicated replay test is still missing.
10. No unnecessary 5-second repeat wait was proven; D3/D5/D6 had immediate initial-freeze diagnostics and no second valid bundle.
11. There is evidence of full-map/geometry sensitivity, but not enough evidence to prove distant changes were decision-irrelevant.
12. Preemption is not supported by the saved evidence and remains NOT_VERIFIED rather than blamed.
13. Runner exhaustion recognition is fixed and covered by parenthesized, legacy, negative-prefix and monitor tests.
14. The minimum reason-token mappings, Runner regex, and deterministic test identity source are fixed.
15. Dedicated duplicate/old Result replay and any post-fix real Bookstore run require a new authorized task.
16. Offline readiness is sufficient for review, but not for a real Heuristic Bookstore rerun; current status is PARTIAL.

## G1-G20 acceptance matrix

G1 PASS; G2 PASS; G3 PASS with unavailable raw request/result timestamps marked NOT_VERIFIED; G4 PARTIAL because exact cancel requester/reason is absent; G5 PASS; G6 PASS; G7 PARTIAL/NOT_VERIFIED for final typed flag; G8 PASS as source-derived counter reconstruction; G9 PASS as no duplicate observed, replay test pending; G10 PARTIAL; G11 HYPOTHESIS_SUPPORTED only; G12 PASS; G13 PASS; G14 PASS offline controlled cleanup tests, no real runtime; G15 PASS at production oracle/unit scope and deterministic chain boundary; G16 PASS for narrow mapping fix with safety gates retained; G17 PASS; G18 PASS; G19 PARTIAL because acceptance evidence is incomplete; G20 PARTIAL, no real rerun authorized.

The narrow production fixes are justified for the confirmed reason-token mapping and Runner marker recognition. Currency geometry semantics, recovery limits, Preemption/Escape/Nav2/SLAM behavior and navigation parameters were not changed.

Final state: PARTIAL / ROOT_CAUSE_NOT_FULLY_VERIFIED. The narrow source fix is implemented and deterministic typed-refresh behavior passes, but the historical real ROS typed field was not persisted and dedicated duplicate/old Result replay tests remain. A real post-fix Bookstore run is deliberately not claimed and requires a separate authorized task.
