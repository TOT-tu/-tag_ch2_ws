# Experiment 1 closeout and Experiment 2 test plan

All T1–T16 start as `NOT_RUN`. Gate A must precede Gate B; first-batch historical regression must pass before any second-batch strategy run. No ROS action is authorized.

| ID | Production entry / implementation | Test input and required observation |
| --- | --- | --- |
| T1 | `tag_ch2_offline_strategy_evaluator` through new batch runner | Re-run 800 first-batch method/budget/seed keys; compare discrete decisions, ordered queries, statuses, budget and DP counts with frozen historical output. |
| T2 | Frozen C1 loader + reference loader, `make_input` | 26 unique Problems, legal M² relation identities, 855/55 status, M/K/config/candidate gains, SHA bound. |
| T3 | `FixedReferenceDecisionOracle` in production evaluator | Perturb an unqueried reference edge; ordinary strategy query/selection trajectory and selected target unchanged, while reference evaluation may change. |
| T4 | Production evaluator query loop | `queries_used≤Bq`; NO_VALID_PATH consumes budget and does not update matrix. |
| T5 | Production DP budget context | `additional_dp_budget_units≤32`; count units separately from calls and caches. |
| T6 | Production evaluator on M12, K8 | Valid 144-edge input, bounded queries and DP status, full reference result retained. |
| T7 | `FixedReferenceDecisionOracle` replay | Unreachable edge produces no finite cost or successful admission. |
| T8 | Production full-reference DP | Two infeasible reference Problems retained, excluded from ordinary agreement/loss denominators. |
| T9 | Production reference tied-target set | Synthetic tied reference target accepted for either member; no false error. |
| T10 | Production RANDOM with fixed seed | Repeated seed yields identical discrete result and query trajectory. |
| T11 | Problem comparison aggregator | `OURS_IMPROVES/REGRESSES/BOTH_*`, infeasible/no-output states derived from actual evaluator outputs. |
| T12 | Production `query_trace` + `selection_trace` | Ordered Phase1/Phase2, matrix revisions, admissions and reconstructed first-target changes. |
| T13 | Production timing fields + report | Offline replay time labeled as replay, not live Planner time. |
| T14 | Aggregator | Problem 26, Episode 8; Random 10 seeds averaged within each Problem before cross-Problem summaries. |
| T15 | Input SHA ledger | Every consumed C1/summary reference file unchanged before/after. Historical raw archive audit recorded separately. |
| T16 | Figure source tables + plotting entry | Six PNG/SVG figures and their numeric values recomputable from structured run records. |

Formal result matrix will record actual test command, assertion, observation, evidence scope and status. Auxiliary source checks alone do not upgrade production behavior to PASS.
