# TAG_CH2 V3-A/B/C Test Matrix

状态：`COMPLETE（V3-A/V3-B/V3-C 离线交付完成）`
基线：V2 `15a370dbe28f139d9707dd60c5f2651041986b7d`
分支：`feature/tag-ch2-competition-sensitivity-v3`

| 阶段/要求 | 生产入口或实现位置 | 实际断言/证据 | 状态 |
|---|---|---|---|
| Design baseline | `TAG_CH2_V3_DESIGN_BASELINE.md` | V1/V2身份、DP/selector入口、文件范围和安全门禁记录 | PASS |
| V3-A competition structure | `compute_first_target_competition()`, `DpBudgetExecutor` | incumbent/competitor costs, sequences, gap, tie/no-competitor, provenance | PASS — `test_tag_ch2_competition_structure` |
| V3-A directed classification | `classify_competition_relations()` | shared/incumbent-only/competitor-only; illegal self-loop/duplicate rejection | PASS — `test_tag_ch2_competition_structure` |
| V3-A mathematical regression | `tag_ch2_competition` | reverse DP vs forward/exhaustive reference and sensitivity regression | PASS |
| V3-B independent policy | `select_next_query()`, `run_decision_cycle()` | incumbent/competitor role scheduling, risk invariance, structural importance, post-query recomputation, budgets | PASS — `test_tag_ch2_competition_query_policy`, `test_tag_ch2_decision_cycle` |
| V3-B legacy/V2 parity | existing policy identities and offline evaluator | 800 historical records and 208 V2 semantic records unchanged | PASS — 800/800, 208/208 mismatch zero |
| V3-C offline strategies | offline evaluator and dated output directory | eight strategy identities, budgets `{0,1,2,3,6}`, 1040 records, leakage test | PASS — `TAG_CH2_V3_COMPETITION_EVALUATION_20261215` |
| V3-C fair paired metrics | `v3_competition_offline_evaluation.py` | output availability vs quality, losses, queries, DP, time, beneficial/harmful flips, ablations | PASS — 1040/1040; evidence test 5/5 |
| Historical regression | V1/V2 evaluator and 800/312 records | mismatch count zero and historical data unchanged | PASS — 800/800; V2 208/208 |
| Git delivery | feature branch | stage commit, ordinary push, local/upstream/remote SHA equality | PASS — final closeout `9251179cc51639c4e037097f6650fc2f30c33a71` |

## Current test command evidence

```text
cmake -S src/tag_ch2_path_refinement -B build/tag_ch2_v3_core -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON
cmake --build build/tag_ch2_v3_core --target test_tag_ch2_competition_structure test_tag_ch2_competition test_tag_ch2_decision_cycle test_tag_ch2_query_selection -j2
ctest --test-dir build/tag_ch2_v3_core -R 'test_tag_ch2_(competition_structure|competition|decision_cycle|query_selection)$' --output-on-failure
```

Observed V3-A result: `4/4 PASS`; V3-B/full regression result: `19/19 PASS`, Python `16/16 OK`; no ROS or new scientific data.

V3-C result: `1040/1040` frozen offline records, leakage negative test `PASS`, V3-C evidence test `5/5 OK`; no ROS, planner action or new scientific episode.
