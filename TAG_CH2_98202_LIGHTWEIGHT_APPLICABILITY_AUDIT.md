# 98202 Lightweight Applicability Audit

证据源：`/home/robot/TAG_CH2_THREE_BASELINE_S0_REAL_PILOT_HEURISTIC_98202/episode`。本审计没有修改历史证据；缺少字段保留为 `NOT_RECORDED`。

## 98202 六次连续刷新失败

由 `decision_3`—`decision_8` 的 decision JSON、trace 中的 `currency_diagnostics` 和 Explorer 日志交叉核对：

- `decision_3`：`occupancy_changed=true` 且 `raw_cost_changed=true`，其余身份/几何字段为 false；不是 Raw-only，Lightweight 不应接纳。
- `decision_4`：Raw Costmap-only（`raw_cost_changed=true`，其它强制字段 false），理论上可进入 Lightweight 条件检查。
- `decision_5`：Raw Costmap-only，理论上可进入 Lightweight 条件检查。
- `decision_6`：Raw Costmap-only，理论上可进入 Lightweight 条件检查。
- `decision_7`：Raw Costmap-only，理论上可进入 Lightweight 条件检查。
- `decision_8`：Raw Costmap-only，理论上可进入 Lightweight 条件检查。

因此：6 次中 5 次满足 Raw-only 形态，1 次同时发生 Occupancy 与 Raw Costmap 变化。98202 当时参数 `lightweight_raw_cost_currency_enabled=false`，所以不能反向声称这些事件已经被 Lightweight 处理；该因果结论按 `LIGHTWEIGHT_CAUSAL_EXPLANATION_NOT_VERIFIED` 保留。

`decision_3`—`decision_8` 的失败原因分别为 FINAL_OUTPUT、INITIAL_FREEZE、FINAL_OUTPUT、DECISION_CURRENCY、INITIAL_FREEZE、FINAL_OUTPUT 的 `INPUT_REFRESH_REQUIRED`；最终日志记录 `input_refresh_failure_count=6` 与 `EXPLORATION_RECOVERY_EXHAUSTED:INPUT_REFRESH_COUNT_LIMIT`。

时间戳、耗时、navigation opportunity 和逐次 refresh counter 未由原始 decision 文件记录，CSV 明确标为 `NOT_RECORDED`，没有推测填充。

## 结论

Q1：98202 的六次失败不是同一种变化；5 次是 Raw-only，1 次包含 Occupancy 变化。

Q2：理论上 5 次具备 Lightweight 候选形态，但还必须通过身份、参数、时序和 Cleanup 条件；历史运行未启用 Lightweight，不能证明实际接纳。

Q3：本轮 Heuristic 已实际回读 `Bq=0`，没有额外 Planner 查询。

Q4：本轮静态门禁、E1 参数传递和真实回读证明 Heuristic/Ours 使用同一 Lightweight 开关与安全规则；Heuristic 仍保持 `heuristic_dp`，没有进入 Ours Phase 1/2。

Q5：Occupancy、Geometry、Candidate、Epoch、Fence、Endpoint、参数、Source Missing、Cleanup 不可信等失效继续拒绝；没有放宽 Currency 或恢复预算。
