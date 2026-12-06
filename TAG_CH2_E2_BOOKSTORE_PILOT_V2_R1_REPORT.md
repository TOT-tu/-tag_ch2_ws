# TAG_CH2-E2-BOOKSTORE-PILOT-V2-R1

状态：`COMPLETE_PENDING_GPT_REVIEW`

本轮在阶段A `DEPLOYMENT_PREFLIGHT_FULL_PASS` 后，按固定顺序完成了三次独立
Bookstore 工程 Pilot。P01 启动前有两次未进入 Bookstore 的基础设施阻断（证据
根目录预创建、非法 ROS_DOMAIN_ID=234），均无 Explorer Start/Action；修复后以
同一 P01 Run ID 完成一次有效生产运行。它们不计入三模式统计，也未自动重试
已开始的模式。

| 模式 | Bookstore | Explorer Start | NavigateToPose | 终态 | 探索/返航 | 清理 |
|---|---:|---:|---:|---|---|---|
| P01 Original | 1 | 1 | 8 | 7×SUCCEEDED, 1×status 6 | FRONTIER_EXHAUSTED / RETURN_SUCCEEDED | PASS |
| P02 Heuristic | 1 | 1 | 9 | 6×SUCCEEDED, 3×status 6 | FRONTIER_EXHAUSTED / RETURN_SUCCEEDED | PASS |
| P03 Ours | 1 | 1 | 10 | 8×SUCCEEDED, 1×CANCELED(status 5), 1×status 6 | TIME_LIMIT_REACHED；未完成返航 | PASS |

P02 的 `query_budget=0`，实际生产决策均为 fallback/无查询路径；没有规划
Action。P03 的 `query_budget=3`，记录了真实 B3 Planner 提交、Admission、工作
矩阵更新和 `POST_QUERY_CURRENCY_CHECK` 硬失效；统计为 17 次 Planner 提交、
15 次 trusted planning/admission 相关结果、12 次矩阵更新。后续包含
`BASELINE_FALLBACK_SELECTED` 与 `NO_QUERY_CANDIDATE`，不能将其描述为三次
成功在线精化。

三次运行都使用相同 Debug overlay、镜像、Explorer revision、RMW
`rmw_fastrtps_cpp` 和独立证据目录；每次 G8 清理角色均为 CONFIRMED。P03 的
有界结束由 `TIME_LIMIT_REACHED` 触发，停止时在途导航以可追溯终态结束/取消，
不再补跑。

真实证据：Evidence 仓库 `bookstore_pilot_v2_r1_20261206/`；大日志和地图留在
仓库外，仅提交小型结构化证据及审查包。严格论文 episode、覆盖率和统计显著性
均未授予，本轮只是工程 Pilot。

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`
