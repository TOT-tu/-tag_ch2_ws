# Heuristic / Ours Currency mechanism audit

当前生产源码审查结论：`HEURISTIC_DP_ONLINE` 与 `TWO_STAGE_OURS_ONLINE` 共用 Snapshot/Freeze、`FullCurrencyObservation`、Fresh Input Re-entry、Input Refresh 预算、Planner Admission、Fallback、Preemption 和 Stop/cleanup 主路径。当前差异是 selection strategy 与 query budget，不是两套未经验证的 Currency 实现。

直接证据：`src/tag_ch2_ros_adapter/src/tag_ch2_real_decision_oracle.cpp` 的 `observe_full_currency_for_locked()` 和统一 `record_currency_locked()`；`scripts/e1/prestart_parameter_gate.py` 的两种 mode contract；`scripts/e2/e2_pilot_configuration.json` 的 `query_budget=0/3`。

Heuristic 历史成功运行有 13 Decision、9 NavigateToPose、0 额外 Planner query、2 次 Input Refresh eligible、自然前沿耗尽并成功返航；但该历史运行的 Start 前参数回读时序未证实。Ours 当前诊断运行有 8 Decision、6 次 Planner 查询、6 次 Input Refresh 相关失效并 recovery exhausted。两者使用不同 SHA、轨迹和地图更新历史，不构成正式统计或因果比较。

竞争性假设审查：

- H1（额外 Planner 查询延长冻结）：部分支持于 Ours D1/D2 的实际查询，但 D3–D8 多次失效发生在 Planner 提交前，不能单独解释停止。
- H2（Raw Costmap 全图变化频繁）：D8 payload 直接确认一次 38→39、98 cells 变化；完整跨 Decision 证据须等待 P0 修复后的新授权运行。
- H3（变化与当前决策相关性有限）：`DECISION_RELEVANCE_NOT_VERIFIED`，D8 无同身份路径/候选 corridor。
- H4（时序/身份问题）：前次真实 Pilot 已证明 observer 文件覆盖问题；本轮 P0 修复了 observer 侧问题，并将 Currency 使用的 immutable records 传给观测器。
- H5（轨迹导致地图历史不同）：Heuristic/Ours 目标序列和查询预算不同，存在混杂，不能作算法因果结论。

特别区分：Heuristic 的 `query_budget=0` 正常零查询 DP 不等于显式 `baseline_fallback`；两者必须在运行记录中分别判断。
