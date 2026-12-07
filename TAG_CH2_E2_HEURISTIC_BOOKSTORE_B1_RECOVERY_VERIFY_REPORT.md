# TAG_CH2-E2-HEURISTIC-BOOKSTORE-B1-RECOVERY-VERIFY

状态：`PILOT_FAILED / DIAGNOSIS_COMPLETED`

本轮真实 Heuristic Bookstore Pilot 未达到 `FULL_EXPLORATION_COMPLETED`。一次独立 Bookstore 环境成功启动并通过 Persistent readiness 与 10 秒稳定复查；唯一 Explorer Start 已确认，随后发生 6 次 Decision 请求、3 次 NavigateToPose（全部 CANCELED），0 次额外 `ComputePathToPose`。运行在连续 Currency invalidation 后触发 `EXPLORATION_RECOVERY_EXHAUSTED:NONREFRESH_FAILURE_LIMIT`，没有自然前沿耗尽或返航。

## 1. 冻结身份与证据

| 项目 | 实际值 |
|---|---|
| Algorithm checkout / build | `976fca0a36a6dc6cd9690be37d7413c8bc7ac750` |
| Explorer checkout / build | `d64f6aa5ca7367c389d67b7187360ec72375b604` |
| Docker image / ID | `autonomous-exploration-benchmark:jazzy-harmonic` / `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59` |
| Build | Jazzy Debug, `BUILD_TESTING=ON`, `NDEBUG` 未定义 |
| Deployment Manifest SHA-256 | `81351486dc835845c6bb8f69e75d05cbdb6d4166db4d924e62be35a6c9a95d8a` |
| Actual RMW | `rmw_fastrtps_cpp`，容器内直接查询 |
| Runtime | `runc` / `bridge` / 1 GiB shm |
| ROS domain | `221`，启动前无节点 |
| Run ID / Episode ID | `20261208000201` / `20261208000201` |
| Evidence root | `/home/robot/TAG_CH2_E2_HEURISTIC_BOOKSTORE_B1_RECOVERY_VERIFY_20261208_EVIDENCE_PARENT/20261208000201/` |

部署 Manifest 已由生产 `runtime_guards.py validate-manifest` 返回 `MANIFEST_VALID`。运行日志中的 Algorithm build revision 为 `976fca...`，Explorer candidate export source revision 为 `d64f6aa...`；没有使用历史 `cecd7b18...` 作为生产身份。

## 2. G0—G8 门禁

| Gate | 状态 | 实际证据 |
|---|---|---|
| G0 环境/身份/唯一性 | PASS | 镜像 ID、源码 SHA、RMW、domain 221、无残留进程与唯一 Run ID 已核对 |
| G1 图形/Docker | PASS | host `xdpyinfo` 返回 0；Xauthority 只读挂载；runc/bridge/1 GiB shm；无 headless/offscreen |
| G2 Debug 部署/Manifest | PARTIAL | 构建与 Manifest PASS；Path 3/3、Adapter 4/5；确定性 ROS 测试因测试文件硬编码旧 `cecd7b18...` 失败，未用旧 SHA 绕过 |
| G3 Bookstore 启动 | PASS | 仅 1 次独立环境启动，benchmark 原始日志已保存 |
| G4 Persistent readiness | PASS | Persistent GetState 首次 PASS，随后稳定复查 PASS；LaserScan、SLAM、地图、TF、Nav2 lifecycle、costmap 和 Actions 可用 |
| G5 唯一 Explorer/Algorithm/Collector | PASS | 唯一进程；参数进入生产命令；Collector `ready=true`、episode identity 与 sim clock/odometry/event subscription 均 ready |
| G6 Explorer Start | PASS | `explorer_start.log` 返回 `accepted=true`，本轮仅 1 次确认 Start |
| G7 Heuristic 探索 | FAIL | 6 requests、3 NavigateToPose、0 extra planner query；连续 Currency invalidation 后 recovery exhaustion，无自然完成/返航 |
| G8 Stop/Cleanup | PARTIAL | Control Service 外部 STOP 与 IDLE confirmed；Oracle、7 个角色进程和容器定向清理 confirmed；但 E1 monitor 未生成 stop trigger，E1 summary 保留 application stop unconfirmed |

Preflight 使用独立身份 `20261208000102`，完整 `Capture → E2 → E1` 链返回 PASS，`runtime_started=false`、Explorer Start=0、Action=0。更早的 `20261208000101` 只因容器工作目录错误在导入阶段失败，原始证据保留，不计 Bookstore 启动。

## 3. Decision、Currency 与导航证据

| 指标 | 结果 |
|---|---:|
| Decision request/result | 6 / 6 |
| Candidate batch / freeze identity | 批次 1—6、freeze 1—6 均有记录 |
| TAG_CH2 extra ComputePathToPose | 0 |
| NavigateToPose submissions | 3 |
| SUCCEEDED / CANCELED / ABORTED | 0 / 3 / 0 |
| Baseline fallback | 0；`baseline_fallback=false`，但零查询导致选择状态为 `QUERY_BUDGET_EXHAUSTED` |
| Currency refresh success | 0 |
| Recovery exhaustion | 1，`NONREFRESH_FAILURE_LIMIT` |

真实日志时间线为：

1. Decision 1、2、4 以 `submitted_q=0` 产生选择并派发目标；三次 NavigateToPose 终态均为 Action status `5`（CANCELED）。
2. Decision 3、5 在 `INITIAL_FREEZE_ACQUIRE` 观察到 `NONRECOVERABLE_CURRENCY_INVALIDATION`，均包含 `raw_cost_changed`，Decision 5 还包含 `geometry_incompatible`。
3. Decision 6 在 `INITIAL_FREEZE_ACQUIRE` 观察到 `RECOVERABLE_RAW_COST_CHANGE`，随后日志明确记录 `navigation opportunity 1 exhausted bounded recovery decision attempts (EXPLORATION_RECOVERY_EXHAUSTED:NONREFRESH_FAILURE_LIMIT)`。
4. 所有 Decision trace 的 query list 均为空，未发生 TAG_CH2 额外 Planner 查询。

本轮未观察到自然前沿耗尽、返航 Goal、Preemption 的可信终态链、Blocked Goal 或 Escape；这些项目不是“没有问题”而是本轮没有进入对应完整生命周期，记为 `NOT_OBSERVED`。

## 4. 首个失败与 Runner 收尾诊断

探索机制的首个实质失败是连续 Currency invalidation 后的 bounded recovery exhaustion，类别不是时间预算、全局预算或自然 frontier exhaustion。该失败发生在已确认 Start 之后；已保存 Decision 1—6、trace、Explorer 原始日志、Collector 原始输出和 Action terminal status。

同时确认一个独立的 Runner 收尾缺陷：`scripts/e1/monitor_e1_runtime.py` 的耗尽正则在标记前有括号时没有匹配真实日志中的 `(...EXPLORATION_RECOVERY_EXHAUSTED:...)`，因此未生成 `runtime_stop_trigger.json`，继续等待 1200 秒。随后通过本会话 Control Service 发送 STOP，服务返回 `accepted=true` 且 `IDLE_CONFIRMED`；再使用捕获的 E1 PID/PGID/start_ticks 进行定向终止，E1 trap 完成其余进程清理。不得把这个外部安全收尾重新解释为 E1 自身已完整确认。

E1 cleanup 摘要实际为 `application_stop=APPLICATION_STOP_UNCONFIRMED`、`oracle_cleanup=CONFIRMED`、7 个角色 `CONFIRMED`；`oracle_cleanup_status.json` 为 `ORACLE_IDLE_CONFIRMED`；容器删除后 inspect 不存在，宿主残留 Gazebo/Explorer/Algorithm 为 0。

## 5. 验收矩阵

| ID | 状态 | 证据 |
|---|---|---|
| V1 | PASS | 两仓冻结完整 SHA 与远端一致 |
| V2 | PARTIAL | Debug 构建与 Manifest 匹配；一项冻结确定性测试因旧 SHA 硬编码失败 |
| V3 | PASS | Preflight `20261208000102` |
| V4 | PASS | Bookstore benchmark 启动 1 次 |
| V5 | PASS | Persistent readiness + 10 秒稳定复查 |
| V6 | PASS | 唯一 Explorer/Algorithm/Collector，运行身份和 Collector ready |
| V7 | PASS | Collector ready，episode identity 为字符串并与边界 ID 一致 |
| V8 | PASS | 唯一 Start accepted |
| V9 | PASS | 6 次生产 Decision，0 额外 Planner query |
| V10 | FAIL | Currency invalidation 后恢复耗尽，未形成可持续恢复闭环 |
| V11 | PARTIAL | 3 个 NavigateToPose 均有 UUID、dispatch、terminal status；均 CANCELED，无成功导航 |
| V12 | NOT_OBSERVED | 没有进入可可信判定的 Preemption/Blocked/Escape 专项事件 |
| V13 | NOT_RUN | 无自然 frontier exhaustion |
| V14 | NOT_RUN | 无返航 Goal |
| V15 | PARTIAL | 外部 Control STOP 与 Explorer IDLE confirmed；E1 自身字段未确认 |
| V16 | PARTIAL | E1 进程角色清理记录完整，但 stop trigger/termination 字段缺失 |
| V17 | PASS | 定向进程清理、容器删除后检查通过 |
| V18 | PASS | Preflight、Bookstore、Start、Action、失败原因、清理和预算均有记录 |
| V19 | NOT_APPLICABLE | 未完成完整探索，不生成成功运行参考 |
| V20 | PASS | 报告、JSON、Manifest SHA 和外部证据索引可核查 |

`CORE_READINESS_EVIDENCE_COMPLETE: PASS`

`FULL_DIAGNOSTIC_EVIDENCE_COMPLETE: PARTIAL`（缺失 `runtime_stop_trigger.json`，E1 application stop 字段未确认；缺失项未被伪造）

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：本轮报告使用的正式入口、配置和验证器来自冻结 Git checkout；构建/install、Docker、Benchmark 和大规模原始 ROS 日志保留在仓库外并记录身份。

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`：失败、未运行、部分证据和外部 Stop 均按实际范围报告，没有把退出码、readiness 或部分导航证据扩大为完整探索成功。

## 6. 预算与下一步边界

| 项目 | 消耗 |
|---|---:|
| 独立 Bookstore 环境启动 | 1 / 3 |
| 已确认 Explorer Start | 1 / 2 |
| Ours / Original / 论文正式 Episode | 0 |

不执行第二次 Bookstore：当前运行已经给出真实、可定位的 Currency recovery exhaustion；继续运行需要修改 Currency/恢复语义或在未修复 Runner 收尾缺陷下重试，超出本轮可安全自主扩展范围。建议下一任务先修正 monitor 耗尽识别和 E1 Stop 证据一致性，再由 GPT 审查是否允许新的真实复测；不得在本报告基础上直接进入 Ours、Original 或论文统计。
