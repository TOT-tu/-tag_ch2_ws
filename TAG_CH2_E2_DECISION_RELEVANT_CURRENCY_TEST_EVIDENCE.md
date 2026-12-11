# Decision-Relevant Currency Test Evidence

## 测试矩阵

| ID | 测试 | 状态 | 说明 |
|---|---|---|---|
| T1 | Raw 变化不命中风险采样集合 | PASS | 新增生产 C++ 测试；风险结果完整等价 |
| T2 | Raw 变化命中采样集合 | PASS | 新增生产 C++ 测试；命中后风险变化，完整重算参考一致 |
| T3 | unknown/high-cost/无有效样本 | PASS | 新增生产 C++ 测试；255 不当作 0，全部 unknown 为 `NO_VALID_COST` |
| T4 | 采样几何不一致拒绝 | PASS | 新增生产 C++ 测试；生产代价采样拒绝错配走廊 |
| T5 | Candidate 身份变化不得复用 | NOT_RUN | 本轮未构造 Online Adapter 生产夹具 |
| T6 | 已查询 Planner 结果资格不足 | NOT_RUN | 本轮未改变或接入 Planner Admission |
| T7 | Working Matrix/Final DP 失效 | NOT_RUN | 本轮未改变 Decision Cycle 生产路径 |
| T8 | 合法完整输入不受影响 | PASS | 既有 `test_tag_ch2_risk_features`、`test_tag_ch2_decision_cycle` 回归通过 |

## 实际执行

```text
cmake --build build/tag_ch2_a4 --target test_tag_ch2_decision_relevant_currency -j2
build/tag_ch2_a4/test_tag_ch2_decision_relevant_currency
PASS T1_RISK_FEATURE_INVARIANT_OUTSIDE_SAMPLE_SET
PASS T2_RISK_RECOMPUTATION_MATCHES_COMPLETE_REFERENCE
PASS T3_UNKNOWN_AND_HIGH_COST_SEMANTICS
PASS T4_GEOMETRY_MISMATCH_REJECTED

ctest --test-dir build/tag_ch2_a4 -R 'test_tag_ch2_(decision_relevant_currency|risk_features|decision_cycle)$' --output-on-failure
100% tests passed, 3 tests passed
```

本测试使用生产 `compute_corridor_risk()`、`compute_navigation_cost_exposure()` 和生产几何/采样类型；不是按变化比例阈值的 Python 模拟。T1/T2 证明风险层性质，不证明 Currency 或在线 Decision 可放行。
