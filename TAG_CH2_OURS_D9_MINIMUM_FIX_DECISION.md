# D9 最小修复决策

诊断分类：`EXPLORER_RECOVERY_BUDGET_TERMINATION_CONFIRMED` + `STOP_EVENT_PROPAGATION_OBSERVABILITY_DEFECT`

## 建议修改范围

优先修改 Explorer 停止事件输出和 E1 观测传播，不修改 Currency 数学、查询策略、恢复预算、DP、Fallback、Preemption 或 Nav2 参数。

在所有 `stop_exploration_session()` 入口统一输出结构化事件，例如：

`EXPLORATION_SESSION_STOP_REQUESTED reason=<full_reason> monotonic_timestamp=<steady_ns> run_id=<...> session_id=<...>`

并在控制状态改变时输出：

`EXPLORATION_SESSION_STATE_CHANGED state=idle reason=<full_reason> ...`

Analyzer 应解析完整 reason，Monitor 应在事件已可信捕获时将停止原因写入 `runtime_stop_trigger.json`，而不是依赖一个可能缺失的字符串。

## 必要回归

- D9 第六次 Input Refresh：生成 `INPUT_REFRESH_COUNT_LIMIT`，Runner 提前停止。
- 8 秒墙钟独立超时：只在 steady elapsed 达标时生成 `INPUT_REFRESH_WALL_TIME_LIMIT`。
- 两次 Non-refresh：独立生成 `NONREFRESH_FAILURE_LIMIT`。
- Query cleanup safety stop、baseline fallback failure 和正常 frontier exhaustion 必须保持不同 reason。
- 无真实 ROS 的 Analyzer/Monitor 合成日志测试，标注 `SYNTHETIC_REPRODUCTION`。

## 研究与安全影响

该建议只补充停止事件的可观测性和传播，不改变第二章研究算法或安全合同。不能以增加预算、放宽 Currency 或关闭安全检查替代修复。

本轮未实施生产修改。
