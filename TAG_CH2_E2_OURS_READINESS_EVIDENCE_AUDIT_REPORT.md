# TAG_CH2-E2-OURS-READINESS-EVIDENCE-AUDIT-AND-CONFIGURATION-FREEZE

## 审计结论

本轮严格只读审计，没有启动新的 ROS/Gazebo、没有发送 Explorer Start、没有执行 NavigateToPose、ComputePathToPose 或新的 Ours Decision，也没有重新运行测试或修改历史证据。

最终状态：`PARTIAL`。

74002 原始文件本身均存在、可读取、JSON/JSONL 可解析，topic、76 项参数、Persistent lifecycle、Start 边界和 cleanup 内容均与上一轮报告的核心数值一致。但 `evidence_manifest.json` 只登记了 8 个文件，没有登记本任务要求的关键 topic、parameter、start-gate、lifecycle、process identity 和 readiness result 文件。按任务合同，这些项目不能被提升为完整 `PASS`，配置冻结只能标记 `READINESS_CONFIGURATION_PARTIALLY_VERIFIED`。

## 运行与 Git 身份

| 项目 | 审计值 | 判定 |
|---|---|---|
| Algorithm 构建源码 | `33a448416f0f3c123dd694ade997cf12a11c4ae0` | SOURCE_CODE_VERIFIED |
| Algorithm 最终 HEAD | `b0873d894d255b171f1db675efd5d2cbdb750e61` | 与构建 SHA 不同但仅增加三份文档/profile |
| Explorer | `ec26b870c93dc75aa5c8e33da1f51a1a8bfa81e5` | PASS_REPORTED；与 runtime fingerprint/manifest 一致 |
| 构建 | Debug | Manifest 字段一致 |
| 镜像 | `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59` | fingerprint 一致 |
| ROS / Domain / RMW | Jazzy / `222` / `rmw_fastrtps_cpp` | fingerprint 一致 |
| Run ID | `74002` | Registry 唯一登记 |

`git diff 33a4484..b0873d8` 仅包含：

- `TAG_CH2_E2_OURS_TOPIC_VISIBILITY_RECOVERY_REPORT.md`
- `TAG_CH2_E2_OURS_TOPIC_VISIBILITY_RECOVERY_RESULT.json`
- `TAG_CH2_OURS_RUNTIME_PROFILE_CANDIDATE_V1.json`

当前工作区原有的 5 个用户未跟踪文件未被修改或纳入本轮。

## A：原始 Evidence 审计

原始路径：

`/home/robot/TAG_CH2_E2_OURS_TOPIC_VISIBILITY_RECOVERY_74002_EVIDENCE/readiness_attempt_01/`

Evidence Manifest SHA256：`7a4559c386610040937ac202766f06d6c4cbf75e894bc3e6be4bded4094acf73`；登记文件数 8。以下关键文件均实际存在并重新计算 SHA256，但未被该 Manifest 登记，因此在“Manifest 覆盖”维度为 `EVIDENCE_NOT_VERIFIED`：

| 相对路径 | 文件 SHA256 | 内容核验 | Manifest 覆盖 |
|---|---|---|---|
| `outer_capture/runner_exit_status.json` | `e0b19d71e69a1aa199541d75e60f0a8e67208090d893eafeca3361732cb5042c` | JSON 有效，exit=0，timeout=false | EVIDENCE_NOT_VERIFIED |
| `episode/prestart_topic_checks.jsonl` | `eff4334628a7c9b8e73250fe0ccb49ea98cf8e637cb0fce6f311b7a9c8557b7b` | 2 行 JSONL，有效 | EVIDENCE_NOT_VERIFIED |
| `episode/prestart_topic_decision_request_stdout.txt` | `55ad1a683883719b23809d072ab53914b087d754f38087e68bb39a6f4061369b` | 类型/count 正确 | EVIDENCE_NOT_VERIFIED |
| `episode/prestart_topic_decision_result_stdout.txt` | `5ae5142aa5fa3c9971223eb46eebbab3f947daca7e81ea77bb71942c4e96bab3` | 类型/count 正确 | EVIDENCE_NOT_VERIFIED |
| `episode/prestart_parameter_readback.json` | `0c9f52bb2c1d457d88ca08c1131f8b9a08e145ce3303d9162cd6384766927063` | 76 项逐项 PASS | EVIDENCE_NOT_VERIFIED |
| `episode/prestart_start_gate_audit.json` | `ab3974c3d08e5a2137540f1519f6c513348cd9e5ed7ba14cd74d5b88bb6b8f44` | gate PASS，顺序有效 | EVIDENCE_NOT_VERIFIED |
| `episode/persistent_lifecycle_gate_validation.json` | `85a59fab36b55dbf7e835084ce673bf232b64623debbc16161318e408a265c38` | Persistent GetState PASS | EVIDENCE_NOT_VERIFIED |
| `episode/explorer_process_identity.json` | `d3fe07ccfcf04226507be7ef764d2d17d9fff0f17193f83cdf530d297ae8d3aa` | `/deployment` executable/mapping | EVIDENCE_NOT_VERIFIED |
| `episode/tag_ch2_process_identity.json` | `012198afe23015bcd73551dd2f3bbfabf3092f3f1f2fff25228c95064459b07e` | `/deployment` executable | EVIDENCE_NOT_VERIFIED |
| `episode/readiness_only_result.json` | `6b4dfbc9e4250a2a445ee861b831c2a355fd65e5dd006ec2ce0afa7eec442b15` | READY_NO_START | EVIDENCE_NOT_VERIFIED |
| `episode/process_cleanup_summary.txt` | `200a78d9a5ea28caeaebb735b87cf44ff01f977c7ce1c080539ce8215d192f37` | all started identities confirmed terminated | EVIDENCE_NOT_VERIFIED |
| `runtime_environment_fingerprint.json` | `e67faaf8c85bd5efb968415b9cd5f94f6a692dc200d6143c613210ea6d140a98` | fingerprint PASS | EVIDENCE_NOT_VERIFIED |

### Topic

原始 stdout 实际内容为：

- `decision_request`: `Type: frontier_exploration_ros2/msg/TagCh2DecisionRequest`, `Publisher count: 1`, `Subscription count: 1`。
- `decision_result`: `Type: frontier_exploration_ros2/msg/TagCh2DecisionResult`, `Publisher count: 1`, `Subscription count: 1`。

两行 JSONL 均 `check_status=PASS`、`exit_code=0`、`timed_out=false`，对应 stderr 均为空。因此 topic 的原始命令结果为 PASS；但因为上述文件未被 Evidence Manifest 登记，最终 `Topic 原始证据=PARTIAL`。topic 输出没有所属节点名称，不能从数量反推节点身份。清理后再执行的 verbose 查询得到 `Unknown topic`，不用于本次 readiness 判定。

### 76 项参数

独立读取 `prestart_parameter_readback.json` 的实际数组，而非只信 summary 字段：

- `/frontier_explorer`: 44 项，44 个唯一名称，全部 `status=PASS`、`reason=MATCH`。
- `/tag_ch2_online_decision_node`: 32 项，32 个唯一名称，全部 `status=PASS`、`reason=MATCH`。
- 合计 76 项，唯一名称 76，类型和值全部匹配，无重复、缺失或替代条目。
- `parameter_spec_count=76`，JSON schema/algorithm/run/source revision 与运行身份一致。

重点值实际为：`tag_ch2_decision_mode=tag_ch2_refinement`、`tag_ch2_selection_strategy=two_stage_ours`、candidate export=true、legacy path=false、baseline fallback=true、`query_budget=3`、`dp_budget=32`、`phase1_alpha=0.4`、M=12、K=8、`planner_use_start=true`、required source revision=`ec26b870…`、`autostart=false`、`use_sim_time=true`。参数回读在 start gate audit 中显示先于 authorization/start attempt。

因此参数内容本身为 PASS；按 Manifest 覆盖规则，最终“76 项参数”验收记为 `PARTIAL`。

### Start、Action、Planner 与 Cleanup

原始文件显示：`readiness_only_result.status=READY_NO_START`、`explorer_start_sent=false`、`action_submission_count=0`；episode request 为 `READINESS_ONLY`、`real_ros_start_count=0`、`real_action_submission_count=0`。稳定 readiness 文件的 `navigate_goal_submission_count=0` 与 `planner_goal_submission_count=0`。`process_cleanup_summary.txt` 明确 `start_request_state=NOT_SENT`，Explorer、launch、benchmark、metrics、control session、TAG_CH2 进程均 `CONFIRMED` terminated；Oracle 状态为 `ORACLE_IDLE_CONFIRMED`，且因未确认 Start 未发送 Stop。

这足以支持“报告为零且原始 readiness/cleanup 结构记录为零”的结论；没有独立 Action 事件流。control session 日志有退出时的 rclpy timeout/shutdown traceback，但 cleanup summary 和进程身份清理记录仍显示进程已终止。因此该项不是 FAIL，而因 Manifest 未覆盖和缺少独立 Action 流记为 `PARTIAL`。

### 时间顺序

可由原始单调时钟核验的顺序为：

1. benchmark 启动：`21927731242094`；
2. Persistent gate first all active：`21940045792401`；
3. decision_request topic check：`21971130131252 → 21971603220396`；
4. decision_result topic check：`21971670897910 → 21972145935233`；
5. parameter readback：`21972476752719 → 21975011500344`；
6. start authorization：`21975298736423`，start attempt audit timestamp `21975298736854`；
7. E2/E1 完成：outer end wall time `1796912904.908422`；
8. cleanup enter：runner diagnostics monotonic `21975.492596791`，随后 cleanup summary 为各进程 confirmed terminated。

没有为缺少时间戳的 cleanup 文件补造时间。

## B：身份与测试口径

Runtime Profile 中四个源码文件的当前字节 SHA 与 Profile 一致：

- `scripts/e2/e2_pilot_configuration.json`: `4be1336f…`
- `scripts/e2/config/tag_ch2_online_explorer_ours.yaml`: `cd56e03f…`
- `src/tag_ch2_ros_adapter/launch/tag_ch2_online_decision.launch.py`: `efcd5906…`
- `scripts/e1/prestart_topic_check.sh`: `d846ae4a…`

`33a4484 → b0873d8` 仅新增上一轮交付文档，没有改变上述生产配置/脚本。Manifest 与 runtime fingerprint 的源码 SHA、进程 `/deployment` 路径及 embedded revision 字段一致；但临时 build overlay 已不存在，无法在本轮重新读取和 hash 三个二进制文件，故生产身份为 `PARTIAL`，不是 FAIL。

### 测试数量差异

差异已解释如下：

- `6/6`：上一轮新增写失败场景后的专项 `scripts/e1/test_prestart_topic_checks.py`，静态测试文件正好有 6 个 test method。
- `9/9`：上一轮报告中的“受影响回归”，由 2 个 `test_runner_prestart_gate_integration.py`、4 个 `test_lifecycle_query_diagnostics.py`、3 个 `test_persistent_lifecycle_probe.py` 组成；这就是上一轮正式报告和结果 JSON 应保留的数字。
- `19`：后续交付命令中的更宽聚合，包含 8 个 runtime guard 和 11 个 E2 online readiness closeout 测试；它不是 9 项受影响回归，也不是上一轮真实运行证据。本轮没有重跑测试来替代历史证据。

因此“测试数量一致性”判定为 PASS，但上一轮报告的 `9/9` 不应改写成 `19/19`。

## C：配置冻结

新增 `TAG_CH2_OURS_READINESS_CONFIGURATION_FREEZE_V1.json`，只记录配置身份和证据，不成为新的参数入口。由于关键原始文件没有被 Evidence Manifest 覆盖、二进制无法独立重哈希、topic 所属节点未记录，冻结状态为：

`READINESS_CONFIGURATION_PARTIALLY_VERIFIED`

这表示这套配置曾有真实运行的零 Start readiness PASS 内容，可作为下一次 Ours 诊断 Pilot 的候选基准；不表示完整探索、Currency、Phase 1/Phase 2、导航、Planner 或性能已验证。下一次仍必须重新核查源码、部署、实际参数、Persistent lifecycle 和安全门禁，不能跳过。

## 最终验收分类

| 验收项目 | 状态 |
|---|---|
| Evidence 完整性 | PARTIAL |
| Topic 原始证据 | PARTIAL |
| 76 项参数 | PARTIAL（原始内容逐项 PASS，Manifest 覆盖缺失） |
| 生产身份 | PARTIAL |
| Start 与 Action 计数 | PARTIAL |
| Cleanup | PARTIAL |
| 测试数量一致性 | PASS |
| Ours 配置冻结 | PARTIALLY_VERIFIED |

交付结果 JSON：`TAG_CH2_E2_OURS_READINESS_EVIDENCE_AUDIT_RESULT.json`。

本任务完成后停止。不启动新的 Bookstore，不修改 Currency，不自动进入下一次 Pilot。
