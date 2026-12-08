# Goal 2 到超时的因果链

## 结论

本次不是 Nav2 在 Goal 2 上长时间 ACTIVE。Goal 2 在约 sim 46.41 进入 CANCELED，Explorer 日志给出的原因是距离 0.15 m、阈值 0.50 m 的正常近目标抢占。之后确实继续产生了 Decision 4—9，但这些决策均未形成第三个 NavigateToPose。最终运行因 `TIME_LIMIT_REACHED` 停止，未达到 `FRONTIER_EXHAUSTED → RETURN_SUCCEEDED`。

## 证据链

1. Goal 1 与 Goal 2 都有接受、反馈、速度和里程计证据；Goal 2 最后反馈距离约 0.177 m，`recoveries=0`。
2. Goal 2 终态为 CANCELED，且终态前发生了近目标完成判定；因此不能将该 CANCELED 直接解释成导航故障。
3. Goal 2 终态后出现 D4—D9。D4、D6、D8、D9 是 Currency/输入刷新失效；D5、D7 是可恢复 raw-cost 变化导致的 action-failure 结果。
4. D3 的 trace 明确包含 Phase 2 查询并使用 `WORKING rev3`；因此 Ours 方法确实参与，不能仅以最终未完成否定参与性。
5. D9 之后没有 D10、没有 Goal 3，也没有 Explorer 状态导出能区分恢复定时器未触发、`try_send_next_goal()` 早退、地图/TF/costmap 门禁或无合法候选。
6. 运行直到超时，Stop、Oracle cleanup 与 observer flush 均确认。

## 诊断边界

`stall_proxy_events.jsonl` 不存在，晚期 costmap 只有早期两条快照，截图也未提供可验证的 Run ID。故本报告不制造 Nav2 stall 事件、不把缺失记录当作零值，也不把 D9 后的具体内部子状态伪装成已证实事实。
