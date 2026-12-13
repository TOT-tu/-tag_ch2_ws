# TAG_CH2-EXPERIMENT1-FIRST-BOOKSTORE-REAL-C1-CAPTURE-PILOT

## 状态

`COMPLETE（正式交付）`

本报告仅覆盖本合同授权的 Bookstore S0/C1 pilot。工程链路真实通过；C1 原始问题经过严格重载后得到 2 个不同候选批次并选中 2 个。未执行 C2、C3、ComputePathToPose 参考查询或下一轮真实探索。`THESIS_SAMPLE_ADMISSION=NOT_GRANTED`，因为 C1 的 `source_map_association_status=NOT_VERIFIED`，且本轮没有论文级参考结果。

真实运行结束状态：

`CAPTURE_ENGINEERING_PASS / PROBLEM_DATA_PASS`（由保存原始证据上的 post-capture revalidation 得出）。

原始 runner 首次返回 `CAPTURE_ENGINEERING_PASS / NO_ELIGIBLE_PROBLEM`，原因是容器内适配器错误使用主机绝对 scene 路径，产生 `SCENE_STATIC_IDENTITY_NOT_VERIFIED`。该问题已用运行时 deployment identity 的 world/launch SHA 做最小修复；没有修改原始日志、Problem 文件或运行摘要，没有重新启动 Gazebo/Explorer。修复后的独立离线重载结果见外部 `post_capture_revalidation/`。

## 版本与运行身份

| 项目 | 实际值 |
|---|---|
| Algorithm runtime source SHA | `3c7bf1921d64d88f0701214768416767f2e34629` |
| Algorithm config `algorithm_source_revision` | `091e9ac32179fff18a33b3e22f27abfabfa1294f`（配置冻结前的代码 revision；实际部署 checkout SHA 单独由 identity gate 核验） |
| Configuration ID | `eac7d7baf8b02792936667bc9581ee793ee0814edcb16d27180584314eabfc33` |
| Explorer source SHA | `11bf6c2a542d05c924d1902e1e72588f9932ece2` |
| Image ID | `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59` |
| Actual RMW | `rmw_fastrtps_cpp` |
| ROS domain | `215` |
| Episode | `EXPERIMENT1_BOOKSTORE_S0_C1_85002` |
| Run identity | `run_id=85002` |
| Final deployment binary hashes | Explorer `bebc3a53…804296d`; control `3cf988cc…d4b6`; exporter `ecd4f063…9698c` |
| Explorer params SHA | `c974faf7…b03c4b` |
| Bookstore world SHA | `ff40af64…21498` |

部署身份、镜像、实际 RMW、参数、world、launch 和三个二进制均由同一 Jazzy runtime container 中的命令验证并通过。容器内 `xdpyinfo` 不存在；同用户 `glxinfo -B` 成功但 renderer 是 Mesa `llvmpipe`，因此不宣称 NVIDIA/GPU 硬件验证；没有切换渲染模式。

## G0—G8 门禁

| 门禁 | 状态 | 实际证据 |
|---|---|---|
| G0 合同、基线、唯一身份 | PASS | `plan_preflight.json`；85001 预启动失败后使用新身份 85002 |
| G1 图形/Xauthority/同用户容器 | PASS_WITH_DIFFERENCE | Host DISPLAY/Xauthority 通过；runtime GLX 为 llvmpipe，差异已记录 |
| G2 Jazzy Debug、Manifest、挂载和包来源 | PASS | `deployment_probe_command_output.txt`、3-package build |
| G3 双仓源码/二进制/参数/world/launch 身份 | PASS | `deployment_probe.json` 和 `identity_reservation/experiment1_runtime_identity.json` |
| G4 无 Gazebo preflight | PASS | plan/preflight 阶段 `gazebo_starts=0`，启动前 ROS graph 为空 |
| G5 Bookstore Persistent readiness | PASS | `environment_ready.json` 最终 PASS；所有 lifecycle 状态为 3，topic、clock、TF 和 NavigateToPose server 有效 |
| G6 真实参数服务回读 | PASS | `effective_capture_configuration_validation.json`：LIVE_ROS_PARAMETER_SERVICE_READBACK；autostart=false、control=true、candidate export=true、M=12、K=8 全部类型和值匹配 |
| G7 唯一 Explorer Start | PASS | attempt_02 `explorer_starts=1`；`start_requested=true`；没有第二次 Start |
| G8 Stop、Action 终态、Cleanup | PASS | `stop_status=PASS`、`active_nonterminal_goals_after_stop={}`、`no_post_stop_goal_dispatch=true`、三进程 cleanup 身份完整 |

## 真实 C1 结果

- 允许的 Gazebo pre-start 环境尝试：2 次；第 1 次在子进程创建前因容器 `PYTHONPATH` 缺少 `c4_3_configuration` 失败，`gazebo_starts=0`、`explorer_starts=0`、Action=0；第 2 次修复后完成真实运行。实际 Gazebo 启动 1 次，Explorer Start 1 次。
- Capture window 实际持续 `5.423022167 s`，因为达到严格 C1 问题后立即停止；上限为 90 s。
- Candidate batches：batch 1 为 M=3，batch 2 为 M=6，均来自同一 Explorer session，source revision 正确；重复 batch 被跳过 50 次。
- C1 exports：2/3；两个 `validation_report.json` 均 `PASS`，关系数分别为 9 和 36；两个 Problem 的 frozen roundtrip 均通过。
- 选择：2 个不同 batch 均为 `SELECTED`（上限 2）。选择仅依据 C1 身份、严格 loader、候选/关系完整性和 capture sequence，不消费 reference/risk/sensitivity/planner result。
- C1 的地图与 raw costmap 内容已保存；Problem manifest 明确 `freeze_currency_status=CURRENT`，但 `source_map_association_status=NOT_VERIFIED`，所以不提升为论文样本或严格地图一致性证据。
- 原始 C1 exporter 的 `capture_summary.json` 将被 Stop 时 launch 清理记录为 `terminal_reason=UNEXPECTED_EXPORTER_EXIT`；实际 exporter 进程 return code=0，两个 export 均完成，runner 的严格 `real_execution_summary.json` 为 `STRICT_ENGINEERING_PROBLEM_OBTAINED`。该不一致已原样保留并在结果 JSON 标注，不被改写为隐含 PASS。

## Navigation / planner / method boundary

- NavigateToPose dispatch：1 次，accepted callback=1，server goal=1；终态 status=5（在 Stop 期间取消），不是成功或 ABORTED。Stop 后没有非终态 goal，也没有后续 goal，因此“当前 goal 结束到新 goal 派发空档”在本轮为 `NOT_APPLICABLE`。
- C1 capture 没有提交 ComputePathToPose：`compute_path_submissions=0`；C1 Problem 中仅保存 planner configuration identity，不包含认证的 Planner result。
- C2 formal reference queries：0；C3 formal episodes：0；没有生成 reference cost matrix，不能宣称 C3、Risk/Sensitivity 或论文方法性能验证。
- `OURS_METHOD_PARTICIPATION=NOT_TESTED`；本轮使用普通 Explorer 运行生成共同 C1 候选批次，未运行 Ours 在线决策。`DECISION_OUTPUT_AVAILABLE` 与 `DECISION_QUALITY_VERIFIED` 均不适用。

## 测试和构建矩阵

| 检查 | 状态 | 结果 |
|---|---|---|
| Experiment1 Python 专项测试 | PASS | 33/33 |
| Algorithm/adapter Jazzy Debug build | PASS | 3 packages finished |
| 关键 C++ batch sampling CTest | PASS | `test_tag_ch2_batch_sampling` |
| 同一 runtime container `ldd -r` | PASS | 三个部署二进制无 `undefined`/`not found` |
| deployment identity plan preflight | PASS | `overall_configuration_match=true`；未保留 reservation/attempt |
| 真实 ROS C1 | PASS（工程） | Start=1、Stop=PASS、cleanup=PASS、C1 export=2 |
| C1→Experiment1 post-capture revalidation | PASS | strict records=2、selected=2、adaptation failures=0 |

## 失败分析与修复记录

1. 首个异常是启动前 Python 模块搜索路径缺失，不是 Currency、导航或 Planner 故障。直接停止原因是 C1 runner 在调用生产入口时抛出 `No module named 'c4_3_configuration'`；没有创建 attempt root、没有 Gazebo、Explorer 或 Action。修复是在 runtime container 中补齐已存在的 `scripts/c2,c3,c4,verification,experiment1` 路径，并使用新 run identity=85002。
2. 真实运行中的 readiness 在启动早期经历了预期的 Nav2 warming-up（lifecycle/topic/TF 尚未齐备），最终 `environment_ready=PASS` 后才发送 Start；因此没有把早期观察误判为持续 liveness 故障。
3. 原始 runner 的后处理异常来自 scene preflight 的主机绝对路径与容器路径不一致。修复只允许在 runtime configuration 的 deployment validation 为 PASS、且实际 world/launch SHA 与冻结配置一致时回退；缺失或不匹配仍 fail-closed。该修复由 33 个专项测试和不修改原始证据的容器离线重载验证。
4. 未发现 Planner query failure、Currency failure、Action 长时间 ACTIVE、错误候选接受或多模块耦合导致的真实运行中止。C1 scope 没有 Planner query，因此这些能力保持 `NOT_TESTED`。

## 交付边界与后续

本轮完成正式交付并停止。允许报告的结果是 C1 工程链路和 C1 原始数据捕获；不允许把这次单次 pilot 解释为 Ours 性能优越性、旧 Decision 最优性、Risk/Sensitivity 有效性或论文样本合格性证据。不得自动启动下一轮 Bookstore 或正式论文实验。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：本仓库提交了 runner、adapter、配置、测试和报告；Explorer、benchmark、Docker image、ROS/Jazzy、Nav2/Gazebo 属于外部已核验运行依赖，版本和 SHA 由外部 probe 索引记录。

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS_WITH_EXPLICIT_LIMITS`：原始运行日志和二进制/Problem 文件保留在仓库外；报告只提交小型报告、结果和证据索引。所有 PASS 均绑定到非空运行记录、状态转换、SHA 或严格 loader 结果；未将 NOT_VERIFIED 的地图绑定、未执行的 C2/C3 或未测试的 Ours 参与改写为 PASS。

## 外部证据

原始证据根目录：

`/home/robot/TAG_CH2_EXPERIMENT1_FIRST_BOOKSTORE_REAL_C1_PILOT_20261213`

证据索引：`evidence_index.json`，SHA-256 `8f892708cfa29871134c58596bfacab5c4cab7d9e2af2eb891cd542ae5101f67`。重点目录：

- `attempt_01/`：启动前 Python path 失败及唯一性登记；无 Gazebo/Explorer/Action。
- `attempt_02/attempt/`：真实 ROS 原始日志、状态、capture 和两个 C1 Problem。
- `attempt_02/post_capture_revalidation/`：修复后的只读严格重载和选择结果。
- `deployment_probe.json`、`deployment_probe_command_output.txt`、`plan_preflight.json`：同一 Jazzy runtime container 的身份和启动前证据。
