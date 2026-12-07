# TAG_CH2-E2-HEURISTIC-BOOKSTORE-POST-FIX-VERIFY

状态：`PILOT_FAILED / DIAGNOSIS_COMPLETED`

本轮按合同仅启动一次真实 Heuristic Bookstore，确认一次 Explorer Start；未执行重试、Ours、Original 或正式论文统计 Episode。未修改 Algorithm、Explorer、Currency、导航参数、恢复预算或 Benchmark 生产代码。

## 1. 身份、入口与证据

| 项目 | 实际值 |
|---|---|
| Algorithm source SHA | `746373ee894d331b1417b70f4b69819c727fd647` |
| Explorer source SHA | `c6ddb1b594bf92793f451ccc876302fcaf796623` |
| 分支/远端 | `main` / `tag-ch2-dev`，两仓本地 HEAD 与远端 HEAD 一致 |
| 镜像 | `autonomous-exploration-benchmark:jazzy-harmonic` |
| Image ID | `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59` |
| 构建 | Jazzy Debug，`BUILD_TESTING=ON`，生产目标未启用测试 seam，`NDEBUG=NOT_DEFINED` |
| ACTUAL_RMW | `rmw_fastrtps_cpp`，来自本轮容器内实际查询 |
| lifecycle gate | `persistent`；Persistent 初次和 10 秒稳定复查均 PASS |
| Deployment Manifest | 本轮两 SHA 对应 Manifest，`MANIFEST_VALID` |
| 正式运行证据 | `/home/robot/TAG_CH2_E2_HEURISTIC_BOOKSTORE_POST_FIX_VERIFY_RUN_20261208/` |
| Preflight 证据 | `/home/robot/TAG_CH2_E2_HEURISTIC_BOOKSTORE_POST_FIX_VERIFY_PREFLIGHT_20261208/` |
| 运行身份 | `TAG_CH2-E2-HEURISTIC-BOOKSTORE-POST-FIX-20261208-01` |

原始日志和 JSON 保留在证据目录；本报告不复制大型 ROS/Gazebo 日志进 Git。

## 2. 构建、回归与 Preflight

当前冻结源码的独立 Debug 构建成功。核心 CTest `16/16 PASS`；adapter 受本任务影响的 Bridge、Oracle、确定性 ROS Currency 链和连续两次 Currency 恢复链 `4/4 PASS`；Explorer `test_control_service_and_idle` `1/1 PASS`。

首次全量 adapter CTest 中，确定性链因未 source 当前 overlay、两个历史 C4 fixture 因未挂载而失败；按实际 CMake/overlay 证据修正后，受影响测试全部通过。缺失历史 fixture 测试未被计入本轮 PASS。

Capture→E2→E1 Preflight：`PASS`；`e1_invoked=true`；`runtime_started=false`；Explorer Start、NavigateToPose、ComputePathToPose 均为 `0`。

## 3. G0—G8 验收矩阵

| requirement_id | status | observed_value | evidence_path | reason |
|---|---|---|---|---|
| G0 | PASS | 冻结 SHA、远端、历史配置和唯一性核查完成 | `runtime_environment_fingerprint.json`, `deployment_manifest.json` | 身份一致 |
| G1 | PASS | `xdpyinfo` PASS；DISPLAY/Xauthority/X11 挂载成功 | `environment_readiness.json`, `benchmark.log` | 图形准入通过 |
| G2 | PASS | Debug 构建、Manifest、实际安装路径和嵌入 Algorithm SHA 核对 | `tag_ch2_online.log`, `deployment_manifest.json` | 部署身份一致 |
| G3 | PASS | 唯一 Bookstore 容器启动 | `benchmark_process_identity.json`, `benchmark.log` | 无第二次启动 |
| G4 | PASS | 首次 readiness PASS，稳定复查 PASS，Persistent lifecycle PASS | `environment_readiness*.json`, `persistent_lifecycle_gate_validation.json` | 条件满足 |
| G5 | PASS | 唯一 Explorer、Algorithm、Collector；生产参数实际回读 | `explorer_process_identity.json`, `tag_ch2_process_identity.json`, `episode_request.json` | 参数为 Heuristic、query budget=0 |
| G6 | PASS | `START_SENT_CONFIRMED`，仅一次 | `runtime_stop_timeline.json`, `explorer_start.log` | Start 送达可信 |
| G7-A | PARTIAL | 11 次 Decision 请求；9 个最终 Result，后续 2 个仅有 trace | `decision_navigation_closure_summary.json`, `decision_*_traces.json` | 未形成连续完成探索 |
| G7-B | PARTIAL | 合法 Rolling Geometry 变化被识别并进入 Input Refresh；持续变化未稳定恢复 | `decision_3/4/6/8_traces.json` | 恢复语义可追溯，完成性不足 |
| G7-C | PASS | 3 个 NavigateToPose，3 个 terminal status=5；取消顺序可追溯 | `decision_navigation_closure_summary.json`, `frontier_explorer.log` | 终态已确认 |
| G7-D | PASS | TAG_CH2 `submitted_queries=0`，planner submissions=0 | `decision_1..9.json`, `decision_navigation_closure_summary.json` | Heuristic 零额外查询 |
| G7-E | FAIL | `TIME_LIMIT_REACHED`；无 `FRONTIER_EXHAUSTED`，无返航 SUCCEEDED | `runtime_stop_trigger.json`, `decision_navigation_closure_summary.json` | 非完整探索 |
| G8-A | PASS | Application Stop confirmed，Explorer IDLE confirmed | `runtime_stop_timeline.json`, `process_cleanup_summary.txt` | 清理前应用停止可信 |
| G8-B | PASS | Oracle `ORACLE_IDLE_CONFIRMED`；Action 已有可信终态 | `oracle_cleanup_status.json`, `decision_navigation_closure_summary.json` | 无未闭合目标 |
| G8-C | PASS | Runner exit 0，outer capture/evidence export PASS，容器已退出 | `runner_invocation_status.json`, `outer_capture/runner_exit_status.json` | 退出和定向清理完成 |
| E1 | PASS | 取消由 Explorer 下一次 Decision 请求/目标抢占序列触发；不是 Nav2 自发 ABORT | `frontier_explorer.log`, `runtime_stop_timeline.json` | 取消原因可追溯 |
| E2 | PASS | Currency 诊断包含 session/batch/decision/freeze、几何和变化字段 | `decision_*_traces.json` | 恢复计数/分类可复核 |
| E3 | PASS | 失败分类完成：导航与 Currency 共同作用，首发事件已定位 | 本报告第 5 节 | 未简化为单一 recovery exhausted |
| E4 | PASS | 未修改生产算法、导航策略、恢复预算或参数 | 双仓 `git status`, 本报告 | 范围合规 |
| E5 | PASS | 本地运行证据、报告和 JSON 已形成；生产源码未改动 | 双仓 `git status`、本报告与结果 JSON | 大型原始日志保留在仓库外 |

## 4. 真实运行结果

- Explorer Start：`1`，确认送达。
- Decision：`11` 次请求；`9` 个最终 Result 文件，`2` 个在墙钟停止前仅留下 trace。
- NavigateToPose：`3`；`SUCCEEDED=0`、`CANCELED=3`、`ABORTED=0`。
- TAG_CH2 额外 `ComputePathToPose`：`0`；Nav2 内部 NavigateToPose 行为不计入 TAG_CH2 查询。
- Heuristic：所有已落盘 Result 的 `submitted_queries=0`。
- 初始 Freeze 失效：至少 `1` 次明确记录为 `RECOVERABLE_FORMAL_MAP_CHANGE`，`fresh_input_reentry_eligible=true`。
- Input Refresh：6 个最终 ROS Result 明确带 `INPUT_REFRESH_REQUIRED`，其中初始冻结链建立了新的 Batch/Decision；后续持续变化下未观察到稳定的新 Freeze。
- Non-refresh 失败：`0`；没有证据把这些事件归为 Non-refresh。
- 恢复预算耗尽：`NOT_OBSERVED`；Runner 终止原因为 `TIME_LIMIT_REACHED`。
- 自然前沿耗尽：`NOT_OBSERVED`；成功返航：`NOT_OBSERVED`。
- Application Stop、Oracle cleanup、进程清理和容器退出：均确认。

## 5. Currency 与导航联合诊断

首个相关事件是 NavigateToPose dispatch 1/2 被 Explorer 在下一次 Decision 请求时取消；这两次取消发生在 Currency 硬失效之前，日志显示为 Explorer 的目标切换/抢占序列，不是 Nav2 ABORT。dispatch 3 取消后紧接着出现 `FINAL_OUTPUT_CURRENCY_CHECK`、`DECISION_CURRENCY_CHECK` 的 `INPUT_REFRESH_REQUIRED:FORMAL_MAP_OR_COST_CHANGE`。因此：

1. 前两次导航取消不能归因于 Currency；它们更符合 Explorer 的下一次 Decision 请求触发的 preemption。
2. 第三次取消之后，Currency 连续失效阻止后续有效目标派发，导致机器人没有继续形成有效探索闭环。
3. 最终会话停止的直接原因是监测墙钟 `TIME_LIMIT_REACHED`，不是可信的 `EXPLORATION_RECOVERY_EXHAUSTED`；Application Stop 随后成功完成。

本轮分类：`COUPLED_NAVIGATION_CURRENCY_FAILURE`，并带有前置的 `NAVIGATION_LIFECYCLE_SUSPECTED` 成分。初始 Rolling Geometry 变化的 Algorithm→ROS Result→Explorer Input Refresh 映射已正确出现，尚不足以证明 Currency 实现错误；持续地图变化造成的敏感性属于 `CURRENCY_STRUCTURAL_SENSITIVITY_SUSPECTED`，不写成 `CURRENCY_OVERSTRICT_CONFIRMED`。

## 6. 结论与下一步

本轮不是 `FULL_EXPLORATION_COMPLETED`，也不具备进入正式 Heuristic 重复实验的条件。建议下一任务为独立的 `TAG_CH2-CURRENCY-DECISION-RELEVANCE-REDESIGN-ASSESSMENT`，并并行审查 Explorer preemption/目标取消生命周期；本轮不修改 Currency，不重跑 Bookstore。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`（针对本轮已声明的失败诊断证据；完整成功项保持失败/部分状态）

报告提交 SHA：`53ab36a508b6424c2293b1dd4cae1adb889cdbad`

正式运行 `evidence_manifest.json` SHA-256：`7dfb848d234e68f646dc19f64c3ade113999443a71c202fab2ed1fb8539736df`
