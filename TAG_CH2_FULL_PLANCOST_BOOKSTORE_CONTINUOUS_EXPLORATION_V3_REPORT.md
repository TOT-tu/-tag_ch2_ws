# TAG_CH2-FULL-PLANCOST-BOOKSTORE-RECOVERY-AND-ONE-FULL-EXPLORATION-V3

## 交付状态

`INCOMPLETE`（真实探索已进入并连续派发目标，但未自然完成探索、返航和完整指标终结）。

`SOURCE_FIX_PASS: PASS`（阶段 A 的源码修复、生产链测试和构建门禁通过）。

`REAL_EXPLORATION_ENTERED: PASS`（一次有效 Episode 已进入导航执行状态，并在同一 Episode 内继续产生后续目标）。

`FULL_EXPLORATION_COMPLETED: FAIL`。

`ACCEPTANCE_EVIDENCE_INTEGRITY: FAIL`：真实运行中 `decision_3_traces.json` 和 `decision_5_traces.json` 写出了非标准 JSON 的 `inf/-inf`，E1 指标汇总因 `JSONDecodeError` 退出，最终指标未获准入；此外派生 closure summary 与 Explorer 原始日志的目标计数不一致。因此本报告只采用可直接核查的原始日志和逐决策 trace，并拒绝把本轮标记为完整探索成功。

大型原始证据保留在：

`/home/robot/TAG_CH2_FULL_PLANCOST_BOOKSTORE_V3_20261216/attempt_01`

## 1. 版本、运行身份与交付范围

| 项目 | 实际值 |
| --- | --- |
| Algorithm 分支 | `feature/ch2-bookstore-continuous-exploration-v3` |
| Algorithm 运行源码 SHA | `ecc1572fce40035d1c7c94ef3b8eb136c5670102` |
| Explorer 分支 | `feature/ch2-bookstore-continuous-exploration-v3` |
| Explorer 运行源码 SHA | `68423b99fafad3976b08b2bea7f2b007cbe1b87e` |
| 算法 | `FULL_PLANCOST_DA_DIRECTION_V1` |
| 场景/起点 | Bookstore / S0 |
| Run ID | `86201` |
| Episode ID | `CH2_FORMAL_FULL_PLANCOST_DA_DIRECTION_V1_S0_86201` |
| ROS | Jazzy Debug |
| 实际 RMW | `rmw_fastrtps_cpp` |
| ROS_DOMAIN_ID | `223` |
| Docker image | `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59` |
| 部署 Manifest | `/home/robot/TAG_CH2_FULL_PLANCOST_BOOKSTORE_V3_DEPLOYMENT_20261216_015617/deployment_manifest.json` |

本次没有修改第二章 Word 正文，没有覆盖历史数据，也没有再次发送 Start。阶段 A 的源码提交已先分别推送；本次新增的是 Algorithm 仓库中的小型交付报告、JSON 和证据索引。

## 2. 阶段 A 修复与测试

阶段 A 提交记录见 [`TAG_CH2_FULL_PLANCOST_BOOKSTORE_CONTINUOUS_EXPLORATION_V3_STAGE_A.md`](TAG_CH2_FULL_PLANCOST_BOOKSTORE_CONTINUOUS_EXPLORATION_V3_STAGE_A.md)。主要修复为：

- 仅对 `FULL_PLANCOST_*` 采用受限滚动矩阵语义，保留身份、端点、地图几何、epoch、Planner 配置和 Action 清理等硬约束；
- 将 Nav2 208 与明确终态分类为可信无路径，普通失败和 code 0 不再伪装成无路径；
- 将完整矩阵、可用部分矩阵和不可用部分矩阵分开，未知边不等同于物理不可达，保持 `K_eff`；
- 仅对明确 `PARTIAL_MATRIX_UNUSABLE` 的新算法结果请求显式 Baseline fallback；
- 保留 Explorer 取消后的清理和下一次决策链路，测试实际触及生产控制入口。

实际测试矩阵：

| 验收项 | 类型 | 实际结果 | 证据 |
| --- | --- | --- | --- |
| 宿主 Algorithm CTest | `SYNTHETIC_TEST` | `18/18 PASS` | 阶段 A 报告及构建日志 |
| Jazzy Debug Algorithm CTest | `REAL_ROS_VERIFIED` | `18/18 PASS` | 阶段 A 报告 |
| Jazzy Debug ROS Adapter CTest（阶段 A） | `REAL_ROS_VERIFIED` | `26/26 PASS` | 阶段 A 报告 |
| Explorer 控制/连续入口测试 | `SYNTHETIC_TEST` | `43/43 PASS` | 阶段 A 报告 |
| 208、207、普通失败、身份和 Cleanup 分类 | `SYNTHETIC_TEST` | `PASS` | 阶段 A 报告 |
| Rolling Currency 与结构性拒绝 | `SYNTHETIC_TEST` | `PASS` | 阶段 A 报告 |
| Partial matrix / fallback 入口 | `SYNTHETIC_TEST` | `PASS` | 阶段 A 报告 |
| 精确部署 Algorithm 测试 | `REAL_ROS_VERIFIED` | `18/18 PASS` | 部署构建目录 |
| 精确部署 Adapter 测试 | `REAL_ROS_VERIFIED` | `26/28`；2 项外部 C4 fixture `BLOCKED` | 缺少历史仓库外 fixture |
| 外部 C4 fixture | `NOT_VERIFIED` | `BLOCKED/NOT_RUN` | `/home/robot/TAG_CH2_C1_FIXED_PROBLEM_VERIFY_20261115/...` 缺失 |

阶段 A 的测试通过不等于真实 Bookstore 完整探索通过；本次真实证据还发现了 trace 非标准 JSON 的交付后置问题。

## 3. G0—G8 运行门禁

| 门禁 | 结果 | 依据 |
| --- | --- | --- |
| G0 Git/运行身份 | `PASS` | static gate、runtime fingerprint、双仓 SHA |
| G1 Jazzy Debug 构建/Manifest | `PASS` | 精确部署、Manifest 校验和镜像身份 |
| G2 新算法真实入口 | `PASS` | static gate 和 `tag_ch2_online.log` 明确为 `FULL_PLANCOST_DA_DIRECTION_V1` |
| G3 Planner 分类 | `PASS` | 真实 query diagnostics 记录 208/ABORTED/NO_VALID_PATH；阶段专项测试通过 |
| G4 Rolling Currency | `PASS（测试范围）/真实边界已暴露` | Raw-only/occupancy 合成测试通过；真实 Decision 2 的几何变化被正确硬拒绝，Decision 4 的 Raw/Occupancy 内容变化后也被拒绝 |
| G5 Partial matrix/Fallback | `PASS（合成入口）`，`REAL NOT OBSERVED` | 本轮没有形成 Baseline fallback；真实 Decision 2/4 因结构或输入变化直接取消 |
| G6 连续导航 | `PASS（进入和继续）` | 同一 Episode 中 `dispatch_id=1,2,3`；第一个目标后再次请求并派发后续目标 |
| G7 Bookstore readiness | `PASS` | persistent lifecycle initial/final、stable readiness、参数回读和 Start 前门禁 |
| G8 Start/monitor/Stop/Cleanup | `PARTIAL` | Start 唯一且 Stop/IDLE/Oracle cleanup/container cleanup 均确认；但监测由 infrastructure failure 触发，完整指标终结失败 |

## 4. 真实运行次数和最终状态

- 启动前环境尝试：`2`。`preflight_01` 由于 Python cwd 错误失败，未启动 Gazebo/Explorer/Action/Start；`preflight_02` 修正 cwd 后通过。
- 形式化命令级错误：`2`，均发生在 reserve/container/Start 之前，不计为真实 Episode。
- Explorer Start 送达并接受：`1`。
- 有效进入探索 Episode：`1`。Start 被接受、产生在线决策、首目标被 Explorer 接受、NavigateToPose 被接受并进入 `EXECUTING`。
- 第二及后续导航目标：已观察到。Explorer 原始日志记录 `dispatch_id=2` 和 `dispatch_id=3`。
- 第二个及第三个目标也在同一 Episode 中运行；不是第二次 Start。
- Explorer Stop：`1`，由监测器在基础设施故障后触发。
- 返回起点：未验证。
- `FRONTIER_EXHAUSTED`：未观察到。
- 最终 IDLE：已确认。
- Action/进程/Oracle/容器清理：已确认。

因此计数为：

```text
prestart_attempt_count=2
explorer_start_accepted_count=1
effective_exploration_episode_count=1
```

## 5. 决策、Planner、Currency 和导航证据

真实运行的逐决策摘要如下。`decision_3_traces.json` 和 `decision_5_traces.json` 的读取在本报告中采用原始文本审计；其中 `inf/-inf` 仅用于指出证据格式错误，不能作为已认证数值。

| 决策 | 期望关系 | 已提交 | 可信成功 | 可信无路径 | 矩阵/语义 | 结果 |
| ---: | ---: | ---: | ---: | ---: | --- | --- |
| 1 | 4 | 4 | 4 | 0 | `FULL_MATRIX_RESOLVED` / `STRICT_SINGLE_SNAPSHOT` | DP 计算，序列 `[1,2]`，派发目标 1 |
| 2 | 16 | 10 | 9 | 0 | `PARTIAL_MATRIX` / strict trace | Occupancy 原点变化导致几何不兼容，最终取消，无 fallback |
| 3 | 16 | 16 | 14 | 2 | `FULL_MATRIX_RESOLVED` / `ROLLING_PLANNER_MATRIX` | 2 条 208/ABORTED/NO_VALID_PATH，DP 计算，序列 `[2,1,4,3]`，派发目标 2 |
| 4 | 16 | 4 | 3 | 0 | `PARTIAL_MATRIX` / strict trace | Raw/Occupancy 更新触发后置 Currency 取消，无 fallback |
| 5 | 16 | 16 | 13 | 3 | `FULL_MATRIX_RESOLVED` / `ROLLING_PLANNER_MATRIX` | 3 条 208/ABORTED/NO_VALID_PATH，DP 计算，序列 `[1,2,4,3]`，派发目标 3 |

查询总数为 `50`（4+10+16+4+16）。阶段 A 新算法的全矩阵正常尝试仍可见；真实失败没有被写成完整参考矩阵。Decision 3/5 的 208 记录均同时具备 `planner_error_code=208`、Action `ABORTED`、`NO_VALID_PATH` 和清理确认，属于可信明确无路径；未将普通失败混入本次真实证据。

真实 Currency 事实：

- Decision 2 的最终 `QUERY_RESULT_CURRENCY` 显示 `occupancy_changed=true`、`raw_cost_changed=false`、`geometry_incompatible=true`；冻结 Occupancy 原点 `-1.65888`，当前原点 `-1.67238`。这是结构性几何变化，不能归因于 Raw-only 内容变化。
- Decision 4 的 trace 显示 `raw_cost_changed=true`、`occupancy_changed=true`、`geometry_incompatible=false`，仍触发当前实现的后置 `INPUT_REFRESH_REQUIRED:FORMAL_MAP_OR_COST_CHANGE`；该现象说明真实连续运行仍未证明可以安全接纳这种变化，不能称为“已解决”。
- Decision 3/5 使用 `ROLLING_PLANNER_MATRIX`，并记录 `ONLINE_ESTIMATE`；这些结果不能被解释为严格单快照全局最优。
- Phase 1/Phase 2 风险查询不适用于本算法；本轮是 `FULL_MATRIX_QUERY`，不是旧两阶段选择性查询，不能以 Phase 1/2 次数评价本方法。

导航原始证据显示：

- 目标 1 UUID `94bad68c...` 进入 `EXECUTING`，距离约 `0.31 m` 时按既有 `0.50 m` 近目标规则取消，Action 终态 `CANCELED`；取消后请求 Decision 2，并继续派发目标 2。
- 目标 2 UUID `069ca715...` 进入 `EXECUTING`，约 `0.16 m` 时正常取消；随后继续请求并派发目标 3。
- 目标 3 UUID `fd98aeec...` 被接受并进入运行，随后因本轮基础设施监测故障触发 Stop，终态为 `CANCELED`。
- 以上取消是导航状态证据中的 `CANCELING → CANCELED`，不是 Planner `ABORTED`；两类事件已分开统计。

Raw Costmap observer：`accepted=50,written=50`，`dropped_queue_full=0`，`dropped_write_failure=0`，shutdown `flush_complete=true`。因此本轮 Observer 产生了诊断证据，但它没有消除生产 Currency 对地图几何/内容变化的资格约束。

## 6. 首个异常、直接停止原因和无法恢复原因

1. 运行期间首个可归因的算法异常是 Decision 2 的后置 Currency 硬失效：Occupancy 原点发生变化，几何不兼容被正确识别；这不是 Raw-only 变化。
2. 该异常后 Explorer 没有立即终止 Episode，而是继续请求 Decision 3、派发目标 2，并继续到 Decision 5、派发目标 3，说明“首目标取消后无法接续”不是本轮的直接停止原因。
3. 本轮最终首个导致正式终止的基础设施事件，是 E1 后置指标汇总解析 `decision_3_traces.json` 时遇到非法 `inf`，随后 `runtime_stop_trigger.json` 记录 `INFRASTRUCTURE_FAILURE`。`outer_capture/runner_stderr.log` 给出 `json.decoder.JSONDecodeError: Expecting value: line 1 column 1041`。
4. 监测器触发 Stop 后，Stop 响应、IDLE、Oracle cleanup、Explorer/Benchmark/metrics/observer/tag 节点清理和容器移除均确认。由于本轮合同只授权一个有效 Episode，且该 Episode 已进入执行状态，不能重新 Start 作为补救。
5. 后续无法恢复的直接原因不是导航 Action 不确定，而是：本次唯一 Episode 已被基础设施故障终止，指标 finalizer `NOT_ADMITTED`，且不允许自动补跑第二个 Episode。

仍需后续源码修复但本轮未实施：所有正式 trace 的非有限浮点值必须序列化为 JSON `null` 或带明确状态的有限字段，并增加 finalizer 对 malformed trace 的有界错误报告；在没有新的用户授权前不重新运行 Bookstore。

## 7. 结论与下一步资格

- 本轮证明：`FULL_PLANCOST_DA_DIRECTION_V1` 可以在真实 Bookstore 中完成首个在线完整矩阵决策，并在首目标正常近目标取消后继续派发后续目标；这满足 `REAL_EXPLORATION_ENTERED`，但不构成完整探索性能证明。
- 本轮没有证明：自然 Frontier Exhaustion、成功返航、完整探索指标资格、所有滚动地图变化均可安全接纳，或新算法的完整 Episode 成功。
- 不能将 3 个目标的派发或一次成功 DP 选择写成方法优越性证据。
- 在修复 trace JSON 序列化、finalizer/closure 证据一致性并获得新的明确授权前，不具备下一次正式 Bookstore 运行条件。
- 不自动启动下一轮，也不修改 Word 正文。

## 8. 交付与证据完整性

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：本阶段使用的 Algorithm/Explorer 正式源码、测试、运行入口和阶段报告均在对应仓库；ROS/Jazzy、Nav2、Gazebo、Docker image 和大型原始证据属于已记录外部依赖。

`CORE_READINESS_EVIDENCE_COMPLETE: PASS`：身份、构建、Manifest、persistent lifecycle、readiness、参数门禁、Start/Stop/Cleanup 证据可读并有 SHA/Manifest 记录。

`FULL_DIAGNOSTIC_EVIDENCE_COMPLETE: PARTIAL`：原始 trace、导航 observer 和日志存在且可读，但部分派生索引将已存在的导航 observer 文件标记为未产生，且 malformed `inf/-inf` 使 finalizer 无法完成；因此只支持审计和故障定位，不支持完整指标准入。

本报告提交的小型文件：

- `TAG_CH2_FULL_PLANCOST_BOOKSTORE_CONTINUOUS_EXPLORATION_V3_REPORT.md`
- `TAG_CH2_FULL_PLANCOST_BOOKSTORE_CONTINUOUS_EXPLORATION_V3_REPORT.json`
- `TAG_CH2_FULL_PLANCOST_BOOKSTORE_CONTINUOUS_EXPLORATION_V3_EVIDENCE_INDEX.json`
- `TAG_CH2_FULL_PLANCOST_BOOKSTORE_CONTINUOUS_EXPLORATION_V3_DECISION_SUMMARY.json`
- `TAG_CH2_FULL_PLANCOST_BOOKSTORE_CONTINUOUS_EXPLORATION_V3_PLANNER_SUMMARY.json`
- `TAG_CH2_FULL_PLANCOST_BOOKSTORE_CONTINUOUS_EXPLORATION_V3_CURRENCY_SUMMARY.json`
- `TAG_CH2_FULL_PLANCOST_BOOKSTORE_CONTINUOUS_EXPLORATION_V3_NAVIGATION_SUMMARY.json`
- `TAG_CH2_FULL_PLANCOST_BOOKSTORE_CONTINUOUS_EXPLORATION_V3_EVENT_TIMELINE.json`

交付前 Git 工作区中的 5 个既有未跟踪审计文档不属于本任务，本次未纳入、未修改、未删除。
