# TAG_CH2-E2-BOOKSTORE-P02-P03-NAV-DECISION-LATENCY-FORENSIC

## 状态

`PARTIAL_COMPLETE_EVIDENCE_LIMITED`（离线取证完成，等待 GPT 审查）。本轮没有启动 Docker/ROS/Gazebo、Explorer 或任何 Action，也没有修改生产代码。

## 证据范围与时间口径

分析只读使用已完成的 P01/P02/P03 episode 原始证据，原件位于证据仓库的 `bookstore_three_mode_pilot_execution_20261206/`。NavigateToPose 执行时长和探索边界差值使用 ROS 仿真时间；wall epoch 和 monotonic 时间只保留为身份/顺序信息，未跨域相减。完整来源 SHA-256 见 `source_manifest.json` 与 `SHA256SUMS.txt`。

## 主要结果

| 运行 | 探索区间 (sim s) | NavigateToPose | 结果 | 结论 |
|---|---:|---:|---|---|
| P01 Original R2 | 32.75–270.92 (238.17) | 12（10 SUCCESS、2 ABORTED） | RETURN SUCCESS | 基准完成 |
| P02 Heuristic | 未达到 FRONTIER_EXHAUSTED | 10（5 SUCCESS、4 ABORTED、1 CANCELED） | 有界停止 | `REPEATED_LOCAL_NAV_FAILURE_SUPPORTED`；目标几何因果 `NOT_VERIFIED` |
| P03 Ours | 27.07–747.27 (720.20) | 9（7 SUCCESS、2 ABORTED，含返航） | RETURN SUCCESS | `NAVIGATION_EXECUTION_DOMINANT` |

P03 的 11 条决策记录来自生产 `decision_N.json` 及 `decision_N_traces.json`，汇总为 15 次 planner submission、14 次 trusted admission、13 次矩阵更新、3 次 baseline fallback、5 次最终工作矩阵决策。记录没有统一的 request/preparation/sensitivity/DP 绝对时间戳，因此这些细分延迟为 `NOT_VERIFIED`。

P03 最长两个“暂停”实际是活动导航执行：dispatch 7 为 130.20–438.35 s（308.15 s），dispatch 8 为 438.65–746.95 s（308.30 s），两者均 ABORTED，且 benchmark/controller 日志重复出现 `Failed to make progress`、Spin/BackUp 恢复。真正的终态后间隔只有约 1.95 s 和 1.86 s，不能归因于 planner/DP。

P01 与 P03 探索时长差为 482.03 s，现有证据支持主要由两次约 308 s 的失败导航执行及恢复循环造成；不能将剩余部分无证据地归因于决策计算。

## P02 四次 ABORTED

四个不同 UUID 的 dispatch 6–9 均在约同一 odom 位置终止，里程约 0.342 m、0 m、0 m、0.005 m；日志存在重复 controller progress failure 和恢复动作。由此支持“重复局部导航失败”，但原始 Action 状态没有目标 pose，且未保存完整 `odom→map` TF，因此地图目标坐标、目标几何不合法及截图对应目标均为 `NOT_VERIFIED`。

## 返航与运行次数

返航时序见 `return_navigation_timeline.csv`；P01 返航执行时长为 14.32 sim s（270.93–285.25），P03 为 25.17 sim s（747.28–772.45），两者 frontier exhausted 后约 0.01 s 开始执行。运行计数见 `pilot_run_count_audit.json`：P01_ORIGINAL 是有 benchmark process identity 但 `start_request_state=NOT_SENT` 的失败预启动尝试，不计为有效 Explorer episode；P01_ORIGINAL_R2、P02_HEURISTIC、P03_OURS 为三次有效 pilot 尝试。本轮取证新增 ROS/Action 次数均为 0。

## 进程存活证据边界

P02 的 `benchmark_process_identity.json` 只能证明 runner 记录了 benchmark 进程组身份；现有原始证据没有在四次 ABORTED 的终点提供 Fixed Map Source 和 Planner 两个具体进程的独立存活快照。日志能证明 Nav2 controller/recovery 在失败期间输出过活动记录，但不能据此证明失败时 Fixed Map Source 仍存活或 Planner 在对应终点仍存活。因此两项均记为 `NOT_VERIFIED`，未用推测补齐。

## 证据位置

完整离线证据目录：
`/home/robot/TAG_CH2_E2_RUNTIME_RECOVERY_AND_FULL_EXPLORATION_20261130_EVIDENCE_REPO/bookstore_p02_p03_nav_decision_latency_forensic_20261206/`

包括 31 行三模式导航时间线、P02 ABORTED CSV/报告/odom 诊断图、P03 11 条决策 CSV/审计记录/长暂停 CSV、时间分解 CSV/PNG、返航 CSV、运行次数审计、原始日志摘录、来源清单和离线验证结果。目标地图坐标和截图原件若不存在均明确保留为 `NOT_VERIFIED`/缺失，不用派生值补齐。

## 结论与限制

本轮完成可复核的 P02/P03 导航—决策延迟离线取证，但不具备完整目标地图位姿、odom→map TF 或决策阶段绝对时间，因此状态不是完整无条件验收。没有证据要求修改算法；进入 Corridor 或新的真实实验前应先由 GPT 审查本证据边界。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`（本轮新增分析脚本、结构化结果和报告均纳入本次显式提交；原始 ROS 日志/MCAP/大型部署产物留在证据仓库外并以 SHA-256 记录）。

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`（仅对实际生产日志和离线派生统计作声明；未将缺失目标坐标或未测得决策耗时标记为 PASS）。
