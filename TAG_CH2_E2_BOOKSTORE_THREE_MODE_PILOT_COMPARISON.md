# Bookstore 三模式 Pilot 对比（2026-12-06）

| 指标 | Original MRTSP | Heuristic DP | Ours two-stage |
|---|---:|---:|---:|
| Explorer Start | 1 | 1 | 1 |
| 决策请求 | 0 | 13 | 11 |
| Planner Action 提交 | 0 | 0 | 15 |
| NavigateToPose 提交 | 12 | 10 | 9 |
| 导航成功（状态 4） | 10 | 5 | 6 |
| 导航状态 6 | 2 | 4 | 2 |
| 真实 Admission | 不适用 | 0 | 14 |
| 工作矩阵更新 | 0 | 0 | 13 |
| Frontier exhausted | 是 | 否（时长停止） | 是 |
| 返航成功 | 是（dispatch 12） | 否 | 是（dispatch 9） |
| Episode metric admission | PASS | NOT_ADMITTED | PASS |

说明：Heuristic 的 `query_budget=0` 是合同规定的基线配置；其 fallback、货币失效和有界安全停止均来自生产 E2→E1 链路。Heuristic 未完成耗尽/返航，不与另外两种模式并列为完整成功 episode。Ours 的在线证据包括真实 `ComputePathToPose` 规划结果、Admission、`C_work` 更新及最终 DP；该结果不代表真实论文正式 episode，也不代表严格地图同源已经验证。

原始证据根目录：

`/home/robot/TAG_CH2_E2_RUNTIME_RECOVERY_AND_FULL_EXPLORATION_20261130_EVIDENCE_REPO/bookstore_three_mode_pilot_execution_20261206/`
