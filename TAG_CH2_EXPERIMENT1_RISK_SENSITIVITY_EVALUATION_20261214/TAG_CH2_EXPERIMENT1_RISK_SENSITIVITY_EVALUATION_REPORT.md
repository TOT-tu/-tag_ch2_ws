# TAG_CH2 Experiment 1 real-data risk and decision sensitivity evaluation

Date: 2026-12-14. Base Algorithm SHA: `6bce76038303627ca1ac239fd6dc572e481f4da2`. Explorer SHA observed at task start: `11bf6c2a542d05c924d1902e1e72588f9932ece2`. Final delivery SHA is reported after Git push.

**Status: `EXPERIMENT1_EVALUATION_PARTIAL_WITH_EXPLICIT_LIMITATIONS`.** The offline analysis, production calls, 14 test functions, tables and figures ran. Two qualification gaps remain: the production sensitivity score formula differs from the project book's thesis definition, and the exhaustive SHA audit of every raw C2/C3 file was not implemented. The 14th test checks every consumed C1 file and frozen reference table, but does not establish the stronger raw archive claim. Reference source-map association remains `NOT_VERIFIED`; no L3/current-map qualification is asserted.

Delivery gate: `ACCEPTANCE_EVIDENCE_INTEGRITY: FAIL` for the full contract because T14 is `NOT_IMPLEMENTED` at full raw-archive scope. `RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS` applies to the offline analysis as packaged: the formal entries are the two new analysis/worker sources and the new test script, together with already tracked `tag_ch2_core`, risk worker, historical offline evaluator, first/second-batch summary datasets and the delivered output files. The compiled binaries are reproducible from the listed C++ sources and excluded from Git. External C1 directories are identified in the cohort and covered by the consumed-file SHA ledger. The raw C2/C3 archives remain outside Git; their exhaustive identity is the open limitation. No project-owned formal analysis script remains outside the repository. This is an `INCOMPLETE` evidence checkpoint, not a `COMPLETE` research acceptance.

## Method and data identity

Input: the frozen first-batch 10-Problem dataset and second-batch 16-Problem dataset. All 26 C1 directories were read directly. Before loading the C3 relation tables, the production `tag_ch2_risk_export_worker` computed C1 map/raw-costmap risk and the read-only C++ wrapper called production `compute_first_target_competition` and `compute_edge_sensitivity` on the C1 heuristic matrix. Only then were C3 status and cost joined. No reference path or label enters the risk request or BASE sensitivity request. The wrapper uses the production exact-K implementation; the synthetic mathematical tests and a historical `HEURISTIC_DP` run check its behavior.

Both batches use the same C1 `distance_weight=1`, `sensor_range_m=0`, `gain_exponent=0`, endpoint adjustment tolerance 0, risk corridor half-width 0.5 m, occupied threshold 65, and occupied/unknown/navigation weights 0.4/0.2/0.4. Configured K=8, effective K=min(M,8), so effective horizons vary with candidate count. This is a common rule, not identical K across all Problems. C3 reference cost is an independent offline path result; `absolute_cost_difference` in the second batch is a consistency check between reference computations, not the target bias. Source association is `NOT_VERIFIED` for both batches.

| Scene/start | Problems | Relations | SUCCESS | NO_VALID_PATH |
| --- | ---: | ---: | ---: | ---: |
| Bookstore S0 | 6 | 115 | 101 | 14 |
| Bookstore S1_R1 | 6 | 428 | 397 | 31 |
| Corridor S0 | 4 | 125 | 119 | 6 |
| Corridor S1 | 10 | 242 | 238 | 4 |
| **All, 8 Episodes** | **26** | **910** | **855** | **55** |

Every Problem has exactly M² legal directed relations. All 855 SUCCESS rows have finite reference cost and path length; every NO_VALID_PATH row has absent cost. No new Planner, ROS, C1, C2 or C3 run occurred.

## Risk result

The production worker returned 892 `VALID` scores and 18 `TRUNCATED` rows. The 18 truncated rows occur in two first-batch Problems: `954080848dfea73aae1edd38b592535bed06ad1cee8f4c0d9be93f0de014982c` (11) and `93fff76b345fcfe933f1ecfad9fdb6fc3138f30be3ec94d212cf3bc2a4704d71` (7). The second batch has 670/670 `VALID`. Among 55 NO_VALID_PATH relations, 50 have a valid risk feature and 5 are truncated; they are excluded from finite-cost bias correlation and retained as a separate status.

The primary continuous target is `|Cref−Cheur|`, the difference between independent reference unified access cost and frozen C1 heuristic unified access cost. `|reference_path_length−Cheur|` is recorded separately as a path-length comparison, valid here because the frozen cost weights make the heuristic cost a geometric length. Independent reference recomputation error is a separate field. The risk score is a weighted three-feature corridor score, not a probability.

| Descriptive group | Valid SUCCESS relations | Spearman, risk vs absolute unified cost bias | Spearman, risk vs path-length difference |
| --- | ---: | ---: | ---: |
| All | 842 | 0.2130 | 0.2152 |
| First batch | 207 | 0.4137 | 0.4048 |
| Second batch | 635 | 0.1538 | 0.1538 |
| Bookstore | 485 | 0.2676 | 0.2715 |
| Corridor | 357 | 0.1454 | 0.1462 |

These relation-level correlations are descriptive; relations within a Problem and Problems within an Episode are dependent. The mean per-Problem risk/bias Spearman is 0.3188 in the first batch and 0.3393 in the second, showing how relation weighting changes the apparent batch contrast. Eight Episode-level means and all 26 Problem-level values are delivered in separate CSVs. No significance or causal claim is made.

On all 842 comparable SUCCESS relations, the descriptive Spearman correlations are: composite risk 0.2130, occupied ratio 0.2549, unknown ratio 0.1306, navigation cost exposure 0.1743. The composite does not dominate every single feature; in Bookstore occupied ratio is 0.3789 versus composite 0.2676. Minimum corridor width is absent from the production risk worker, so no width comparison or four-feature thesis validation is claimed.

No traceable pre-reference large-bias ε or risk threshold was found. ROC-AUC, PR-AUC and threshold precision/recall are therefore null in the classification file. Continuous correlations remain valid descriptive outputs; a post hoc threshold would be exploratory only.

## Sensitivity and first-target result

The production exact-K baseline and edge sensitivity were calculated for all 910 C1 relations before reading C3 reference labels. There are 82 finite `STRICT_FLIP` critical deltas and 828 `NO_FINITE_CRITICAL` states; no baseline tied optimum occurred in these 26 Problems. These are properties of the C1 heuristic matrices under nonnegative **single-edge** perturbation.

All 855 finite reference corrections increase the corresponding heuristic cost; 55 relations are unreachable. Among the 855 finite corrections, 32 yielded a strict change of the optimal first-target set and 823 did not. Four unreachable edges changed the first target when encoded as unavailable; they are reported as `UNREACHABLE_FIRST_TARGET_CHANGE`, not as numerical strict flips. Of 26 full C3 matrices, 24 yield a feasible exact-K reference decision; two Bookstore S1_R1 Problems (`8a73c09820a13113f5df546290a9692cb9ea03ce87c1a8311c1e04c6f65566e7`, `48f2de04779ce7134aa3db0115cbef777c144cf710d05c3ee4d6a5a814f65a5a`) have no complete feasible exact-K reference decision. Baseline first target belongs to the full-reference optimum set in 13 of the 24 feasible Problems.

For the 855 positive single-edge corrections, checking whether the correction exceeds the production critical delta gives 32 predicted/actual flips and 823 predicted/actual nonflips. This is **internal mathematical consistency of one exact-K model**, since the same model computes both critical delta and the corrected first target. It is not independent evidence that the method predicts live robot behavior. Only 32 flip events occurred, all nested within 26 Problems.

**Definition audit:** project book V1.4 §2.1(3) attributes to thesis §2.4.2 `S_e=1/(δ*_e+ε_s)` for `STRICT_FLIP`. The production function in `tag_ch2_competition.cpp` uses `1/max(δ*, ε)` with default `ε=1e−9`; all other states get 0. The critical delta and state classification align in the inspected sources, while the numeric score formula is **not identical**. The smallest finite observed delta is about 4.52e−5, so the numerical difference is small for this cohort, but that does not make the formulas definitionally equivalent. The current report evaluates the production formula and requests a thesis/code definition decision before claiming exact formula validation. The risk worker also lacks the minimum-width feature mentioned by the separate evaluation protocol.

## Qualification and tests

T1–T13 passed as implemented, using the production risk worker and production exact-K functions for the required behavior. T14's consumed-source subset test passed: the before/after SHA ledger covers the four frozen dataset/reference files and every consumed C1 manifest, candidate pool, relation table, query configuration, map identity and binary map. T14's stronger requirement to compare **every original raw C2/C3 archive file** was not implemented. The JSON test matrix records this as `NOT_IMPLEMENTED`, so the final status remains partial. The initial test plan is in `TEST_PLAN.md`.

All three figures are generated from the delivered CSV/JSON and saved in PNG and SVG. The dataset, risk and sensitivity tables are machine readable. The scatter uses separate Bookstore/Corridor markers; the bar plot reports descriptive feature correlations; the flip plot counts positive corrections by production sensitivity state. Sampling stage is retained in the cohort for provenance but does not form a main risk or scene subgroup.

## Answers to Q1–Q15

1. First-batch risk had 240 worker rows, 222 VALID and 18 TRUNCATED, and historical risk/cost associations. This run recomputed all 240 with matching status and score, then applied the unified metric and source checks.
2. The earlier 168 sensitivity rows are policy selection traces at selected budgets and methods, not 168 independent prediction trials. This run computes all 910 baseline relation sensitivities and tests single-edge C3 corrections.
3. Frozen risk parameters, low-cost and reference definitions, and K rule agree across batches; effective K varies with M. Both C3 sources are independent offline references without verified source-map association.
4. Yes: 26 unique Problems, 910 exact legal relations, two scenes and four starts passed the unified loader.
5. 892 VALID and 18 TRUNCATED; 842 VALID plus SUCCESS rows support the finite-bias correlation.
6. Composite risk versus absolute unified cost bias: 0.2130 overall, 0.2676 Bookstore, 0.1454 Corridor. Risk versus path-length difference: 0.2152, 0.2715, 0.1462 respectively.
7. Occupied ratio has higher descriptive overall and Bookstore correlation than the composite; composite is higher than unknown ratio and navigation exposure overall. There is no demonstrated universal composite advantage.
8. ROC-AUC and PR-AUC were not claimed because a large-bias ε/threshold was not frozen before these labels. The small number of Episodes and nested observations also limit generalization.
9. Production critical-delta state semantics were used, but the score denominator differs (`max` versus `+`). Exact thesis formula consistency is unresolved.
10. 32/855 finite single-edge corrections strictly changed the optimal first-target set. Four unreachable relations changed it under a separate status.
11. The production critical-delta threshold matched all 855 finite single-edge outcomes within the same model (32 positive and 823 negative); this is an internal consistency result, not independent prediction validation.
12. Two Bookstore S1_R1 Problems have no feasible full reference decision; two first-batch Problems contain all 18 truncated risk rows. Every Problem has some `NO_FINITE_CRITICAL` relations, although every Problem has at least one finite critical relation.
13. Relation-weighted correlation is lower in batch two (0.1538 versus 0.4137); the per-Problem mean is similar (0.3393 versus 0.3188). The difference does not support a batch-level superiority claim.
14. Delivered dataset, risk comparison and sensitivity tables, plus three figures in both PNG and SVG. Files are indexed below.
15. Evidence supports the observed continuous associations and exact-K single-edge consistency on frozen offline inputs. It does not establish causal risk benefit, four-feature method validity, live navigation outcomes, formal L3 current-map optimality, statistical superiority, or the thesis score formula as implemented.

## Reproduction and file index

Compile the read-only wrapper against the existing host C++ core:

```bash
g++ -std=c++17 -O2 -Wall -Wextra -I src/tag_ch2_path_refinement/include scripts/experiment1_2/experiment1_sensitivity_worker.cpp build/tag_ch2_a4/libtag_ch2_core.a -o build/tag_ch2_a4/tag_ch2_experiment1_sensitivity_worker
python3 scripts/experiment1_2/experiment1_risk_sensitivity.py
python3 scripts/experiment1_2/test_experiment1_risk_sensitivity.py
```

The output directory contains `TAG_CH2_EXPERIMENT1_UNIFIED_COHORT_V1.json`, configuration/protocol/eligibility audits, risk feature and bias CSVs, correlation/classification/missingness JSONs, Problem and Episode summaries, sensitivity relation/critical-delta/flip/reference-first CSVs, validation summary, dataset/risk/sensitivity result tables, `SOURCE_SHA256.json`, the test matrix and delivery result. `figures/` contains the six PNG/SVG artifacts. Raw C1/C2/C3 files remain outside this delivery and were not modified.

Evidence types: `EVALUATION_RUN.log` and `TEST_RUN.log` are small `ORIGINAL_LOG` files from the final rerun after the host core build. The CSV/JSON outputs are `STRUCTURED_TEST_RESULT`; this report is `REPORT_SUMMARY`. The final test exit code was 0, and the test log records all 14 test functions. Host Python uses SciPy 1.8.0 and Matplotlib 3.5.1. The thesis project book source has SHA-256 `51d0dd8f5ca40fa449b83c5020a890fd398b44f81ac2cc55bd543d4bb56b1684`.

Delivery skill audit: active path `/home/robot/.agents/skills/tag-ch2-delivery/SKILL.md`, realpath `/home/robot/tag_ch2_ws/.agents/skills/tag-ch2-delivery/SKILL.md`, SHA-256 `1f5869bfe21f08498673e081fb62416ffa93b826e05d0a3b28a773772c2007f2`. The active file was read for this delivery; `TAG_CH2_ACCEPTANCE_INTEGRITY_POLICY_V1` and `TAG_CH2_DELIVERY_EVIDENCE_POLICY_V1` were found. No independent duplicate skill file was identified; runtime activation beyond this read is `UNVERIFIED`.
