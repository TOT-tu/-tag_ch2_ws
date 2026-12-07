# TAG_CH2 Currency liveness assessment

Task: `TAG_CH2-E2-NAV-PREEMPTION-AND-CURRENCY-LIVENESS-REDESIGN-P0`

This is an offline assessment only. Currency production code was not modified and no new Bookstore, Gazebo, Explorer Start, NavigateToPose, or ComputePathToPose run was performed.

## Evidence

The current run is `/home/robot/TAG_CH2_E2_HEURISTIC_BOOKSTORE_POST_FIX_VERIFY_RUN_20261208/episode`. Its closure summary records 11 Decision requests, 3 NavigateToPose submissions, 0 planner queries, 0 successful navigation terminals, and 8 `HARD_INVALIDATION` result files with `INPUT_REFRESH_REQUIRED:FORMAL_MAP_OR_COST_CHANGE`. The traces contain one initial-freeze invalidation and repeated final/decision Currency invalidations; decisions 8 and 9 each attempted one refreeze and still ended invalid.

For comparison, two earlier heuristic runs were read without modification:

| Run | Requests | Nav submissions | Nav terminals | Currency invalidation records | Refreeze count |
|---|---:|---:|---|---:|---:|
| `TAG_CH2_E2_EPISODE_ID_TYPE_FIX_AND_HEURISTIC_B1_RECOVERY_EVIDENCE_V2/runs/20261207211423/episode` | 6 | 3 | 3×CANCELED | 3 decision-level failures | 2 |
| `TAG_CH2_E2_HEURISTIC_BOOKSTORE_B1_RECOVERY_VERIFY_20261208_EVIDENCE_PARENT/20261208000201/episode` | 6 | 3 | 3×CANCELED | 3 initial-freeze failures | 0 |
| `TAG_CH2_E2_HEURISTIC_BOOKSTORE_POST_FIX_VERIFY_RUN_20261208/episode` | 11 | 3 | 3×CANCELED | 8 result-level failures | 2 |

The exact Request→Result, Batch→Freeze, and Result→Dispatch durations are not persisted as a complete common identity timeline in the available evidence, so those measures are `NOT_VERIFIED`. The current run does show repeated raw-cost and geometry changes in the Currency diagnostics; it does not provide enough evidence to conclude that every change affected the selected candidate or the unified access-cost matrix.

## Assessment

Currency remains an independent liveness risk after navigation preemption is reduced. The evidence supports structural sensitivity to continuously changing formal inputs, but does not establish a Currency implementation defect or justify changing the mathematical validity rule. The longest observed no-new-goal interval after Dispatch 3 terminal was right-censored at cleanup (`1796669647.0517657`), approximately 1171.686 s; it is not a complete idle interval.

At most two follow-up designs are appropriate:

1. **A — retain full-map Currency and improve legal input acquisition/scheduling.** Preserve full-map geometry/content checks, obtain one fresh coherent snapshot per retry, and make retry scheduling observable. This is the lower-risk option and keeps Heuristic/Ours fair, but it does not reduce sensitivity to irrelevant changes.
2. **B — decision-relevant input consistency.** Define and validate a decision-relevant dependency region before relaxing full-map checks. This needs a formal dependency definition, adversarial tests for off-region changes, and fairness review for both methods. It is higher cost and is not implemented here.

Conclusion: do not modify Currency in P0. Further Currency design requires a separate reviewed task.
