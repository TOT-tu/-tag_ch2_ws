# TAG_CH2-E2-V2-R1 前沿耗尽与返航审计

状态：`PARTIAL_COMPLETE_EVIDENCE_LIMITED`

## 完成链源码

三个模式最终都进入同一个 Explorer `try_send_next_goal()`：snapshot → suppression filter → 空集合判断 → `handle_exploration_complete()`；该函数在 `return_to_start_on_complete=true` 时创建返航 Goal。TAG 模式在目标选择前多一次 decision gate，但不改变 Explorer 的空前沿完成判断。`frontier_suppression_enabled` 在本批次配置中为 false，因此不是本次完成差异的证据来源；escape 也未被实际证明触发。

## 实际事件

| 模式 | Start sim time | Frontier exhausted sim time | Return result sim time | 结论 |
|---|---:|---:|---:|---|
| P01 | 27.3 s | 271.0 s | 285.03 s | 完成/返航均有 boundary event |
| P02 | 29.37 s | 494.46 s | 507.90 s | 完成/返航均有 boundary event |
| P03 | 30.6 s | 无 | 无 | `TIME_LIMIT_REACHED`；`episode_complete=false` |

P01/P02 的 `FRONTIER_EXHAUSTED`、`RETURN_SUCCEEDED` 来自原始 `episode_boundary_events.jsonl` 和 Explorer 日志，具有真实 ROS sim-time 证据。P03 的 stop trigger 明确为 `TIME_LIMIT_REACHED`、`exploration_phase_complete=false`；不能解释成前沿耗尽。

## 覆盖意义

当前三模式目录没有同一时刻的完整原始/决策地图栅格快照、最终 frontier 集合和空间配准参考地图。因而 P01/P02 的“完成”只能证明 Explorer 的在线前沿判定和返航事件，不等同于真实空间覆盖率；P03 也不能由剩余时间或最后一个目标推断未知区域数量。

## P03 时间上限原因分解

可确认：P03 dispatch 8 在 523.773 s 后以 error 105 ABORTED；随后发生 raw-cost currency hard invalidation、baseline fallback，dispatch 9 成功；dispatch 10 在时间上限时被取消。P03 的 1200 s 墙钟预算主要被长时间 NavigateToPose 占用，另有 Planner/Admission 与 fallback 事件；但没有统一阶段时间戳，不能把剩余墙钟归因给 DP、风险或查询。

结论：`P03未完成 = TIME_LIMIT_REACHED`，并且至少包含长导航执行和后续受限决策/恢复；精确比例 `NOT_MEASURED`。
