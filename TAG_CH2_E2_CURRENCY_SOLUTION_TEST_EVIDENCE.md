# Currency Solution Selection Test Evidence

状态：`PASS`（离线方案选择测试）；`PRODUCTION_CODE_MODIFIED: NO`。

## 测试矩阵

| ID | 被测行为 | 结果 | 证据 |
|---|---|---|---|
| S1 | 生产 Refreeze 预算门禁在 `max_refreezes=0` 时位于 `acquire_refreeze()` 之前 | PASS | `tag_ch2_decision_cycle.cpp:206-210`、Ours 配置 `max_refreezes: 0` |
| S2 | Baseline 资格拒绝 Occupancy 变化 | PASS | `test_currency_solution_selection.py`；生产 `baseline_currency_eligible()` 条件 |
| S3 | Baseline 资格接受 Raw-only 变化 | PASS | 同上；未放宽其它资格条件 |
| S4 | 74003 D5—D10 逐条选择 | PASS | D5 不合格；D6、D7、D8、D9、D10 合格 |
| S5 | 历史 Ours 运行不被误记为 Baseline dispatch | PASS | 输出明确为 `ELIGIBILITY_VERIFIED_DISPATCH_NOT_VERIFIED` |
| S6 | 既有生产 DP Baseline 路径零查询和负例 | PASS | `build/tag_ch2_a4/test_tag_ch2_decision_cycle` 输出 `T1 baseline raw-only fallback PASS; T2 complete initial/final qualification PASS` |

## 实际命令和结果

```text
PYTHONPATH=scripts/analysis python3 -m unittest scripts.analysis.test_currency_solution_selection -v
Ran 3 tests ... OK

build/tag_ch2_a4/test_tag_ch2_decision_cycle
T1 baseline raw-only fallback PASS; T2 complete initial/final qualification PASS
D-Fix-2.3 decision cycle tests passed

build/tag_ch2_a4_sanitize/test_tag_ch2_decision_cycle
T1 baseline raw-only fallback PASS; T2 complete initial/final qualification PASS
D-Fix-2.3 decision cycle tests passed
```

另执行了 `python3 -m json.tool`、`python3 -m py_compile` 和 `git diff --check`。没有新的 ROS 或真实 Action 证据。

## 证据边界

S2/S3 直接测试选择谓词；S4 使用生产格式离线分析器从 74003 trace 计算资格；S6 验证既有生产 DP fallback 语义。S4 不能证明历史目标已被 Baseline 派发，也不能证明完整 Bookstore 探索会成功。
