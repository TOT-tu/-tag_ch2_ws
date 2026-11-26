# TAG_CH2-C4-3 简化采集设计 V1 修订 1

本修订在任何新的正式 Explorer Start 之前确定，不改变原始 V1 文档、V3 冻结配置或旧九槽路线。

## 实时采集边界

简化模式实时阶段不执行严格 C1 验证，也不等待验证子进程。采集循环只监控：

- Exporter 成功发布事件数量；
- NavigateToPose 派发及唯一目标数量；
- 90 秒 Trigger 采集窗口；
- 候选 `source_revision`；
- Benchmark、Explorer、Exporter 进程状态。

达到成功导出 3、导航目标 3 或采集窗口 90 秒即进入 Stop。来源错误、必要进程异常和安全门禁失败立即停止。

## 停止后验证与选择

Stop、目标终态确认和进程清理优先完成。随后按 `capture_events.jsonl` 成功发布顺序，对全部实际 Problem 逐个调用现有严格 C1 验证器；验证结果不计入采集窗口。最终选择首个同时满足严格 C1、`0 <= freeze_elapsed <= export_completed_elapsed <= 90`、配置/来源身份及 `2 <= M <= 4` 的 Problem，最多一个。

成功导出数量始终来自原始 Exporter 事件和 summary，不由严格 C1 通过数推导。零导出或无合格 Problem 分别记录为正常无案例或对应安全失败，不能以历史 Problem 补登记。
