# TAG_CH2 V3-C Report — Frozen 26-Problem Offline Competition Evaluation

任务：`TAG_CH2-V3-A-C-COMPETITION-SENSITIVITY-DEVELOPMENT`
阶段：`V3-C`
状态：`COMPLETE（离线评价、证据测试和阶段代码已完成；最终 closeout 待本次文档提交）`
日期：2026-12-15（Asia/Shanghai）

## 1. 评价边界与身份

- Algorithm branch：`feature/tag-ch2-competition-sensitivity-v3`。
- V3-C evaluator implementation/output-compatibility commit：`67370c087c00b9b5e743ab2a0dd892b95660d57b`，已 push 并完成远端核对。
- 输入：冻结 26 Problems；未修改 26 Problem、910 relations、2080 historical records、800 historical regression 或 312 条 V2 运行记录。
- 策略：`HEURISTIC_DP`、`SENSITIVITY_ONLY`、`PAPER_LAYERED_OURS_V2`、`COMPETITION_ONLY_V3`、`V3_INCUMBENT_SENS_ONLY`、`COMPETITION_SENSITIVITY_V3`、`V3_RISK_AUGMENTED`、`FULL_QUERY_REFERENCE`。
- 查询预算：`{0,1,2,3,6}`；DP budget：`32`；共 `26×8×5=1040` 条记录。
- 参考矩阵只由 evaluator 内部用于评价，不作为策略输入；本轮没有 ROS、Gazebo、Nav2、Explorer、Planner Action 或新 Episode。

## 2. 生产入口与证据完整性

所有 V3 记录均从生产 C++ offline evaluator → `run_decision_cycle()` → `select_next_query()` 生成，而不是脚本直接构造最终目标。每条 V3 selection trace 记录：

- `INCUMBENT_SENSITIVITY`、`COMPETITOR_VERIFICATION` 或 `DETERMINISTIC_FALLBACK` 角色；
- 敏感性状态/critical delta；
- competitor structural importance 及 finite-alternative 标记；
- `V3_RISK_AUGMENTED` 的 risk score（基础三种 V3 策略该字段全部为空）。

最终矩阵覆盖率 `1040/1040`，所有查询数不超过 Bq，DP 单元不超过 32。泄漏负例修改一个未查询 reference 值后，首目标、query trace 和 selection trace 均保持不变，`TAG_CH2_V3_C_LEAKAGE_TEST.json=PASS`。

V3 诊断汇总显示：正式 `COMPETITION_SENSITIVITY_V3` 有 180 次 incumbent sensitivity、109 次 competitor verification、3 次 deterministic fallback；80 条 structural importance 为有限值，29 条明确记录无有限替代。基础策略没有 risk score；`V3_RISK_AUGMENTED` 有 282 条风险 tie-break trace。该证据证明两类竞争角色和结构评估确实进入选择路径，不把查询总数作为唯一证明。

## 3. 关键公平离线结果

`decision_output_available` 与 `decision_quality_verified` 分开统计；质量率仅在 finite reference loss 可用的记录上计算，两个无可行 reference 的 Problem 不被改写为零损失。

| Bq | 策略 | 输出可用率 | 质量验证率 | 平均归一化首目标损失 | 平均查询 | 平均 DP 单元 |
|---:|---|---:|---:|---:|---:|---:|
| 1 | PAPER_LAYERED_OURS_V2 | 1.000 | 0.500 | 0.04415 | 1.00 | 20.69 |
| 1 | COMPETITION_SENSITIVITY_V3 | 1.000 | 0.571 | 0.03771 | 1.00 | 5.77 |
| 2 | PAPER_LAYERED_OURS_V2 | 1.000 | 0.583 | 0.05113 | 1.58 | 24.31 |
| 2 | COMPETITION_SENSITIVITY_V3 | 1.000 | 0.571 | 0.03771 | 2.00 | 10.69 |
| 3 | PAPER_LAYERED_OURS_V2 | 1.000 | 0.625 | 0.03326 | 1.96 | 26.04 |
| 3 | COMPETITION_SENSITIVITY_V3 | 1.000 | 0.458 | 0.06502 | 3.00 | 15.73 |
| 6 | PAPER_LAYERED_OURS_V2 | 1.000 | 0.625 | 0.03953 | 2.35 | 27.15 |
| 6 | COMPETITION_SENSITIVITY_V3 | 1.000 | 0.583 | 0.02696 | 5.23 | 23.96 |
| 6 | FULL_QUERY_REFERENCE | 0.923 | 1.000 | 0.00000 | 0.00 | 0.00 |

这些结果不是单调优势：V3 在 Bq=1/2/6 的损失或 DP 指标有改善，但 Bq=3 的质量明显低于 V2，且 Bq=6 查询数显著增加。`V3_RISK_AUGMENTED` 在本冻结输入上的汇总与 V3 full 相同；这不是风险增强优越性的证据。

相对 `PAPER_LAYERED_OURS_V2` 的 130 个 paired entries（4 个 V3 变体 × 26 Problems × 5 budgets），正式 V3 full 的结果为：`BENEFICIAL_LOSS=16`、`HARMFUL_LOSS=16`、`TIE_LOSS=79`、`REFERENCE_NOT_AVAILABLE=19`。因此不能宣称 V3 在该离线集合上稳定优于 V2。

## 4. 历史回归与交付证据

- 全量 CTest：`19/19 PASS`。
- Experiment2 Python 回归：`16/16 OK`。
- 最终 evaluator 的历史 800 条比较：`record_count=800, mismatch_count=0`。
- 最终 evaluator 的 V1/V2 语义对照：`208/208, mismatch_count=0`；旧策略 trace schema 通过条件输出保持不变。
- V3-C evidence test：`5/5 OK`；Python `py_compile PASS`。
- 运行身份：`REAL_ROS_STARTS=0`、`REAL_PLANNER_QUERIES=0`、`NEW_SCIENTIFIC_EPISODES=0`。

主要证据目录：`TAG_CH2_V3_COMPETITION_EVALUATION_20261215/`。

- `TAG_CH2_V3_C_RUNS.jsonl`：1040 条完整结果及 query/selection trace；SHA-256 `52e2f9add8029e4711c663aa70befd0f5432ce5a2830f2819ab1bf025ecec169`。
- `TAG_CH2_V3_C_METRICS_BY_STRATEGY.csv`：策略×预算指标；SHA-256 `7d0bf43948deec852cb1d531d76c3c9e76238cea18c680482156a21d503b7eed`。
- `TAG_CH2_V3_C_PAIRED_COMPARISON.csv`：成对收益/伤害/不可用记录。
- `TAG_CH2_V3_C_COMPETITION_DIAGNOSTICS.json`：角色、结构重要性和风险字段审计。
- `TAG_CH2_V3_C_LEAKAGE_TEST.json`、`TAG_CH2_V3_C_SUMMARY.json`、`TAG_CH2_V3_C_CONFIG.json`：身份、预算和泄漏边界。

## 5. 结论与停止边界

本阶段支持的结论是：V3 竞争结构、角色调度、结构重要性和预算边界已经在生产离线入口中实现并被证据覆盖；在冻结 26 Problem 上能够输出普通决策，但输出可用不等于质量已验证。离线结果不支持“稳定优于 V2”或“已证明严格最优”，也不构成真实机器人方法优越性证据。

本任务不改变论文正式方法定义、不修改正式 Currency 放行条件、不启动真实探索；任务完成后停止，等待独立审查。
