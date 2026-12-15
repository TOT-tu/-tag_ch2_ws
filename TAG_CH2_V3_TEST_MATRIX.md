# TAG_CH2 V3-A/B/C Test Matrix

状态：`IN_PROGRESS（开发中，尚未交付）`
基线：V2 `15a370dbe28f139d9707dd60c5f2651041986b7d`
分支：`feature/tag-ch2-competition-sensitivity-v3`

| 阶段/要求 | 生产入口或实现位置 | 实际断言/证据 | 状态 |
|---|---|---|---|
| Design baseline | `TAG_CH2_V3_DESIGN_BASELINE.md` | V1/V2身份、DP/selector入口、文件范围和安全门禁记录 | PASS |
| V3-A competition structure | `compute_first_target_competition()`, `DpBudgetExecutor` | incumbent/competitor costs, sequences, gap, tie/no-competitor, provenance | PASS — `test_tag_ch2_competition_structure` |
| V3-A directed classification | `classify_competition_relations()` | shared/incumbent-only/competitor-only; illegal self-loop/duplicate rejection | PASS — `test_tag_ch2_competition_structure` |
| V3-A mathematical regression | `tag_ch2_competition` | reverse DP vs forward/exhaustive reference and sensitivity regression | PASS |
| V3-B independent policy | `select_next_query()`, `run_decision_cycle()` | role scheduling, risk invariance, post-query recomputation, budgets | NOT_IMPLEMENTED |
| V3-B legacy/V2 parity | existing policy identities | historical and V2 outputs unchanged | NOT_RUN |
| V3-C offline strategies | offline evaluator and dated output directory | eight required strategy identities, budgets `{0,1,2,3,6}`, leakage test | NOT_IMPLEMENTED |
| V3-C fair paired metrics | offline evaluation scripts | full/feasible/paired denominators, losses, queries, DP, time, flips and ablations | NOT_IMPLEMENTED |
| Historical regression | V1/V2 evaluator and 800/312 records | mismatch count zero and historical data unchanged | NOT_RUN |
| Git delivery | feature branch | stage commit, ordinary push, local/upstream/remote SHA equality | BLOCKED — GitHub credential failure |

## Current test command evidence

```text
cmake -S src/tag_ch2_path_refinement -B build/tag_ch2_v3_core -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON
cmake --build build/tag_ch2_v3_core --target test_tag_ch2_competition_structure test_tag_ch2_competition test_tag_ch2_decision_cycle test_tag_ch2_query_selection -j2
ctest --test-dir build/tag_ch2_v3_core -R 'test_tag_ch2_(competition_structure|competition|decision_cycle|query_selection)$' --output-on-failure
```

Observed result: `4/4 PASS`; no ROS or new scientific data.
