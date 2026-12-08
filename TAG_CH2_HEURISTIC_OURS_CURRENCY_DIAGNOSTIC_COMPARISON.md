# Heuristic / Ours Currency 诊断对照

| 指标 | Heuristic 参考 | Ours 本次 Episode | 限制 |
|---|---|---|---|
| Algorithm SHA | cfcacf97da2392aef3753bb04bd26355413e0d25 | db45581382f2b6b29732f5d1fac92ff76339cd8d | 非配对运行 |
| Explorer SHA | afb52e1cac7e3374589ba6c2ae09d2201c6feade | afb52e1cac7e3374589ba6c2ae09d2201c6feade | 相同冻结 Explorer |
| 策略 | heuristic_dp | two_stage_ours | 方法不同 |
| 额外 Planner 查询 | 0 | 10 submissions | Ours 有额外查询 |
| 正式 Decision | 13 | 9 | 运行轨迹不同 |
| Nav goal | 9（含 Return） | 2 | Ours 未完成 |
| Currency 失效 | 历史报告摘要，未在本轮重读完整原件 | D4—D9 raw cost 变化标志 | Heuristic 原始 Currency 明细未重新取回 |
| 最终结果 | FRONTIER_EXHAUSTED + RETURN_SUCCEEDED | TIME_LIMIT_REACHED | 不能作性能结论 |

该对照只能提出诊断线索：Ours 的额外查询为冻结输入提供了更多变化机会；但地图更新历史、轨迹、目标、软件与证据资格并非严格配对，不能归因“Planner 查询导致失败”。
