# TAG_CH2-CORRIDOR-THREE-METHOD-FIRST-PILOT

## 1. 交付结论

- `PILOT_RESULT_STATUS`: `CORRIDOR_THREE_METHOD_PILOT_COMPLETE_PENDING_GPT_REVIEW`
- `DELIVERY_STATUS`: `INCOMPLETE`
- `ACCEPTANCE_EVIDENCE_INTEGRITY`: `FAIL`
- `CORE_READINESS_EVIDENCE_COMPLETE`: `PASS`
- `REAL_ROS_EXPLORATION_RUNS`: `3/3`
- `CONFIRMED_EXPLORER_STARTS`: `3`，Original、Heuristic、Ours 各一次；没有 Start 后补跑。
- `FORMAL_EPISODE_COUNT`: `0`。本轮是工程 Pilot，不是 Corridor 正式十次实验。

三种方法都完成了真实 Corridor 探索闭环：
`FRONTIER_EXHAUSTED → RETURN_SUCCEEDED → STOP → CLEANUP`。
但合同要求的可识别场景截图和直接 `world→map` 实际坐标证据没有形成，不能把本轮标记为无条件 `COMPLETE`。已有证据只证明了 Corridor 启动请求的静态出生参数、map/odom 初始 TF 和完整运行结果，不能替代这两项缺失证据。

## 2. 身份、构建和运行环境

| 项目 | 实际值 | 状态 |
|---|---|---|
| Algorithm branch/SHA | `main` / `a16b59baa3268b24565737b5e9fe90f2eb8195b7` | PASS |
| Explorer branch/SHA | `tag-ch2-dev` / `11bf6c2a542d05c924d1902e1e72588f9932ece2` | PASS |
| ROS image | `autonomous-exploration-benchmark:jazzy-harmonic` | PASS |
| image ID | `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59` | PASS |
| build | Debug，宿主源码只读挂载，产物在仓库外 | PASS |
| deployment manifest SHA-256 | `44d6be16990ee86b573d708537082c89ffaaa65e530f1fcfa1bc8c1b0d9bd342` | PASS |
| Explorer library SHA-256 | `9e05edef0d7b45e85f429b804267b2d0613bd009063fe0b3f3630c0879afdfc1` | PASS |
| Explorer executable SHA-256 | `9ab961178b4bb50b10720eab7a0e23fd61602aa44155c2f4e8f3d6dcaefd9e46` | PASS |
| Algorithm executable SHA-256 | `dc53459b1d50b0fbd52fedeff0b28219ebc9b4a4b533445bd7e4ed6d142e863a` | PASS |
| benchmark launch SHA-256 | `8813cea52654d9c1c880886f18f6007addbf59a55d0bdce9c29f7862dc829fdb` | PASS |
| Corridor world SHA-256 | `2b52a0ad88202c2f2b72f39a9101340ae9b9443c4245356c7a2c6ea11a5c07de` | PASS |

构建时将 Algorithm 和 Explorer 版本显式写入 CMake manifest，并在运行时由 `prestart_parameter_readback.json` 和进程身份文件交叉核对。`CONFIGURED_RMW` 与 `ACTUAL_RMW` 分开记录；没有把未直接查询的运行时值冒充为已验证值。

## 3. G0—G8 门禁

| 门禁 | 结果 | 证据 |
|---|---|---|
| G0 任务/运行身份登记 | PASS | 各 episode `episode_request.json`、唯一 run ID |
| G1 双仓源码和二进制身份 | PASS | deployment manifest、process identity、readback |
| G2 Jazzy Debug/build/manifest | PASS | 外部 build root、manifest、Debug 产物 |
| G3 无 Gazebo preflight | PASS | `P00_PREFLIGHT_R6_ORIGINAL/HEURISTIC/OURS` |
| G4 Persistent readiness | PASS | `environment_readiness*.json`、Persistent gate summary/validation |
| G5 参数回读与 Start 前门禁 | PASS | `prestart_parameter_readback.json`、`prestart_start_gate_audit.json` |
| G6 唯一 Explorer Start | PASS | 每个有效 episode 一次 confirmed Start，共 3 次 |
| G7 真实探索与完整 Stop | PASS | boundary events、`runtime_stop_trigger.json`、Explorer log |
| G8 清理和残留检查 | PASS | `process_cleanup_summary.txt`、oracle cleanup、最终无残留 |

前置失败记录仅为技术恢复历史，没有进入 Gazebo 或发送 Explorer Start：首次容器路径错误、预创建证据目录、错误的 source revision、Explorer 嵌入 `UNKNOWN`，以及 `ROS_DOMAIN_ID=233` 的 Fast DDS 无效域值。修正后每项均只在新的身份和可信清理条件下进入下一步；有效三次 Start 没有重试。

## 4. 固定配置回读

三次运行均使用 Corridor 同一 world、同一启动入口和同一安全预算：600 sim s、1800 wall s、最多 100 次 NavigateToPose。

| 方法 | mode/strategy | M | K | Bq | Bdp | alpha | Lightweight | Endgame |
|---|---|---:|---:|---:|---:|---:|---|---|
| Original | `ORIGINAL_MRTSP` / `--skip-tag-ch2` | 12 | 8 | N/A | N/A | N/A | N/A | N/A |
| Heuristic | `HEURISTIC_DP_ONLINE` / `heuristic_dp` | 12 | 8 | 0 | 32 | 0.4 | on | off |
| Ours | `TWO_STAGE_OURS_ONLINE` / `two_stage_ours` | 12 | 8 | 3 | 32 | 0.4 | on | off |

关键回读还包括 `autostart=false`、`control_service_enabled=true`、最大导航提交 100；Ours/Heuristic 的 `tag_ch2_baseline_fallback_enabled=true`，本轮没有把非认证结果伪装成严格当前结果。

## 5. 三次真实运行结果

| 方法 | run ID | Frontier exhausted | Return | NavigateToPose | sim 总时长 | 探索距离 | 总距离 | metric admission | cleanup |
|---|---|---|---|---:|---:|---:|---:|---|---|
| Original | `CORRIDOR-P01-ORIGINAL-R2-20261213` | 75.52 s | 102.50 s，status 4 | 6 | 68.91 s | 22.8289 m | 38.4877 m | PASS | PASS |
| Heuristic | `CORRIDOR-P02-HEURISTIC-20261213` | 94.25 s | 120.70 s，status 4 | 6 | 79.35 s | 27.2778 m | 42.7604 m | PASS | PASS |
| Ours | `CORRIDOR-P03-OURS-20261213` | 112.63 s | 139.85 s，status 4 | 7 | 99.28 s | 35.4717 m | 51.0816 m | PASS | PASS |

这些是单次工程 Pilot 观察值，不构成方法性能优越性或统计显著性的证明。三次 `collector_status.json` 的覆盖率均为 `NOT_VERIFIED`，因为本轮没有建立合同要求的固定 Corridor ROI 覆盖资格。

## 6. Ours 机制证据

Ours 的 `decision_navigation_closure_summary.json` 和逐决策 trace 证明了实际方法参与，而不是只按 Planner 查询数推断：

- 11 次 formal decision request；21 次实际 Planner 查询，其中 Phase 1 为 14 次，Phase 2 为 7 次。
- 15 个查询结果为 `B3_CURRENT` 且被可信接纳；3 次 planner pre-submit rejection；没有把失败/未运行结果接受为合法规划代价。
- 14 次实际 Working Matrix 更新；6 次 Final DP 明确采用 `FINAL_DP_RESULT` + `WORKING`（matrix revision 1 或 3）。
- Phase 2 的选择 basis 为 `RISK_SENSITIVITY`；trace 中有真实 `submitted=true`、成本前后值和矩阵 revision。
- 没有 `BASELINE_FALLBACK` 计数；部分决策因 `INPUT_REFRESH_REQUIRED`、`ACTION_FAILURE` 或 `RECOVERABLE_RAW_COST_CHANGE` 取消并重新进入导航循环。
- 实际 Ours 运行中存在 `B3_CURRENT`、`NO_RESULT`、`DIAGNOSTIC_ONLY` 等不同资格状态；错误结果没有被合并为严格认证结果。

Heuristic 的回读为 `query_budget=0`，实际查询数为 0；10 次 decision request 中出现了 Lightweight 非认证估计和 `QUERY_BUDGET_EXHAUSTED`/currency 相关取消，最终闭环仍完成。Original 按合同跳过 TAG-CH2，实际不提交 ComputePathToPose 查询。

## 7. Planner、Currency 和导航细节

### Planner / Admission

- Original：0 次 Planner query，符合 `--skip-tag-ch2`。
- Heuristic：0 次 Planner query，符合 `Bq=0`。
- Ours：18 次 planner submission、15 次 trusted planning result、15 次 trusted admission；closure summary 中 3 次 pre-submit rejection。
- Ours 的成功 trace 明确记录 `admission_kind=B3_CURRENT`、`original_b3_status=SUCCESS`；失败 trace 记录 `NO_RESULT`、`DIAGNOSTIC_ONLY` 或 `NOT_RUN`，并没有被当作可用严格结果。

### Currency / Matrix

- Ours 出现查询后 `POST_QUERY_CURRENCY_CHECK:INPUT_REFRESH_REQUIRED:FORMAL_MAP_OR_COST_CHANGE`，以及 initial freeze/input refresh、recoverable raw cost change；这证明 Currency 失效不是被静默忽略。
- Ours 的最终 DP 证据指向 Working Matrix revision 1/3，而不是把旧 Baseline 标记为 CURRENT。
- Heuristic 的最终采用来源为 `BASELINE_DP_RESULT`/`BASELINE` revision 0；它没有被改写成 Ours 的 Working Matrix 结果。

### NavigateToPose

- Original：frontier dispatch 1—5 为 terminal status 5（被抢占/取消），return dispatch 6 为 status 4。
- Heuristic：dispatch 1、return dispatch 6 为 status 4；dispatch 2—5 为 status 5；日志中保留 Currency cancellation 和 `BASELINE_GOAL_BLOCKED` 原因。
- Ours：dispatch 1—4、6 为 status 5；dispatch 5 和 return dispatch 7 为 status 4；日志保留 `ACTION_FAILURE:COMPLETED`、`RECOVERABLE_RAW_COST_CHANGE` 和 `INPUT_REFRESH_REQUIRED` 原因。
- 每个 run 都有明确当前 goal 结束、下一 goal 派发的顺序记录；没有出现无界 ACTIVE、ABORTED 后无清理或无法返航的闭环故障。

## 8. 运行证据完整性限制

已验证：

- benchmark launch 和 Corridor world hash 一致；启动脚本请求的 Corridor spawn 为 `x=-8.11, y=0.31, z=0.10, yaw=0.00`。
- 每次运行的 benchmark log 都包含该请求；初始 odom/map TF 记录显示机器人在 map/odom 原点附近、yaw 约为 0。
- `numeric_tf_samples.json` 明确记录 `world_to_map=NOT_PUBLISHED_OR_NOT_VERIFIED`。
- 证据根目录没有 `.png`/`.jpg`/场景截图文件。

因此：静态 spawn 配置为 PASS，实际 world 坐标直接绑定为 `NOT_VERIFIED`，可识别场景截图为 `NOT_VERIFIED`。这是当前交付被标为 `INCOMPLETE` 的唯一强制验收证据缺口；不能用 map origin 或静态 launch 行替代它，也不能因三次探索成功而自动补写。

本轮还观察到 Ours 清理阶段的 `rviz2 exit -11`、`slam_toolbox exit -6`、`collision_monitor exit -11` 等退出警告；它们发生在已经完成的 Stop/Action/cleanup 之后，应用停止、Action 终态、Oracle cleanup 和最终残留检查均为 CONFIRMED，因此记录为运行时清理警告，不改变三次 Pilot 的完成闭环。

## 9. 测试和交付覆盖

| 检查 | 结果 |
|---|---|
| Path refinement CTest | PASS，17/17 |
| ROS adapter task-scoped CTest | 23/26 PASS；3 个已有 deterministic Currency recovery timing tests FAIL，未因本轮 Corridor 运行改写 |
| ROS adapter broader CTest | 23/28 PASS；除上述 3 个外，2 个历史 C4 测试因缺少外部 `TAG_CH2_C1_FIXED_PROBLEM_VERIFY_20261115` fixture FAIL |
| Runner shell/Python syntax | PASS |
| 三次 no-Gazebo preflight | PASS |
| 三次真实 episode metric admission | PASS |
| 覆盖率资格 | NOT_VERIFIED |
| 截图/world→map 直接证据 | NOT_VERIFIED |
| runtime dependency Git coverage | PASS；使用的 runner/config 已在仓库，原始日志按合同留在仓库外 |

报告和 JSON 是本次仓库交付的必要小型证据；大型 raw evidence 没有复制进 Git。外部原始证据根目录：
`/home/robot/TAG_CH2_CORRIDOR_THREE_METHOD_FIRST_PILOT_EVIDENCE_20261213`

## 10. 审查结论与停止边界

本轮可以向独立审查确认：三种方法按固定顺序各完成了一次真实 Corridor 工程 Pilot，Ours 确实参与了两阶段查询、风险敏感性选择、Working Matrix 更新和最终 DP；没有将一次完整探索宣称为性能优越性证明。

本轮不能确认：覆盖率指标、直接 world 坐标、截图证据，或正式论文统计结论。任务在当前授权范围内停止，不启动 Corridor 后续正式十次运行、C1/C2/C3 或其它 Bookstore/论文实验。
