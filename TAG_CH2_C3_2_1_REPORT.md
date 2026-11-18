# TAG_CH2-C3-2-1 阶段报告

任务：`TAG_CH2-C3-2-1`

状态：`COMPLETE（正式交付，等待GPT审查）`

验收结论：`C3_2_1_ATTEMPT_CONTRACT_READY`

该结论仅表示批次、attempt、Action证据和不可变存储契约的离线实现通过；不表示真实M²批量查询完成，不授予L3，也不改变 `STRICT_ONLINE_MAP_COHERENCE=NOT_VERIFIED`。

## 1. 基准与范围

- 算法仓库基准：`f3f7ba3c7724398919ee8be27840fd42f94b9953`
- 探索器：`37db975e0ec26cba504a194b0d5dad2a22d6d012`，只读。
- 仅修改算法仓库新增的C3-2.1离线模块、测试、schema、检查脚本和本报告。
- 未修改C1/C2历史证据、C3-1矩阵身份/生成器、C++ Action执行器、统一代价、探索器或benchmark。
- 未启动ROS、Nav2、Gazebo、SLAM，未提交任何真实路径查询。

## 2. 实现文件与接口

`scripts/c3/batch_attempt_contract.py` 提供 `create_batch_plan()`、`validate_batch_plan()`、`attempt_identity()`、`build_attempt_manifest()`、`validate_attempt_contract()`、`publish_batch()`、`publish_attempt()`、`append_event()`、`replay_events()` 和 `validate_batch()`。

批次计划严格读取C1问题并验证C2 Context，按固定有向集合生成M²计划。attempt ID使用现有C1 canonical编码对 `{schema,batch_id,relation_identity,attempt_sequence}` 计算SHA-256；默认attempt number为1，query ID为正整数的离线分配，不使用旧的 `source*100+target+1`。

`TAG_CH2_C3_2_ATTEMPT_SCHEMA_V1.md`记录目录、字段、身份、Action/cleanup语义、事件状态和C3-2.2接口缺口。

`scripts/c3/tests/test_batch_attempt_contract.py` 使用固定C1问题和C2 Context建立明确标记的 `SYNTHETIC_TEST` fixture；不生成真实ROS证据。

`scripts/verification/run_c3_2_1_checks.sh` 是本阶段离线门禁入口。

## 3. Action状态合同

正式audit的Action字段分离保存：`observed_action_terminal`、`observed_planner_error_code`、`timeout_locked`、`effective_query_status`、`goal_sent`、`goal_accepted`、`action_terminal_confirmed`、`cleanup_status`、`cancel_requested`、`cancel_response_received`、`cancel_response_accepted`。

`SUCCESS`要求未锁定超时、原始 `SUCCEEDED+0`、最终SUCCESS、Goal接受、终态确认和cleanup=0。`NO_VALID_PATH`要求 `ABORTED+208`、未锁定超时和终态确认。`TIMEOUT`以客户端 `timeout_locked=true`为准，即使迟到原始终态为 `SUCCEEDED+0`，仍保持TIMEOUT且没有参考代价；cleanup=3只在确认终态并具有清理证据时允许。cleanup 1、2、4不能提升为可信完成状态。

已核对当前C++执行器：超时锁定后的结果构造可能不再保留迟到Action的原始终态和原始Planner错误码；cancel请求/响应字段也未作为当前probe的完整分离合同输出。本阶段没有修改C++执行器，也没有声称该缺口已解决。

C3-2.2必须新增的最小接口为：保留实际观察到的Action终态和原始Planner错误码，使其与timeout-locked后的effective status分离，并序列化cancel请求/响应证据。

## 4. 不可变发布与事件日志

批次和attempt均使用同文件系统私有staging、逐文件fsync、目录fsync、Linux `renameat2(RENAME_NOREPLACE)`、父目录fsync和发布后回读。已存在目标拒绝覆盖，失败只清理本次staging。

`batch_ledger.jsonl`支持 `BATCH_CREATED`、`QUERY_INTENT`、`QUERY_SUBMISSION_OBSERVED`、`ATTEMPT_COMMITTED`、`BATCH_STOPPED` 和 `BATCH_COMPLETED`。事件含连续序号、batch ID及适用的attempt/relation身份；重放拒绝重复关系、未知attempt、错误顺序、序号断裂、未知事件和损坏尾记录。

事件状态与路径结果状态分离：`NOT_QUERIED`、`IN_FLIGHT`、`COMMITTED`、`BLOCKED`、`RECOVERY_REQUIRED`不是Nav2结果。存在QUERY_INTENT但没有可信ATTEMPT_COMMITTED时保持 `RECOVERY_REQUIRED`，不得自动改为NOT_QUERIED或自动重试。

## 5. T1—T10验收矩阵

实际命令：

```bash
bash scripts/verification/run_c3_2_1_checks.sh \
  /home/robot/TAG_CH2_C1_FIXED_PROBLEM_VERIFY_20261115/real_bookstore_resume_02/problem_2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478 \
  /home/robot/TAG_CH2_C2_3_VERIFY_20261117/run/contexts/reference_context_3cfa9830e6b410c803c083dafffee0404227ab30b5fe1edf2e3ef20fa729d1bb
```

| 测试 | 验证内容 | 结果 |
|---|---|---|
| T1 | C1固定问题M²覆盖、排序、正反向独立 | PASS |
| T2 | batch/attempt身份、序号和query ID唯一 | PASS |
| T3 | 重复关系、attempt ID、query ID拒绝 | PASS |
| T4 | request/audit身份及SHA不一致拒绝 | PASS |
| T5 | SUCCESS与NO_VALID_PATH合法合成合同 | PASS |
| T6 | timeout lock + 迟到SUCCEEDED仍保持TIMEOUT | PASS |
| T7 | cleanup 1/2/4、缺少终态确认拒绝 | PASS |
| T8 | batch/attempt同名和并发发布不可覆盖 | PASS |
| T9 | QUERY_INTENT中断保持RECOVERY_REQUIRED；重复/损坏ledger拒绝 | PASS |
| T10 | SYNTHETIC_TEST保持NOT_GRANTED，不获得真实资格/L3 | PASS |

测试输出固定为：T1—T10全部PASS，`evidence_type=SYNTHETIC_TEST`，`real_ros_verified=false`，`qualification=C3_2_1_ATTEMPT_CONTRACT_READY`。

## 6. 门禁、依赖覆盖与边界

本阶段没有适配现有ROS CTest型 `verify_stage.py` 的stage清单；没有调用不存在的stage ID，也没有虚构统一门禁PASS。实际专用门禁 `run_c3_2_1_checks.sh` 已通过T1—T10。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

正式入口、schema、测试和本报告均进入本次提交；C1 loader、C2 Context验证器及其本项目依赖由基准提交跟踪。外部保留的仅是已记录路径的C1/C2证据和临时测试日志，没有正式流程依赖仓库外自编写脚本。

- 不修改C3-1参考矩阵schema和 `reference_matrix_id`算法。
- 本阶段不伪造C2-3历史attempt。
- C3-2.2仍需把分离的原始Action终态、Planner错误码和cancel证据接入真实C++查询输出，再实现实际调度。
- C3-2.3/C3-3的批量真实查询、正式参考矩阵和L3资格均未开始。
- 严格在线地图同源仍为 `NOT_VERIFIED`。
