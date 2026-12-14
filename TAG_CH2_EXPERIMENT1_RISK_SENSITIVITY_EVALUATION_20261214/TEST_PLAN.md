# Experiment 1 risk and sensitivity test plan

Status at task start: all T1–T14 `NOT_RUN`. Implementation uses frozen C1/C2/C3 only. No ROS invocation.

| Test | Production entry and source | Input and assertion |
| --- | --- | --- |
| T1 | C1 relation export + unified loader | 26 unique Problems, exact legal M² edge sets, 910 unique identities; SUCCESS finite, NO_VALID_PATH null. |
| T2 | frozen first batch dataset + loader | 10 Problems, 240 rows, 220/20 statuses, input SHA unchanged. |
| T3 | frozen second batch dataset + loader | 16 Problems, 670 rows, 635/35 statuses, input SHA unchanged. |
| T4 | `tag_ch2_risk_export_worker`, `compute_edge_sensitivity` via read-only wrapper | Worker request and sensitivity input have only C1 geometry, binary maps, edge endpoints/heuristic matrix; reference joins occur after output. Perturbed reference labels cannot alter scores. |
| T5 | `compute_corridor_risk` via worker | Count every actual status, preserve missing features; test malformed/truncated cases. |
| T6 | frozen relation loader | Separately compute Cref–Cheur, reference path length difference and independent recomputation error; never alias columns. |
| T7 | `compute_first_target_competition`, `compute_edge_sensitivity` | Wrapper outputs production DP result and critical delta; synthetic known edge cases and cross-check existing production evaluator. |
| T8 | production exact-K wrapper | Check strict flip, no flip, tie and infeasible statuses using tied optimal sets. |
| T9 | production exact-K wrapper | NO_VALID_PATH maps to infinity, no fabricated finite value or flip. |
| T10 | unified loader and aggregator | Problem/episode/relation grouping and denominators reconcile with records. |
| T11 | cohort validator | Bookstore/Corridor and both start IDs counted exactly. |
| T12 | cohort validator | Sampling stage retained as provenance; main risk group only scene/batch. |
| T13 | plotting script | Every plot data series generated from machine-readable aggregate; assert source count/values match. |
| T14 | source SHA ledger | Hash all consumed C1 and reference files before/after, require exact match. |

Each test will be recorded as `PASS`, `FAIL`, `NOT_RUN`, `NOT_IMPLEMENTED`, or `BLOCKED` in `TAG_CH2_TASK_TEST_MATRIX.json` with actual observations. A compiled wrapper or chart file alone is not evidence of behavior.
