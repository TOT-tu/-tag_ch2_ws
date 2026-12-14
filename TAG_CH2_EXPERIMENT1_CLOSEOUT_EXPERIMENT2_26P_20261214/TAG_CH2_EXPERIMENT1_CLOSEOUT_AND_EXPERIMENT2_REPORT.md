# Experiment 1 closeout and Experiment 2: frozen 26-Problem offline comparison

Task: `TAG_CH2-EXPERIMENT1-CLOSEOUT-AND-EXPERIMENT2-26PROBLEM-OFFLINE-EVALUATION-V1`

Date: 2026-12-14 (Asia/Shanghai)
Result: `COMPLETE_PENDING_GPT_REVIEW` for the **offline analysis**, with the evidence limitations below. No Experiment 3 was started.

## Scope and identities

- Algorithm branch `main`, starting SHA `39aa62b5525c189becb7716ee01cc3b606703a0b`; Explorer read-only SHA `11bf6c2a542d05c924d1902e1e72588f9932ece2`. Final delivery SHA is the Git commit containing this report.
- The frozen C++ evaluator binary SHA-256 is `e91fd977749267f40ac330e35dbc1f92ad1c84df00b5deffe99e26988cdeee71`. Its source SHA and offline-core SHA are in `TAG_CH2_EXPERIMENT2_SOURCE_IDENTITY.json`. The evaluator and method definitions were not changed. The sensitivity **test worker** gained a `FIRST` readout for independent matrix reconstruction; its 14 prior tests passed.
- Frozen configuration: `M=actual candidate count` (2–12), `K=min(M,8)`, `Bq∈{0,1,2,3,6}`, `Bdp=32`, `alpha=0.4`, Random seeds 0–9. Seven methods include `FULL_QUERY_REFERENCE`, which has full-matrix access and is an **upper-bound reference**, not a budget-fair method. It is never treated as a candidate for ordinary finite-budget superiority.
- 26 Problems from 8 Episodes: 12 Bookstore and 14 Corridor. The 16 new Problems were appended to the frozen first 10. Inputs and all 186 consumed source files are SHA-bound. The frozen C1 and reference table passed identity/relationship checks. `source_map_association=NOT_VERIFIED`; formal L3 qualification is **not granted**.
- Run authorization actually used: 0 Gazebo Starts, 0 Explorer Starts, 0 NavigateToPose, 0 ComputePathToPose, 0 new C1/C2/C3. This task replayed frozen reference values offline; no live Planner response or online performance is claimed.

## Gates and tests

| Gate | Actual outcome | Evidence |
| --- | --- | --- |
| A: Experiment 1 closeout | `EXPERIMENT1_ANALYSIS_CLOSEOUT_COMPLETE_WITH_DECLARED_EVIDENCE_SCOPE` | `TAG_CH2_EXPERIMENT1_CLOSEOUT_RESULT.json`, audit JSON, three Problem tables and feature table |
| B: first-batch regression | `EXPERIMENT2_HISTORICAL_REGRESSION_PASS`; 800/800 keys match, 0 decision/trace mismatches | `TAG_CH2_EXPERIMENT2_HISTORICAL_REGRESSION.json`, `HISTORY_RUN.log` |
| C: second-batch compatibility | `EXPERIMENT2_SECOND_BATCH_COMPATIBILITY_PASS`; M12/K8, 144 relations and 80 runs pass; remaining 15 new Problems run | `TAG_CH2_EXPERIMENT2_M12_COMPATIBILITY.json`, `M12_RUN.log`, `REMAINING_RUN.log` |
| D: full comparison | `EXPERIMENT2_26P_OFFLINE_EVALUATION_COMPLETE`; 2080/2080 records, 26 raw files | result JSON, strategy CSV, query JSONL, `raw_runs/` |
| E: analysis | `EXPERIMENT2_RESULTS_READY_FOR_GPT_REVIEW` | tables, 7 PNG and 7 SVG figures, this report |

The formal `T1–T16` suite passed **16/16**; the modified worker's prior suite passed **14/14**. `TAG_CH2_TASK_TEST_MATRIX.json` maps each test to the entry point, implementation, assertions and evidence. `TEST_RUN.log` and `PRIOR_TEST_RUN.log` are original test output. The tests use frozen offline data or synthetic perturbations; they are not real ROS tests. Initial development failures (an audit helper root path, a blank historical fallback comparison, and two test assertions) were corrected from their actual outputs; the final logs correspond to current scripts. The historical 800 were replayed a second time after fixing only the blank comparison, and repeats were not counted as new scientific samples.

## Experiment 1 closeout

All 26 Problem-level risk rows are in `TAG_CH2_EXPERIMENT1_PROBLEM_LEVEL_RISK_CLOSEOUT.csv`; 21 have positive within-Problem Spearman, 4 negative, and 1 zero or uncomputable. The **relation-level** pooled Spearman on the same 842 valid-success relations is 0.2130, with Bookstore 0.2676 on 485 and Corridor 0.1454 on 357. These pooled values are not averages of the 26 coefficients. The source contains 910 relations, 892 valid risk features and 18 truncated risk features; truncated values were not converted to zero risk. The Problem distribution, including all negative values, is plotted in `fig_experiment1_problem_level_risk_distribution.png/svg`.

`TAG_CH2_EXPERIMENT1_RISK_FEATURE_COMPARISON_CLOSEOUT.csv` preserves the common denominator for composite risk, occupied ratio, unknown ratio and cost exposure in each scene. Pooled Spearman is respectively **0.2130, 0.2549, 0.1306, 0.1743**, all on 842 comparable relations. In Bookstore, occupied ratio is 0.3789 versus composite risk 0.2676. The composite is therefore not uniformly better than a single feature. No risk weights were changed. The paper's three-feature versus four-feature wording remains a later manuscript issue; this task does not resolve it.

Single-edge finite corrections produced **32 strict first-target flips in 15 Problems** (17 Bookstore, 15 Corridor); 823 finite corrections did not strictly flip, and 55 relations were `NO_VALID_PATH`. Four unreachable corrections changed the first target. Among the 82 relations with a finite critical-delta field, all 32 strict flips had absolute observed correction at least as large as the threshold; none of the 46 finite nonflips did. The other four are unreachable changes and must not be interpreted as finite corrections. The per-Problem counts and finite critical relations are in `TAG_CH2_EXPERIMENT1_DECISION_IMPACT_SUMMARY.csv`; 32 relations are not 32 independent Problems. In the complete reference matrix, 24 Problems have a feasible exact-K decision; baseline first targets agree in 13 and disagree in 11. Two reference-infeasible Problems are identified separately in `TAG_CH2_EXPERIMENT1_REFERENCE_DECISION_SUMMARY.csv` and are not called Heuristic errors.

Historical raw evidence audit: the second batch has **16/16** formal-result SHA matches, 16/16 Problem/Context/Batch identity matches, and **7004/7004** inventory-file SHA matches, with zero missing or mismatched files. Two first-batch M3/M6 external evidence indexes have 9/9 historical SHA matches each. Eight other first-batch raw archives have no trustworthy historical SHA baseline, so their historical immutability is `HISTORICAL_SHA_BASELINE_UNAVAILABLE`, even if current files are readable. Stage-A raw audit is **`PARTIAL_WITH_EXPLICIT_LIMITATIONS`**. This does not change historical qualification and does not imply L3. The current frozen C1/reference inputs were independently SHA-checked for the offline comparison.

## Experiment 2 design and denominators

Each Problem has 80 records: 5 budgets × (6 deterministic methods + 10 Random seeds). Total: **2080 records**, including the full-reference comparator. Random seeds are averaged **within each Problem**, then Problem means are averaged; neither ten seeds nor 910 relations are independent Problem samples. The overall table has 26 Problem units (8 Episodes), with 24 reference-feasible Problems in agreement-rate denominators. The 2 reference-infeasible Problems remain in query, output and runtime tables. Finite decision loss excludes a selected first target that is infeasible under reference; the table publishes its finite-loss denominator and infeasible-selected rate separately. Full reference is an upper bound, not a fair Bq method.

| Method / first-target agreement on 24 feasible Problems | Bq=0 | Bq=1 | Bq=2 | Bq=3 | Bq=6 |
| --- | ---: | ---: | ---: | ---: | ---: |
| Heuristic DP | 54.17% | 54.17% | 54.17% | 54.17% | 54.17% |
| Random (Problem-averaged) | 54.17% | 47.50% | 52.92% | 46.25% | 43.75% |
| Risk Only | 54.17% | 37.50% | 45.83% | 50.00% | 54.17% |
| Sensitivity Only | 54.17% | 50.00% | 41.67% | 33.33% | 45.83% |
| One-stage adaptive | 54.17% | 37.50% | 37.50% | 50.00% | 54.17% |
| Two-stage Ours | 54.17% | 50.00% | 50.00% | **25.00%** | 50.00% |
| Full reference (upper bound; budget-unfair) | 100% | 100% | 100% | 100% | 100% |

Exact values, finite loss, infeasible-selected rate, actual queries, admissions, failed queries and DP units are in `TAG_CH2_EXPERIMENT2_BUDGET_SUMMARY.csv`. At Bq=3, Ours finite-loss mean is **1.0742**, Heuristic **0.6707**, One-stage **0.8741**, Risk Only **0.7795**, and Sensitivity Only **0.8944**. These are means only over finite-loss Problems; their denominators are in the CSV. Ours and One-stage each use mean **2.8846** queries per Problem at Bq=3, while Ours uses **7.6154** extra DP-budget units versus One-stage **14.9615**. DP units are distinct from DP function calls/cache hits, listed separately. The lower DP cost did not buy better decisions.

Ours actual Phase-1/Phase-2 query counts over all 26 Problems are **0/0, 26/0, 26/26, 45/30, 52/73** as Bq rises through 0/1/2/3/6. Phase 2 therefore actually ran at Bq≥2. Bq bounds held for all 2080 records; `NO_VALID_PATH` consumed a query without writing a finite cost to the working matrix. The 6 plots show agreement, finite loss plus infeasibility, actual queries, DP cost, Ours regressions/improvements, and scene differences. All 35 overall agreement/query/DP table rows were independently recomputed from raw run records in T16.

## Decision changes, stages and scene comparison

The comparison table classifies every Problem×budget, including separate `REFERENCE_INFEASIBLE` and `STRATEGY_REFERENCE_INFEASIBLE_TARGET` states. For Bq=1/2/3/6, Ours versus Heuristic has respectively **3/5/2/4 improvements** and **4/6/9/5 regressions** in ordinary feasible comparisons; at Bq=0 both are identical. At Bq=3 specifically, 4 are both correct, 6 both incorrect, 9 regress, 2 improve, 3 involve an infeasible selected first target, and 2 have no feasible full reference. The original first-batch Bq=3 regression persists: first batch has 4 regressions and 1 improvement among 10; second batch adds 5 regressions and 1 improvement among 16, with the special cases separated.

Every one of the **24 regression** and **14 improvement** Problem×budget cases was reconstructed stepwise from the ordered production query trace and the production exact-K first-target worker. The CSV files include each queried edge, Phase, admission, before/after working cost, matrix revision and reconstructed first target after every query; final reconstructed targets match all 38 production outputs. Across regression cases, Phase 1 introduced 14 correctness losses and Phase 2 introduced 10; in improvement cases Phase 1 produced 8 improvements and Phase 2 corrected 6. These are **case×budget** counts, not independent Problems and not causal estimates of every unqueried alternative. The partial working matrix can turn a correct baseline target into an incorrect final target; partial refinement is not monotone in decision quality. Unqueried competing edges were not causally tested, and the detail table states that explicitly. One sensitivity-partial regression case and two risk-mode downgrades at each positive budget are retained, not silently treated as fully valid risk/sensitivity.

One-stage versus Two-stage uses equal Bq/Bdp. At Bq=1/2/3/6, One-stage agreement is 37.50/37.50/50.00/54.17%; Ours is 50.00/50.00/25.00/50.00%. Ours spends fewer extra DP units, but does not consistently improve agreement or finite loss. Risk Only and Sensitivity Only sometimes help individual cases, but combining them has no demonstrated aggregate benefit at Bq=3: Ours 25.00% versus Risk Only 50.00% and Sensitivity Only 33.33%. At Bq=1 and 2 Ours beats those individual methods on agreement only in some comparisons, while remaining below Heuristic. The `RISK_SENSITIVITY_COMPLEMENTARITY.csv` preserves per-Problem outcomes and downgrade/partial states.

Bookstore and Corridor differ descriptively, without independent-sample significance claims. At Bq=3, Bookstore has 10 reference-feasible Problems out of 12: Ours agreement **30.00%**, Heuristic **40.00%**, One-stage **60.00%**. Corridor has 14/14 feasible: Ours **21.43%**, Heuristic **64.29%**, One-stage **42.86%**. Ours finite-loss mean is 1.1585 Bookstore and 0.9975 Corridor, with finite-loss denominators in the scene table. These are cohort descriptions, not a general scene-effect estimate.

`strategy_total_wall_time_ms`, `dp_compute_time_ms`, `oracle_replay_time_ms`, `sensitivity_compute_time_ms`, and process time retain production definitions in raw records. `oracle_replay_time_ms` measures lookup of frozen reference data, **not** real `ComputePathToPose` latency. Offline timing can compare local compute overhead in this environment only; it cannot establish online speed or exploration efficiency.

## Direct answers Q1–Q15 and interpretation

1. **Q1:** Yes, Problem-level risk, 32 strict flip relations, 24 feasible full-reference decisions and 2 infeasible cases are closed out in the three tables and figure. The feature comparison table uses common denominators.
2. **Q2:** Second batch and two historical indexes match their stored SHA; eight other first-batch archives lack a historical SHA baseline. Stage-A raw audit remains partial.
3. **Q3:** Yes. All 800 first-batch keys reproduce frozen decisions, counts, ordered query and selection traces; zero mismatches.
4. **Q4:** Yes. All 16 new Problems ran; M12/K8 passed its dedicated 80-run gate.
5. **Q5:** Yes. 2080/2080 structured raw records and 2080 flattened/query-trace records were produced.
6. **Q6:** The full five-budget, seven-method agreement table appears above; each finite-budget rate uses 24 reference-feasible Problem units.
7. **Q7:** By Bq=0/1/2/3/6, improvements are 0/3/5/2/4, regressions 0/4/6/9/5, with ordinary both-correct/both-wrong and special states separately counted in the result JSON. Do not sum across budgets as independent Problems.
8. **Q8:** Yes. Bq=3 has 9 regressions versus 2 improvements over the 26-Problem cohort, including 4 regressions in the historical first ten.
9. **Q9:** Ours has lower extra DP units than One-stage at Bq=3 (7.6154 vs 14.9615) but lower agreement (25% vs 50%) and higher finite loss (1.0742 vs 0.8741). The budget and runtime tables give all budgets.
10. **Q10:** Each single indicator has case-dependent results; the combination gives no stable aggregate gain. At Bq=3, both single-indicator agreement rates exceed Ours. No superiority claim is supported.
11. **Q11:** Yes. Two reference-infeasible Problems are retained in all 160 relevant run records, excluded from agreement/finite-loss denominators and kept in output/query/runtime accounting.
12. **Q12:** Yes descriptively: Bq=3 Ours 30% in Bookstore and 21.43% in Corridor; the stronger Corridor Heuristic (64.29%) produces a particularly large gap. Eight Episodes and 26 Problems do not support broad inference.
13. **Q13:** Ours beats some finite-query alternatives at Bq=1/2 and Random at Bq=6, but never exceeds Heuristic overall at a positive budget. Bq=3 is its clearest weakness, below every other finite-budget method shown.
14. **Q14:** Yes. All 24 regression traces match production working-matrix evolution; 14 first arise after Phase 1 and 10 after Phase 2. This is direct evidence of partial-refinement decision degradation, not proof of the precise counterfactual unqueried-edge cause.
15. **Q15:** **No.** The frozen offline evidence does not support Ours outperforming Heuristic or other limited-budget query methods overall. In particular, Bq=3 is worse on first-target agreement and finite decision loss. The algorithm executed as configured, but its measured decision quality is unfavorable in this cohort.

## Reproduction and evidence integrity

Production inputs live in `inputs/<problem_id>.input`; each is SHA-bound in the input manifest. Structured production outputs are in `raw_runs/<problem_id>.jsonl`, 80 lines per Problem, and the ordered traces are in `TAG_CH2_EXPERIMENT2_QUERY_TRACES.jsonl`. `SOURCE_SHA256.json` in the prior frozen risk evaluation and the current source identity JSON bind the 186 external C1/reference/risk inputs. The root-only second-batch raw evidence was audited **read-only** through the frozen Docker image, with image identity and paths recorded in `TAG_CH2_EXPERIMENT1_EVIDENCE_SHA_AUDIT.json`. External raw source data and Docker image are not copied into Git.

Reproduction commands from the repository root, with the existing frozen inputs and evaluator build available:

```bash
python3 scripts/experiment1_2/experiment1_evidence_audit.py > TAG_CH2_EXPERIMENT1_CLOSEOUT_EXPERIMENT2_26P_20261214/TAG_CH2_EXPERIMENT1_EVIDENCE_SHA_AUDIT.json
python3 scripts/experiment1_2/experiment1_closeout.py
python3 scripts/experiment1_2/experiment2_26problem_offline_evaluation.py --stage prepare
python3 scripts/experiment1_2/experiment2_26problem_offline_evaluation.py --stage history
python3 scripts/experiment1_2/experiment2_26problem_offline_evaluation.py --stage m12
python3 scripts/experiment1_2/experiment2_26problem_offline_evaluation.py --stage remaining
python3 scripts/experiment1_2/experiment2_26problem_summarize.py
python3 scripts/experiment1_2/test_experiment2_26problem.py
python3 scripts/experiment1_2/test_experiment1_risk_sensitivity.py
python3 scripts/experiment1_2/experiment2_26problem_delivery.py
```

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS` after explicit staging audit: all new entry scripts, worker source, tests, frozen generated inputs, raw structured results, summaries, figures and this report are in the Algorithm commit. The production evaluator binary is an ignored build artifact; its source is already tracked at the starting SHA, and its binary SHA is frozen above. The essential external inputs are named and SHA-bound, although current Git plus documented external artifacts alone does not repair missing historical SHA baselines for the eight archives. `ACCEPTANCE_EVIDENCE_INTEGRITY: PASS` for the **offline T1–T16 result claims**: tracked original test logs, structured results and raw records match current scripts; Stage-A raw evidence remains explicitly partial. No real ROS or Planner qualification is inferred.
