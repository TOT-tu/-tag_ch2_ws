# Explorer 停止路径审计

## 结论

结论为 `EXPLORER_RECOVERY_BUDGET_TERMINATION_CONFIRMED`，但停止调用属于由完整生产转换严格推导的内部事件，不是日志直接观察：`EXPLORER_STOP_LOGICALLY_IMPLIED`。

## 生产路径

`receiveTagCh2DecisionResult()` 先校验身份和 `query_cleanup_confirmed`。对于非成功 Result，生产代码用 typed 字段 `recoverable_raw_cost_change` 与 `restart_required || input_refresh_result_reason(reason)` 判断 Input Refresh。`input_refresh_result_reason()` 明确接受 `RECOVERABLE_RAW_COST_CHANGE`。

D4、D5、D6、D7、D8、D9 的 typed Result 均为 `recoverable_raw_cost_change=true`，且 reason 分别包含 `INPUT_REFRESH_REQUIRED` 或 `RECOVERABLE_RAW_COST_CHANGE`。因此六个均进入 `record_tag_ch2_input_refresh_failure()`，而不是 Non-refresh 分支。D3 Goal 2 已真实 accepted；`accept_tag_ch2_decision()` 在可信 dispatch 后清零两个计数和 steady 起点。故 D4—D9 计数为 1、2、3、4、5、6。

D9 第六次递增后，`tag_ch2_input_refresh_budget_exhausted()` 的次数条件成立，随后代码直接调用：

`stop_exploration_session("EXPLORATION_RECOVERY_EXHAUSTED:" + limit_reason)`

这条调用路径没有在该分支先输出同名结构化日志。`stop_exploration_session()` 本身也只关闭 `exploration_enabled`、重置运行时状态并在必要时取消目标，不负责输出 Runner 可解析的停止事件。

## 不能确认的部分

8 秒 Input Refresh 墙钟条件不能从归档证明：生产使用 steady clock，但首次刷新时刻和 D9 结果时刻没有同时导出。D9 不需要依赖墙钟条件，因为次数条件已成立。D4—D9 没有任何一个进入 Non-refresh 分支，因此 Non-refresh 两次上限未触发。

## Runner 传播

Analyzer 仅用正则从 `frontier_explorer.log` 搜索 `EXPLORATION_RECOVERY_EXHAUSTED`；Monitor 只有在 Analyzer 返回该布尔值时才提前停止。历史日志没有该字符串，`runtime_stop_trigger.json` 和 `runtime_monitor.log` 最终为 `TIME_LIMIT_REACHED`。这解释了 Runner 未提前识别，而不否定 Explorer 已逻辑停止。
