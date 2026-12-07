# TAG_CH2-E2-HEURISTIC-BOOKSTORE-B1-ENGINEERING-PILOT

状态：`PILOT_FAILED / DIAGNOSIS_COMPLETED`

本轮按合同只启动了一次 Bookstore。Benchmark 和 Persistent Readiness 成功，但 Explorer 在 Start 前因参数类型错误退出；未发送 Explorer Start，未提交任何 NavigateToPose 或 ComputePathToPose 请求，未进行第二次启动或补跑。

## 冻结身份与环境

| 项目 | 实际值 |
|---|---|
| Runtime Algorithm source | `b23e2bb377f5574ac4cc849f8bb7830254e36744` |
| Runtime Explorer source | `cecd7b18b7c63215dabb4aa6f70f1bc81e2e29af` |
| B0 deployment | `/home/robot/TAG_CH2_E2_HEURISTIC_BOOKSTORE_B0_20261207_BUILD/install` |
| Image / ID | `autonomous-exploration-benchmark:jazzy-harmonic` / `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59` |
| ROS / ACTUAL_RMW | Jazzy / `rmw_fastrtps_cpp` |
| Runtime | `runc`, `bridge`, 1 GiB shm |
| Display | host `xdpyinfo` PASS；container `glxinfo -B` PASS；renderer Mesa llvmpipe |
| ROS domain | `221`；启动前节点列表为空 |
| Run ID / Episode ID | `20261207203854` / `20261207203854` |

正式运行使用独立完整 Git clone 的 Algorithm `b23e2bb...`，不是报告提交 `69e48bf...`；Explorer 使用 `cecd7b...` checkout。B0 Manifest、关键产物和 Node Library 身份在容器内验证通过。

## 实际生产调用

唯一正式调用链：

```text
capture_e2_runner.py -> run_e2_experiment.sh --real-execution-authorized
  -> run_e1_online.sh -> /opt/benchmark_ws/launch.sh bookstore
```

资源上限为 `duration=1200s`、E2 wall-time `1800s`、Capture `2100s`，Lifecycle gate 为 `persistent`。运行容器 pre-start/post-exit inspect、Runtime Fingerprint、完整日志和证据 SHA 保存在：

`/home/robot/TAG_CH2_E2_HEURISTIC_BOOKSTORE_B1_20261207_EVIDENCE/`

## G0—G8 状态

| Gate | 状态 | 实际证据 |
|---|---|---|
| G0 合同/历史环境/唯一身份 | PASS | Run ID 原子登记；环境对照；启动前域内节点为空 |
| G1 图形/Docker | PASS | host `xdpyinfo`、container `glxinfo -B`；Xauthority 只读、socket、bridge、1 GiB shm 均核对 |
| G2 源码/部署身份 | PARTIAL | Manifest、prefix 和启动命令身份 PASS；Explorer 进程在加载身份前崩溃，实际 loaded library 未能在线回读 |
| G3 Bookstore 启动 | PASS | Benchmark 启动一次，原始 `benchmark.log` 已保存 |
| G4 Persistent Readiness | PASS | 首次与稳定复查均 PASS；Persistent validation PASS |
| G5 Explorer/Algorithm/Collector | FAIL | Algorithm 节点 ready 且参数部分回读成功；Explorer 启动参数类型错误退出，Collector 未进入 READY |
| G6 Explorer Start | NOT_RUN | `start_request_state=NOT_SENT`；没有 Start 请求 |
| G7 Pilot 运行监测 | NOT_RUN | 未进入探索阶段；决策、导航、返航均未发生 |
| G8 Stop/清理 | PARTIAL | E1 定向清理执行；post-run 进程计数和 Docker 删除为 0；E1 对未完成启动角色保留身份缺失记录 |

## 首个故障与诊断

`frontier_explorer.log` 原始错误为：

```text
parameter 'episode_boundary_episode_id' has invalid type:
Wrong parameter type, parameter {episode_boundary_episode_id} is of type {string}, setting it to {integer} is not allowed.
```

E1 将数字 Run ID 直接作为 `episode_boundary_episode_id:="${RUN_ID}"` 传入 ROS launch；当前 launch 参数解析为 integer，而 Explorer 参数声明要求 string。Explorer 随后 `SIGABRT` 退出，导致 E1 固定 node uniqueness gate 等待。Algorithm 日志显示其正常启动并嵌入 `b23e2bb...`，但没有机会进入正式决策。

本轮未修改生产代码、Runner、实验配置或算法；合同禁止故障后修复并重启，因此没有第二次 Bookstore。

## Heuristic 参数与行为

Algorithm 在线节点实际回读：`query_budget=0`、`max_candidates=12`、`planning_horizon=8`、`dp_budget=32`、`phase1_alpha=0.4`。Explorer 的 strategy、legacy、baseline fallback 等运行时参数因节点在回读前崩溃，整体记为 `NOT_VERIFIED`；B0 静态 YAML/default 检查不能替代本轮回读。

因此：在线决策、Currency 恢复、Preemption、Blocked Goal、Escape、自然前沿耗尽、返航均为 `NOT_RUN`；额外 ComputePathToPose 提交数为 `0`（仅 readiness 可用性检查，未提交目标）；NavigateToPose 提交数为 `0`。

## 清理与安全终态

E1 清理摘要记录 `start_request_state=NOT_SENT`；`oracle_cleanup_status.json` 为 `ORACLE_IDLE_CONFIRMED`。独立 post-run 检查为：

```text
gzserver=0, gzclient=0, gazebo=0, frontier_explorer=0,
tag_ch2_online_decision_node=0, metrics_collector=0, Docker container=removed
```

环境没有残留；但 E1 内部清理验证对未能完成身份捕获的 Explorer/Algorithm/Collector 角色标记身份缺失，不能把清理证据写成完整 `PASS`。

## 工程 Pilot 验收

| 项目 | 状态 |
|---|---|
| Bookstore 启动 | PASS，一次 |
| Persistent Readiness | PASS，首次及稳定复查 |
| Explorer Start | NOT_SENT |
| Heuristic 实际参数 | PARTIAL；Algorithm 参数 PASS，Explorer 参数 NOT_VERIFIED |
| Heuristic 零查询 | NOT_RUN；无决策阶段 |
| 在线连续决策 / 真实导航 | NOT_RUN |
| 自然前沿耗尽 / 成功返航 | NOT_RUN |
| Action 终态 | NOT_APPLICABLE；无 Action 提交 |
| 应用层 Stop | NOT_SENT；Start 未确认 |
| 环境清理 | 独立进程/容器检查 PASS；E1 角色证据 PARTIAL |
| 完整工程 Pilot 合同 | FAIL |

本轮不是 `FULL_EXPLORATION_COMPLETED`，也不是论文统计样本。由于故障原因已由原始 Explorer 日志明确诊断，最终状态为 `PILOT_FAILED / DIAGNOSIS_COMPLETED`，而不是安全终态不明或清理未确认。

## 交付自审

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：正式入口、配置、验证器和源码均来自冻结 Git checkout；镜像、B0 install、Benchmark overlay 和外部证据路径已记录。

`CORE_READINESS_EVIDENCE_COMPLETE: PASS`：G0—G4 的核心 readiness、身份、原始日志和稳定复查证据可读、可哈希。

`FULL_DIAGNOSTIC_EVIDENCE_COMPLETE: PARTIAL`：Explorer 未完成启动，部分 E1 进程身份未产生；缺失项已登记，未被伪造。

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`：报告严格区分真实运行、未运行、部分证据和失败原因，没有将 Readiness 或构建结果扩大为探索成功。

后续如需修复数字 Episode ID 的参数类型问题，必须另行授权新的代码修复任务和新的真实运行合同；本任务不自动进入 B1 重试、Ours 或下一阶段。
