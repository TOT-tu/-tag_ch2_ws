# TAG_CH2-E2-HEURISTIC-BOOKSTORE-POST-PREEMPTION-VERIFY

状态：`INCOMPLETE（真实运行成功，但 Start 前参数回读时序未被证实；尚未正式交付）`

本轮唯一真实 Heuristic Bookstore 已完成自然前沿耗尽和成功返航：`FRONTIER_EXHAUSTED`，Return-to-Start Goal `2393d4cbeccbf63e2a7e1274bfb8080d` 为 `SUCCEEDED`。Application Stop、Oracle cleanup、进程定向清理和 Observer flush 均确认。未执行重启、重发 Start、Ours、Original 或正式论文统计 Episode。

参数审计通过正式 ROS 参数接口且实际值全部匹配冻结配置，但完整回读写入发生在唯一 Start 之后；因此 G2 保持 `PARTIAL/NOT_VERIFIED`，不将本任务标记为无条件 COMPLETE。

## 身份与证据

- Run/Episode：`TAG_CH2-E2-HEURISTIC-BOOKSTORE-POST-PREEMPTION-20261208-01`
- Algorithm：`cfcacf97da2392aef3753bb04bd26355413e0d25`
- Explorer：`afb52e1cac7e3374589ba6c2ae09d2201c6feade`
- Image：`autonomous-exploration-benchmark:jazzy-harmonic` / `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`
- ROS Domain：`222`；启动前探针为零节点、无 `/clock`、无 Action
- lifecycle：`persistent`，首次与稳定 readiness PASS
- Observer：`status=PASS`，flush=True，truncated=False，dropped=0
- 原始证据：`/home/robot/TAG_CH2_E2_HEURISTIC_BOOKSTORE_POST_PREEMPTION_VERIFY_PARENT/formal-20261208-01/episode`

## 统计

| 指标 | 值 |
|---|---:|
| Decision Requests / Results | 13 / 13 |
| NavigateToPose | 9 |
| Frontier CANCELED | 8 |
| Return SUCCEEDED | 1 |
| Preemption cancel accepted | 8 |
| Preemption skipped | 13 |
| Input-refresh eligible | 2 |
| Planner queries | 0 |
| Explore distance | 32.20895081295693 m |
| Total distance | 44.615839746433366 m |

## 失败/非致命事件分类

本轮没有探索阻断失败：`NO_EXPLORATION_BLOCKING_FAILURE_OBSERVED`。前 8 个 Frontier Goal 均有 Explorer 日志中的 `PREEMPTION_EVALUATED`/`PREEMPTION_CANCEL_ACCEPTED` 和可信 `CANCELED` 终态；dispatch 1–7 的理由为接近目标，dispatch 8 为 global costmap blocked。取消后均继续形成新的 Decision/Goal，最终 `FRONTIER_EXHAUSTED` 并成功返航。Currency 共有 13 个 Decision，出现地图/代价变化及 2 个 Input Refresh eligible 观察，但未造成持续 liveness 阻断。

Observer 记录了 Action status/feedback、Odometry、三段速度链和 9 个 Costmap 快照，`truncated=false`、`dropped_count=0`、`invalid_message_count=0`。目标 pose 字段未由生产日志保存，反事实“不取消是否继续安全导航”保持 `NOT_VERIFIED`。

## 验收状态

| 项 | 状态 |
|---|---|
| G0/G1 | PASS |
| G2 | PARTIAL / NOT_VERIFIED（Start 前参数回读时序） |
| G3/G4/G5/G6 | PASS |
| G7-1..G7-7 | PASS_WITH_QUALIFICATIONS |
| G8 | PASS |
| D1..D8 | PASS_WITH_QUALIFICATIONS |
| ACCEPTANCE_EVIDENCE_INTEGRITY | FAIL_FOR_FULL_TASK_COMPLETION |

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS_WITH_REPORT_AND_DIAGNOSTIC_EVIDENCE_COMMITTED_AND_PUSHED`；提交：`d5939155980972db12dd0d5665514de03783e00d`，远端 `origin/main` 已核对一致。

下一步：不补跑本轮运行；先把参数回读改为 Start 前阻塞门禁并完成离线/受控测试，未来真实运行须由新合同授权。

## 逐项验收字段

机器可读的 `acceptance_matrix` 位于同名 Result JSON。关键未完成项：G2/G5 的 Start 前参数回读时序未证实；G7 的目标 pose 与部分请求/结果墙钟字段未由生产证据持久化；D7 已随本次证据提交并推送。

`FULL_EXPLORATION_COMPLETED=true` 描述真实运行结果；不改变任务级 `INCOMPLETE` 状态。
