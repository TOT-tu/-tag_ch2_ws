# TAG_CH2-V4-JSON-MONITOR-FALLBACK-REPLAY-AND-ONE-BOOKSTORE-PILOT

## 交付状态

`COMPLETE`（本轮源码修复、回放、构建、跨仓测试、一次真实 Bookstore S0 Episode、报告和 Git 交付均完成）。

状态分层：

- `SOURCE_AND_REPLAY_PASS: PASS`
- `REAL_EXPLORATION_ENTERED: PASS`
- `CONTINUITY_PASS: PASS`（同一 Episode 内产生 9 个探索目标派发）
- `FULL_EXPLORATION_COMPLETED: PASS`（`FRONTIER_EXHAUSTED → RETURN_SUCCEEDED → STOP/IDLE → CLEANUP`）
- `EVIDENCE_DEGRADED: NO`；最终分析为 `EVIDENCE_COMPLETE`
- `DECISION_QUALITY_VERIFIED: NOT_CLAIMED`：本轮单次运行不是算法优越性或统计性能证明

`episode_metric_admission.json` 的完整性与测量准入为 `PASS`，但运行脚本的保守终态字段仍为 `GRANTED_SYNTHETIC_ONLY`；因此本报告只把它作为一次真实工程验收和证据链验证，不把单次 Episode 当作正式性能样本或新算法优越性证据。

大型原始证据未加入 Git，保留于：

`/home/robot/TAG_CH2_V4_BOOKSTORE_JSON_MONITOR_FALLBACK_20261216/attempt_02`

## 1. 版本、部署和运行身份

| 项目 | 实际值 |
| --- | --- |
| Algorithm 分支 | `feature/ch2-v4-json-monitor-fallback-bookstore` |
| Algorithm 运行/交付 SHA | `f0879065c7c18ff482976bac27825d9b7481f9c6` |
| Explorer 分支 | `feature/ch2-v4-json-monitor-fallback-bookstore` |
| Explorer 运行/交付 SHA | `79c63e292b2ed5022b680c7233f7b2c705d1d4d4` |
| 算法 | `FULL_PLANCOST_DA_DIRECTION_V1` |
| 场景/起点 | Bookstore / S0 |
| Run ID | `86204` |
| Episode ID | `CH2_FORMAL_FULL_PLANCOST_DA_DIRECTION_V1_S0_86204` |
| ROS / RMW | Jazzy / `rmw_fastrtps_cpp` |
| ROS_DOMAIN_ID | `223` |
| Docker image | `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59` |
| 部署 Manifest | `/home/robot/TAG_CH2_V4_BOOKSTORE_DEPLOYMENT_20261216/deployment_manifest.json` |
| 场景 SHA256 | `ff40af6491f64be438fbf6d40298d981ef7a5f5ffb7f4489aeee00d885121498` |

部署 Manifest 同时记录了两仓源码 SHA 和实际二进制 SHA；Algorithm 与 Explorer 运行身份均与本报告一致。运行证据的主机 UID/GID 为 `1000/1000`，容器运行身份记录为 `0/0`，原始证据可读。

## 2. P0 修复和只读回放

### P0-A：原始非法 JSON 定位

只读审计确认旧证据未被修改：

| 文件 | SHA256 | 首个非法位置 | 字段/路径 |
| --- | --- | ---: | --- |
| `TAG_CH2_FULL_PLANCOST_BOOKSTORE_V3_20261216/attempt_01/episode/decision_3_traces.json` | `0f00d98d130173cf6124f48fbdf73c4a83b59004be85c6ee7c13e111cdaf5647` | 字节 `1040` | `first_goal_scores[3].distance_advantage_m`；后续 `combined_score`/cost update 也有非有限值 |
| `.../decision_5_traces.json` | `06bd70e8d12efde7880ed620e23dad243f0391b1df9c2f6859af518945b85634` | 字节 `759` | `first_goal_scores[1].distance_advantage_m` |

对应的旧 `runner_stderr.log` 报告 `JSONDecodeError`，与上述首个非法 token 位置一致。原始文件没有原地修复；合法/损坏回放输出写入临时目录并由分析器重新读取。

### P0-B/P0-C/P0-D/P1 实施结果

- C++ JSON 浮点统一经过有限值序列化：非有限值写为 JSON `null`，同时保留 `NONFINITE`/`NOT_EVALUATED` 等状态；内部 DP/DA 数学无穷大没有被改成零。
- 审计和 trace 使用同目录临时文件，完成写入、flush/close 检查后原子替换；监测/分析对缺失、损坏、身份不符和安全监测故障分开处理。
- 非关键派生 evidence 异常进入 `EVIDENCE_DEGRADED`，不再通过重复轮询把同一坏文件累计成停止条件；身份、安全、资源和清理故障仍可触发有界停止。
- Algorithm→ROS→Explorer 增加类型化 `decision_reason_code`；保留旧字符串前缀兼容。`PARTIAL_MATRIX_UNUSABLE`、Currency refresh、Cleanup 未确认等原因不再依赖字符串位置猜测。
- Closure 分开统计 dispatch、accepted、EXECUTING 和 terminal；最终 evidence index 在 observer flush、Stop、清理后生成，且 `missing_required_files=[]`。

## 3. G0—G8 与测试矩阵

| 要求 | 类型 | 实际结果 | 证据 |
| --- | --- | --- | --- |
| 双仓分支、源码和远端 SHA | `STATIC_REVIEW` | `PASS` | 两仓 `git status`、`git ls-remote`、部署 Manifest |
| Jazzy Debug 精确构建 | `REAL_ROS_VERIFIED` | `PASS` | `/home/robot/TAG_CH2_V4_BOOKSTORE_DEPLOYMENT_20261216` |
| Algorithm 核心 CTest | `SYNTHETIC_TEST` | `18/18 PASS` | Debug build/CTest 输出 |
| 受影响 ROS chain/Currency/JSON 专项 | `REAL_ROS_VERIFIED` | `4/4 PASS` | `test_tag_ch2_deterministic_ros_chain`、连续 Currency recovery 2/6、real decision probe support |
| Python analyzer 回归 | `SYNTHETIC_TEST` | `22/22 PASS` | `python3 scripts/e1/test_analyze_e1_runtime.py` |
| Python metric admission 回归 | `SYNTHETIC_TEST` | `10/10 PASS` | `python3 scripts/e2/test_metric_admission.py` |
| Python 编译检查 | `STATIC_REVIEW` | `PASS` | `python3 -m py_compile ...` |
| E1 shell 语法 | `STATIC_REVIEW` | `PASS` | `bash -n scripts/e1/run_e1_online.sh` |
| Explorer 类型化 Fallback 生产入口测试 | `SYNTHETIC_TEST` | `PASS` | `test_control_service_and_idle` 及现有控制回归 |
| ROSIDL/Explorer adapter 精确构建 | `REAL_ROS_VERIFIED` | `PASS` | 精确 Explorer revision override 构建 |
| 历史外部 C4 fixture | `NOT_VERIFIED` | `BLOCKED（外部 fixture 缺失）` | 未将其误报为本轮源码失败 |
| 86201 原始坏 trace 只读回放 | `SYNTHETIC_TEST` | `PASS`：识别 `EVIDENCE_DEGRADED`，未修改原件 | `/tmp` 回放结果；原件 SHA 保持 |
| 合法 trace 回放 | `SYNTHETIC_TEST` | `PASS`：`EVIDENCE_COMPLETE`，导航计数保留 | `/tmp` 回放结果 |
| G0—G5 | `STATIC_REVIEW/SYNTHETIC_TEST/REAL_ROS_VERIFIED` | `PASS` | preflight、部署 Manifest、专项测试 |
| G6—G8 | `REAL_ROS_VERIFIED` | `PASS` | readiness、persistent lifecycle、Start/Action/Stop/Cleanup 证据 |

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：本轮正式运行依赖的生产源码、消息定义、脚本、测试和门禁已在两个任务分支的提交中跟踪；ROS/Jazzy、Nav2、Gazebo、Docker image、真实地图和大型原始日志作为外部依赖记录了身份和路径。五个既有未跟踪审计文档未被修改或纳入。

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`：报告中的 PASS 均能追溯到实际生产入口、测试断言或真实证据；没有用空集合、源码字符串或手工状态替代生产行为。单次真实运行不被解释为论文性能证明。

## 4. 真实运行次数和门禁

- Start 前部署身份尝试：`2`；`attempt_01` 因错误二进制内嵌 revision 在 Start 前被 `RUNTIME_GUARD_FAILED` 拦截，没有 Explorer Start，不计为有效 Episode。
- 有效 Explorer Start：`1`，送达并接受一次。
- 有效探索 Episode：`1`；没有第二次 Start、补跑或盲目重启。
- `prestart_parameter_readback.json`：`PASS`。
- `prestart_start_gate_audit.json`：`PASS`，`start_authorized=true`。
- lifecycle：Persistent gate `PASS`，没有用 CLI lifecycle get 作为生产准入。
- 最终 `runner_exit_code=0`、`timeout_triggered=false`、`oracle_cleanup=CONFIRMED`。

冻结运行参数来自 `episode_request.json`：`max_candidates=4`、`configured_K=8`、`K_eff=min(8,M)`、`distance_weight=1.0`、`orientation_weight=0.2`、`relative_cost_slack=0.1`、`sensor_range_m=0`、`gain_exponent=0`、`query_budget=16`、`dp_budget=32`。本轮没有重新引入风险、敏感性、LazySP 或选择性查询。

## 5. 决策、Planner、Currency 和导航闭环

### 5.1 决策与查询

真实 Episode 共记录 22 次正式 decision request，其中 9 次产生探索导航派发；累计 Planner submission `143`，可信 planning result `136`，trusted admission `131`，pre-submit rejection `7`，working-matrix update `138`。没有 baseline fallback 主导的导航决策，`baseline_fallback_decision_count=0`。

派发决策摘要：

| dispatch | decision | Planner submitted | trusted result | selection | Navigate 终态 | 说明 |
| ---: | ---: | ---: | ---: | --- | --- | --- |
| 1 | 1 | 1 | 1 | `COMPLETED` | `CANCELED(5)` | 首目标，严格矩阵 |
| 2 | 5 | 16 | 13 | `COMPLETED` | `CANCELED(5)` | 工作矩阵 |
| 3 | 7 | 16 | 16 | `COMPLETED` | `CANCELED(5)` | 工作矩阵 |
| 4 | 11 | 16 | 16 | `COMPLETED` | `CANCELED(5)` | 工作矩阵 |
| 5 | 14 | 16 | 16 | `COMPLETED` | `CANCELED(5)` | 工作矩阵 |
| 6 | 17 | 16 | 14 | `COMPLETED` | `CANCELED(5)` | 工作矩阵 |
| 7 | 19 | 16 | 16 | `COMPLETED` | `CANCELED(5)` | 工作矩阵 |
| 8 | 21 | 9 | 9 | `COMPLETED` | `CANCELED(5)` | 工作矩阵 |
| 9 | 22 | 1 | 1 | `COMPLETED` | `CANCELED(5)` | 最后探索目标，随后无前沿 |

所有 9 个探索目标都有唯一 `dispatch_id`、Goal accepted、observer `EXECUTING` 和 terminal 记录。目标 UUID、状态和原始行可在 `frontier_explorer.log` 与 `nav_diagnostic/navigate_status.jsonl` 按 dispatch 对账。`dispatch_id=10` 是返航目标，observer 为 `EXECUTING → SUCCEEDED`，终态 `SUCCEEDED(4)`。

### 5.2 Currency/Fallback

- 每个真实探索决策的 freeze identity 均有效，查询清理均确认；没有放宽 Currency，也没有把普通失败写成可信无路径。
- Closure 中 `baseline_fallback=false` 共 22 条；本轮没有发生需要真实 Fallback 的 Partial Matrix 导航路径。类型化 Fallback 已由跨仓生产入口合成测试覆盖，但本次 Bookstore 结果不能声称真实触发过 Fallback。
- 真实运行观察到 `B3_CURRENT`、`ONLINE_ESTIMATE`、`DIAGNOSTIC_ONLY` 和 `NO_RESULT` 的正确分离；`DIAGNOSTIC_ONLY` 未被当作可用导航代价。
- `trace_parse_error_count=0`，所有 22 个 decision trace 严格 JSON 解析成功，递归数值检查没有 `NaN/Inf`。

### 5.3 导航行为

9 个探索目标全部实际进入 `EXECUTING`，随后按当前系统的近目标/再决策控制路径进入 `CANCELING → CANCELED`；这不是 Planner `ABORTED`。目标之间存在同一 Session 的后续 decision 和 dispatch，证明连续派发，不是第二次 Start。最后返航目标唯一以 `EXECUTING → SUCCEEDED` 完成。

## 6. 终态、测量和清理

原始事件顺序为：

```text
EXPLORATION_STARTED
  → FRONTIER_EXHAUSTED
  → RETURN_SUCCEEDED (dispatch_id=10, terminal_status=4)
  → STOP response accepted
  → IDLE_CONFIRMED
  → observer flush
  → process/container cleanup confirmed
```

测量结果：探索距离 `40.238359360187545 m`、探索时间 `82.02 s`、返航距离 `15.911971177243501 m`、返航时间 `25.36 s`、总距离 `56.150330537431046 m`、总时间 `107.38 s`；边界事件共 `3`，里程和时间关联均 `PASS`。

`process_cleanup_summary.txt` 显示 application stop、Explorer、launch、benchmark、metrics collector、nav observer、control session、Tag 节点和 Oracle 均确认；`critical_evidence_index.json` 在清理后生成，必需文件缺失列表为空。

## 7. 首个异常和恢复结论

本轮没有出现旧版非法 JSON、重复监测误停或跨仓 reason-prefix 错配。`attempt_01` 的 revision mismatch 在 Start 前被正确阻断，是部署门禁失败而不是科研 Episode 失败；修正部署 Manifest 后只进行了合同允许的一次有效 Start。

真实 Episode 内的若干普通 Planner 无结果、Currency 后置检查和导航取消均有明确状态，未被统称为 Currency 失败。它们没有阻断后续同一 Session 的目标派发，最终自然到达 `FRONTIER_EXHAUSTED` 并成功返航。

仍需保持的限制：本轮只有一个真实 Bookstore Episode；`GRANTED_SYNTHETIC_ONLY` 终态标签和单次样本不支持正式统计性能结论，也不支持宣称 DA/方向融合优于其他方法。正式论文实验仍需另行授权、样本设计和独立评价。

## 8. 证据路径和 Skill 交付自审

主证据目录：`/home/robot/TAG_CH2_V4_BOOKSTORE_JSON_MONITOR_FALLBACK_20261216/attempt_02`

关键文件：

- `episode/critical_evidence_index.json`
- `episode/prestart_parameter_readback.json`
- `episode/prestart_start_gate_audit.json`
- `episode/decision_navigation_closure_summary.json`
- `episode/metrics/episode_metric_admission.json`
- `episode/metrics/episode_interval_metrics.json`
- `episode/runtime_stop_timeline.json`
- `episode/runtime_stop_trigger.json`
- `episode/process_cleanup_summary.txt`
- `episode/frontier_explorer.log`
- `episode/nav_diagnostic/navigate_status.jsonl`
- `outer_capture/runner_exit_status.json`
- `runtime_environment_fingerprint.json`

本轮采用的交付 Skill：

```text
SKILL_SOURCE_PATH=/home/robot/.agents/skills/tag-ch2-delivery/SKILL.md
SKILL_SOURCE_SHA256=1f5869bfe21f08498673e081fb62416ffa93b826e05d0a3b28a773772c2007f2
SKILL_POLICY_MARKER_FOUND=PASS
SKILL_CONTENT_MATCH=PASS
SKILL_RUNTIME_ACTIVATION=PASS（本轮已重新读取并按其交付门禁执行）
```

交付后不自动启动下一轮 Bookstore、正式论文实验或新的真实 Episode。
