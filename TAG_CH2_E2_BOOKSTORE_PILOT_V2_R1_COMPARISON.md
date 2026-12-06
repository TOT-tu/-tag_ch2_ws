# Bookstore Pilot V2-R1 comparison

这不是统计实验，只是同版本、单次、受控工程 Pilot。P01 与 P02 完成自然前沿
耗尽和返航；P03 在时间上限前未完成探索，不能据此宣称 Ours 优于或劣于其他方法。

| 维度 | Original | Heuristic | Ours |
|---|---:|---:|---:|
| NavigateToPose | 8 | 9 | 10 |
| 成功终态 | 7 | 6 | 8 |
| Planner 查询 | 0 | 0 | 17 |
| 矩阵更新 | 0 | 0 | 12 |
| 前沿耗尽 | 是 | 是 | 否（TIME_LIMIT） |
| 返航成功 | 是 | 是 | 否 |

P02 的 fallback 是零查询配置的预期路径；P03 的在线决策受 raw Costmap 变化触发
硬失效，随后执行 baseline fallback/无候选路径。导航差异同时受到目标选择、地图
变化、控制器恢复和查询生命周期影响，不能归因于统一 Nav2 参数或单一算法机制。

结论：`P01/P02` 为可信工程运行样本，`P03` 为可信但未完成的真实失败样本；不
授予论文正式 episode、覆盖率资格或进入 Corridor Pilot 的条件。
