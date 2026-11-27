# TAG_CH2-D0-EVAL-CLOSEOUT-FIX-1

## 状态

`COMPLETE（正式交付，等待GPT审查）`

本轮仅修复离线评价器的接口、预算、计数、计时、案例资格和证据绑定问题。
真实 ROS/Gazebo/Explorer 未启动，未发送任何 Nav2 Action 或导航目标。

## 修复与验收矩阵

| 项 | 实际实现 | 反例/测试 | 状态 |
|---|---|---|---|
| DE-OPEN-1 | 手工策略和生产策略均由 `StrategyVisibleInput` + 受限 `FixedReferenceDecisionOracle` 驱动，参考评价在外层执行。 | 五种有限策略的非零预算隐藏关系隔离；Oracle 重复、非法、身份不匹配、超预算拒绝。 | PASS |
| DE-OPEN-2 | 查询提交前、工作矩阵求解后再次保留重优化 DP 单位；Sensitivity-only 无新敏感性结果时使用序列顺序确定性备用。 | `Bq=2,Bdp=0/1/2`、五策略低预算测试。`Bdp=1` 仅一次查询并完成一次工作矩阵优化。 | PASS |
| DE-OPEN-3 | `DpBudgetExecutor` 实际计算和缓存分支记录基础/工作/敏感性计数及缓存命中；不再由 selection trace 推算。 | 单测检查真实计数、缓存命中、预算等式和独立穷举参考答案。 | PASS |
| DE-OPEN-4 | DP各类、Oracle submit、参考评价和进程端到端均使用 steady-clock 实测；输出测量调用数。 | CLI JSON、CTest及案例 CSV/JSON 检查非负耗时和调用计数。真实 Nav2 时间仍 `NOT_MEASURED`。 | PASS |
| DE-OPEN-5 | Manifest 绑定 Problem manifest SHA、M/K、Context/Matrix、L3参考来源及风险身份；输入准备阶段复核关系和风险资格。 | prepared 输入篡改拒绝；EP01_M5 16 VALID/9 TRUNCATED，RISK_ONLY 生产入口拒绝。 | PASS |

## 代表性结果

`Bq=2, Bdp=1, RANDOM`：

- queries = 1
- additional DP units = 1
- working DP computes = 1
- final decision uses matrix revision 1
- stop reason = `DP_BUDGET_RESERVED_FOR_REOPTIMIZATION`

`Bq=2, Bdp=2, SENSITIVITY_ONLY`：敏感性计算 1 次、工作矩阵计算 1 次，未重复计入被选关系。

生产策略输出实际 `decision_mode`、`selection_basis`、风险有效性、降级轨迹字段；本轮固定案例未观察到由无效风险触发的实际降级：
`ACTUAL_RISK_DOWNGRADE_OBSERVED = NO`。EP01_M5 仅为 `PARTIAL_RISK_DIAGNOSTIC_INPUT`，不据此推断降级。

## FIX-T 测试

- FIX-T1：PASS。离线 C++ 生产入口测试五种有限策略的非零预算隐藏关系隔离，并验证 Oracle 重复/非法/身份/超预算拒绝。
- FIX-T2：PASS。`Bq=2,Bdp=0/1/2`，Random/Risk-only/Sensitivity-only/One-stage/Two-stage；真实 DP/缓存计数和预算一致。
- FIX-T3：PASS。准备输入摘要、Problem manifest SHA、参考/风险身份和 EP01 风险边界均由正式入口拒绝错误输入。
- FIX-T4：PASS。历史 M2 Random(Bq=2,seed=0)、EP03 三策略(Bq=2)、EP06 七策略(A/B,Bq=2,seeds=0,7)、EP01_M5 六策略(Bq=8,seed=7)均完成小型技术回归，共 25 个 evaluator runs。

实际执行：

```text
cmake --build /tmp/tag_ch2_d0_build -j2
ctest --test-dir /tmp/tag_ch2_d0_build --output-on-failure
python3 scripts/d_eval/test_d_eval.py --evaluator /tmp/tag_ch2_d0_build/tag_ch2_offline_strategy_evaluator
```

Debug 构建的 `compile_commands.json` 检查显示受影响核心与测试目标均未定义 `NDEBUG`。
全量 CTest：16/16 PASS。

## 证据和边界

结构化证据位于 `TAG_CH2_D0_EVAL_CLOSEOUT_FIX_1_ARTIFACTS/`，含三案例配置、输入身份、
运行摘要、查询/DP轨迹、低预算反例和 SHA-256 清单。构建目录和二进制保留在
`/tmp/tag_ch2_d0_build`，未提交。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`

`REAL_ROS_ENVIRONMENT_STARTS=0`、`COMPUTE_PATH_SUBMISSIONS=0`、
`NAVIGATE_TO_POSE_SUBMISSIONS=0`、`DATASET_ADMISSION=NOT_GRANTED`、
`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`、`FORMAL_THESIS_STATISTICS=NOT_AUTHORIZED`。
