# TAG_CH2-C4-1-C2-DIAG-1 诊断报告

## 1. 状态与边界

任务状态：`C4_1_C2_DIAG_1_ANALYSIS_COMPLETED`。

本阶段是对已结束 C4-1-C2 Batch 的只读诊断，不是生产修复阶段。没有启动 ROS、Nav2、Gazebo 或 Docker，没有发送 Action，没有创建新 Batch，没有修改原始 Batch、Context、Attempt、Audit、Execution Proof、C1 地图或 C++ Probe。

诊断对象：Problem `5eea582d2cba674b2832e1409d4923d867d9f60ec5f43313b83095b45dcb1126`，Context `5f5f310cfad96332f9153a6a06e6aa0b1decb73125935e1b82a49e7ec0bb93a0`，Batch `20c039c3-1675-4d82-8323-9870a85c4dfd`。

正式执行源码为 `e4848ae29cf0d8467b04e49ea1467204b0bedb63`；当前报告提交仅用于保存诊断，不用当前源码解释历史执行行为。原始证据目录为 `/home/robot/TAG_CH2_C4_1_C2_REAL_M3_VERIFY_20261122.BodIVW`，库存文件数 110，库存 JSON SHA-256 为 `082c91131369a372ae1ddac64a3bbaf06e512bf356aacb09ff23e64af37836d3`。

## 2. 原始证据保护

逐一重新计算库存中的 110 个文件：`110/110 PASS`，无缺失、无符号链接替代、无 SHA 或尺寸差异。诊断输出写入独立目录：`/home/robot/TAG_CH2_C4_1_C2_DIAG_1_VERIFY_20261122`。诊断过程中没有写入原始证据目录。D-T1 与 D-T9：PASS。

## 3. D1：第 6 条关系 Map publisher 诊断

### 3.1 已记录事实

第 1—5 条关系均有 `QUERY_INTENT → QUERY_SUBMISSION_OBSERVED → ATTEMPT_COMMITTED`，第 6 条只有 `QUERY_INTENT`，随后 `BATCH_STOPPED`。第 6 条 `2→1` 的 work 目录存在，但没有 Action submission、Execution Proof 或 committed attempt。

第 6 条 Python 预查询资格文件记录 `status=PASS`、一个 `/reference/fixed_map_source` publisher、`owned_processes_alive=true`，且 `get_costmap/clear/send_goal` 服务计数为 `1/1/1`。同一关系的 C++ Probe 审计记录：

```text
map_publishers=0
get_costmap_services=1
clear_services=1
send_goal_services=1
goal_sent=false
submission=NOT_SUBMITTED
effective_query_status=STALE
reason=controlled instance ownership is not unique
status=STOP_INVALID
```

因此，Python 和 Probe 的观测不是同一个快照：Python 预资格确认了唯一发布者，Probe 在消费 permit 前重新查询 ROS graph 时没有看到 Map publisher；其他三个服务仍可见。Probe 的安全门禁在 `tag_ch2_controlled_query_probe.cpp:231-247` 明确要求四类计数全部满足，不能把 0 当作合法状态。

### 3.2 生命周期证据与时间边界

- `baseline_capture.json` 的 `graph_before` 和 `graph_after` 均记录一个 `fixed_map_source` 发布者，且两个受控进程仍存活。
- 第 1—5 条关系的各自 Python 预资格均记录一个同 GID 的 `fixed_map_source` 发布者；第 6 条 Python 预资格同样如此。
- `map.log` 只有 `ROS_LOCALHOST_ONLY` 警告，没有异常、退出或崩溃记录。
- `planner.log` 记录第 1 条的 NavFn 终态和五次 Costmap clear；未记录 Map Source 异常退出。
- `cleanup_audit.json` 中 Map 进程的 `SIGTERM` 属于最终环境清理，不能反推第 6 条前已退出。
- 各 Probe 日志只保存 ROS 初始化警告，没有保存 Probe 启动时的 graph 时间戳。Ledger 也没有 wall/steady 时间字段。因此不能把 Python 和 C++ 的相对时间用不同进程的 monotonic 值直接相减。

可复核时间线和所有关系观测见外部 `relation_timeline.json`。未持久化的项目明确记为 `NOT_RECORDED`，不作推断。

### 3.3 根因分类

```text
MAP_PUBLISHER_ROOT_CAUSE=ROOT_CAUSE_NOT_DETERMINED
LEADING_HYPOTHESIS=DDS_DISCOVERY_TRANSIENT
```

DDS 发现瞬态是较合理假设：Python 预查询看到正确发布者，Probe 随后只看到 0 个发布者，而 Planner/Costmap 服务仍可发现；但没有 Probe graph 时间序列、发布者生命周期事件或 DDS 发现诊断，不能升级为 `DDS_DISCOVERY_TRANSIENT_CONFIRMED`。`MAP_SOURCE_EXIT_CONFIRMED` 和 `OTHER_CAUSE_CONFIRMED` 均没有直接证据。

### 3.4 最小修复建议

输出：`PROBE_FIX_RECOMMENDATION=TARGETED_FIX_REQUIRED`。

下一阶段应在 `ControlledPlannerEnvironment.run_prebound_controlled_query()` 的 Probe 启动/资格协调路径和 C++ `consume_permit()` 的边界处增加有限次数、有限总时长的 graph 确认观测：记录 Map publisher 数量、节点名/namespace/GID、服务计数和观测时间；只有重新观察到唯一正确 `fixed_map_source`，并重新通过 Planner ACTIVE、Costmap H0 检查，才允许消费 permit。等待必须有界，不能把 0 视为合法、跳过所有权检查、跳过 H0 或自动重发 Action。

需要重建 Probe 并更新二进制 SHA；需要一次新的、独立授权的真实验证。建议专项测试：

1. publisher 暂时不可见但服务可见：有界等待后安全 `STALE`，零 Action；
2. publisher 恢复且身份唯一：继续进入 H0，最多一次 Action；
3. 重复 publisher、错误 GID 或持续缺失：安全阻断；
4. 前五种 Action/恢复状态不改变。

本阶段不实施这些修改。

## 4. D2：`0→1` NO_VALID_PATH 诊断

原始 Audit 记录：`goal_accepted=true`、`goal_sent=true`、`raw_action_terminal=ABORTED`、`observed_planner_error_code=208`、`action_terminal_confirmed=true`、`path_point_count=0`、`H0 before=true`、两次恢复均 `equal_h0=true`。`scripts/c3/reference_data.py:84-98` 及 `batch_attempt_contract.py:408-411` 将 `ABORTED + 208 + confirmed cleanup` 映射为可信 `NO_VALID_PATH`；这不是第 6 条的资格阻断，也不是 timeout。

Request 使用 `GridBased`、`use_start=true`、`tolerance=0.5` 的受控配置：起点约为 `(-0.000911, 0.0)`，目标约为 `(2.069044, 1.321122)`，frame 为 `map`。受控 Costmap 几何为 `203×138`、分辨率 `0.05000000074505806`，起点栅格 `(24,25)` 值 `0`（FREE），目标栅格 `(65,51)` 值 `255`（UNKNOWN）；目标最近 FREE 栅格相距约 `0.05 m`，目标半径 `0.5 m` 邻域同时含 UNKNOWN 和 FREE。配置明确 `GridBased.allow_unknown=true`，因此不能把目标 UNKNOWN 简化成必然不可达。

只读 4 邻域分析显示，在“包含 UNKNOWN 的非致命栅格”和“FREE 或 UNKNOWN”两种离线口径下，起点到目标均连通；这只是 `OFFLINE_GEOMETRY_DIAGNOSTIC`，不是 NavFn 证明。Planner 原始日志给出：

```text
Failed to create a plan from potential when a legal potential was found. This shouldn't happen.
GridBased plugin failed to plan ... tolerance of: 0.500000
```

因此当前分类为：

```text
NO_VALID_PATH_DIAGNOSIS=PLANNER_SPECIFIC_BEHAVIOR
CONFIDENCE=PLAUSIBLE_NOT_CONFIRMED
```

最小解释是 NavFn 在 UNKNOWN 边界/目标端点附近的潜势回溯或端点提取行为触发了 208；现有证据不足以把它归因于配置错误或确定的地图断连。当前 `NO_VALID_PATH` 应保持原始结果，不应修改目标、容差、`allow_unknown`、Costmap 或生产状态映射。它可以作为可信失败样本保留，但不能作为有限参考代价，也不能使本问题获得完整矩阵资格。

## 5. D3：异常摘要字段诊断

`c3_c3_full_m2_action.py:99-102` 将 `coordinator_run_called` 和 `real_action_submitted` 初始化为 `false`。只有 `coordinator.run()` 正常返回且完整 Batch 断言通过后，`155-174` 才设置 `true`。本次在 `coordinator.run(max_relations=None)` 内部因 `RUNNER_FAILED` 抛出，进入 `175-185` 异常分支；异常分支只重建 partial diagnostic，没有依据 Ledger/已提交 Attempt 回填两个顶层字段。`186-197` 的 finally 只保存 cleanup 和当前 result。

所以顶层 `false/false` 是异常路径的默认值，不代表零 Action；本次真实提交数由 Ledger、5 个 committed Attempt、Execution Proof 和 diagnostic 交叉确认是 `5`。

建议后续保持旧 schema 兼容，新增或明确区分：`coordinator_invoked`（是否进入 Coordinator）、`action_submission_count`（从 Ledger/Attempt 派生的实际提交数）和 `partial_execution_observed`（异常路径是否已产生部分执行）。旧字段不能删除，也不能恒设为 true。专项测试至少覆盖：Coordinator 未调用、已调用零 Action 异常、部分 Action 后异常、正常完整 Batch；每项都应与 Ledger 一致，并验证 cleanup 失败不会被摘要覆盖。

## 6. 测试矩阵

| 测试 | 结果 | 证据 |
|---|---|---|
| D-T1 原始证据库存 | PASS | 110/110 文件 SHA/尺寸校验，`inventory_validation.json` |
| D-T2 Batch 关系身份 | PASS | 9 计划、5 提交、1 阻断、3 未查询与 diagnostic/Ledger 一致 |
| D-T3 Map 发布者时间线 | PASS_WITH_EVIDENCE_GAP | Python/Probe 快照已还原；缺少 Probe graph 时间序列 |
| D-T4 Python/C++ 观测比较 | PASS_WITH_CROSS_PROCESS_TIME_BOUNDARY | 内容差异明确；不做跨进程 monotonic 相减 |
| D-T5 Map Source 生命周期 | EVIDENCE_INSUFFICIENT | 无异常退出记录；清理 SIGTERM 不能证明此前状态 |
| D-T6 NO_VALID_PATH 状态 | PASS | ABORTED+208、终态确认、恢复证据和映射合同一致 |
| D-T7 端点及 Costmap | PASS | 起点 FREE、目标 UNKNOWN、邻域/几何/离线连通性已计算 |
| D-T8 异常摘要 | PASS | 源码 99-102、155-197 与实际 Ledger/diagnostic 交叉一致 |
| D-T9 原始数据保护 | PASS | 库存复核 110/110，原始目录未写入 |
| D-T10 Git/正式交付 | PASS | 仅提交本阶段 3 个文件，依赖均为已跟踪现有脚本 |

`D-T5` 的证据不足不表示诊断失败；它是本阶段必须如实保留的缺口。诊断结论依然不把未证实解释冒充确定根因。

## 7. 后续决策

```text
NEXT_REAL_RUN_DECISION=TARGETED_FIX_REQUIRED
```

先完成安全保持型的有界 graph 确认和异常摘要证据回填设计、单元/合成测试及 Probe 重建，再申请新的独立真实运行。不得在当前二进制上重跑原 Problem、继续原 Batch 或用新的运行掩盖历史证据缺口。

## 8. 证据、依赖与科学边界

诊断机器结果：`TAG_CH2_C4_1_C2_DIAG_1_RESULT.json`；门禁摘要：`TAG_CH2_C4_1_C2_DIAG_1_GATE_EVIDENCE.json`。外部只读分析结果及 SHA 位于 `/home/robot/TAG_CH2_C4_1_C2_DIAG_1_VERIFY_20261122`：`inventory_validation.json`、`relation_timeline.json`（SHA-256 `326b3d533b7a95d47d3b0c336db40a48ffb2264b379983ee46ddc7b9eecc39b2`）、`no_valid_path_analysis.json`（SHA-256 `a31d9aa9da254a00d53a14acb9fb7ce82bdfc11e0ca02f13380539fcdf8a294f`）。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`。本阶段没有新增正式运行脚本；诊断使用 Python 标准库和现有已跟踪源码/证据读取路径。外部真实 ROS 原始证据、地图、日志和 Docker 环境仍留在仓库外并由库存 SHA 标识。

当前 Skill 活动路径与仓库路径相同，SHA-256 为 `38d4aebeac4ee1e1fcc9053b96c0de72e3f4f7faa9316c76f7a2e38b4952f2d1`。

本阶段完成后停止。不修改 Probe、不修复 Runner、不重建二进制、不启动新的真实运行，不进入 C4-2。
