# TAG_CH2-V4-EXTRA-BOOKSTORE-EXPLORATION-86206

## 交付状态

`INCOMPLETE`（本次额外探索已按用户明确要求启动并完成清理，但未自然探索完成；本报告和证据索引已完成 Git 交付）。

- `REAL_EXPLORATION_ENTERED: PASS`
- `CONTINUITY_PASS: PARTIAL`：同一 Episode 派发并执行了两个探索目标
- `FULL_EXPLORATION_COMPLETED: FAIL`
- `EVIDENCE_DEGRADED: NO`：已产生的运行证据状态为 `EVIDENCE_COMPLETE`
- `METRIC_ADMISSION: NOT_GRANTED`：缺少 `FRONTIER_EXHAUSTED → RETURN_SUCCEEDED` 完整终态

本次不是对上一次 `86204` 的覆盖，也不是新的正式论文样本。未重新启动第三次探索。

大型原始证据保留在：

`/home/robot/TAG_CH2_V4_BOOKSTORE_JSON_MONITOR_FALLBACK_20261216/attempt_04`

## 1. 运行身份

| 项目 | 实际值 |
| --- | --- |
| Algorithm 运行二进制 | `f0879065c7c18ff482976bac27825d9b7481f9c6` |
| Explorer 运行二进制 | `79c63e292b2ed5022b680c7233f7b2c705d1d4d4` |
| 算法 | `FULL_PLANCOST_DA_DIRECTION_V1` |
| 场景/起点 | Bookstore / S0 |
| Run ID | `86206` |
| Episode ID | `CH2_FORMAL_FULL_PLANCOST_DA_DIRECTION_V1_S0_86206` |
| Docker image | `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59` |
| RMW | `rmw_fastrtps_cpp`（运行环境继承已验证配置） |
| ROS_DOMAIN_ID | `223` |

本次运行使用了部署对应的 Algorithm 源码自包含克隆，以满足容器内 Git 身份检查；没有修改算法、导航参数或部署二进制。

## 2. 启动前尝试和唯一 Start

### `attempt_03`：Start 前失败

`attempt_03` 通过静态门禁并完成容器图形预检，但 E1 在 Start 前拒绝：第一次使用的共享 Git clone 在容器内无法解析宿主机 alternates，导致 `algorithm checkout has tracked production changes`。没有 Gazebo Episode、Explorer Start、Action 或地图数据。该证据保留，不作为成功运行。

### `attempt_04`：唯一实际探索

- 静态门禁：`PASS_STATIC`
- Persistent lifecycle gate：`PASS`
- 参数回读：`PASS`
- Start 前门禁：`PASS`，`start_authorized=true`
- Explorer Start：`1` 次，已确认送达并接受
- 第二次 Start：`0`

## 3. 实际过程

原始 Explorer 日志显示：

```text
EXPLORATION_STARTED
  → dispatch_id=1，Goal accepted，NavigateToPose terminal_status=5 (CANCELED)
  → dispatch_id=2，Goal accepted，NavigateToPose terminal_status=5 (CANCELED)
  → 两次非刷新恢复失败
  → EXPLORATION_RECOVERY_EXHAUSTED:NONREFRESH_FAILURE_LIMIT
  → STOP / IDLE / CLEANUP
```

目标详情：

| dispatch | goal UUID | 接受 | 终态 | 结果 |
| ---: | --- | --- | --- | --- |
| 1 | `7359a0f78977d715d791118975f48817` | 是 | `CANCELED(5)` | 同一 Episode 首目标 |
| 2 | `46b7d2298253a2127b76267a4d03c356` | 是 | `CANCELED(5)` | 同一 Episode 后续目标 |

首个目标结束后，Explorer 没有重新 Start，而是继续在同一 Session 内完成了第二次决策和派发。之后在 navigation opportunity 3 上达到 `NONREFRESH_FAILURE_LIMIT`，主动结束探索。

## 4. 失败原因和证据结论

本次直接终止原因不是 JSON 监测故障，也不是进程清理失败，而是 Explorer 的有界恢复策略：

```text
EXPLORATION_RECOVERY_EXHAUSTED:NONREFRESH_FAILURE_LIMIT
nonrefresh_failure_count=2
```

因此没有观察到：

- `FRONTIER_EXHAUSTED`
- `RETURN_SUCCEEDED`
- 返航 Goal
- 完整探索指标准入

最终运行证据为 `EVIDENCE_COMPLETE`，但 `episode_metric_admission.json` 为 `NOT_ADMITTED`，原因包括边界事件不完整、返航身份无效和 runner 非零退出。不能把两个已派发目标写成完整探索成功。

## 5. 地图和覆盖证据

本次没有形成完整 Episode 的最终地图序列，但形成了早期地图快照和覆盖诊断：

- `first_after_start` 与 `cleanup_final` 快照存在
- 覆盖评估：`MAP_METRIC_COMPUTED`
- 固定 ROI 诊断覆盖率：`36.43718397510696%`
- 该指标仅是固定 ROI 与显式 TF 注册下的诊断几何证据，不是绝对世界真值覆盖率

由于本次在早期恢复耗尽，不能用该覆盖率与上次完整运行的地图或覆盖率直接比较性能。

## 6. Stop、清理和证据完整性

清理结果：

- `application_stop=CONFIRMED`
- `oracle_cleanup=CONFIRMED`
- Explorer、launch、benchmark、metrics collector、nav observer、control session、Tag 节点：全部 `CONFIRMED`
- nav observer flush：`CONFIRMED`
- `critical_evidence_index.json`：`missing_required_files=[]`
- 当前主机无残留 Gazebo、Explorer、Tag 或 observer 进程

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：本次只新增报告和小型证据索引；运行依赖的生产源码、脚本、配置和测试均已在既有任务提交中跟踪。本次没有把大型 ROS/Gazebo 原始日志加入 Git。

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`：本报告明确把探索结果标为 `INCOMPLETE`/`NOT_ADMITTED`，没有把 Start 成功、目标派发或局部地图覆盖误写成完整探索成功。

## 7. 交付文件

- `TAG_CH2_V4_EXTRA_BOOKSTORE_EXPLORATION_86206_REPORT.md`
- `TAG_CH2_V4_EXTRA_BOOKSTORE_EXPLORATION_86206_REPORT.json`
- `TAG_CH2_V4_EXTRA_BOOKSTORE_EXPLORATION_86206_EVIDENCE_INDEX.json`

本次额外运行到此停止，不再自动重启或补跑。
