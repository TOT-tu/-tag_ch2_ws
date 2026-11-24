# TAG_CH2-C4-3-C1-PILOT-CAPTURE-PREPARATION

## 状态

`COMPLETE（离线准备完成，未执行真实 Pilot，等待 GPT 审查）`；分类：`PILOT_CAPTURE_PREPARATION_COMPLETED`。

本阶段没有启动 ROS、Gazebo、SLAM、Explorer 或受控 Planner，没有发送 `ComputePathToPose`/`NavigateToPose`，没有新 Batch、L3 或正式数据集。下一阶段仍需独立授权。

## 身份

- 算法基线：`ddac1010be63106a8dc5dcf0b1c17dfed16d9180`；本阶段最终提交见 Git 信息。
- 探索器：`37db975e0ec26cba504a194b0d5dad2a22d6d012`，未修改。
- 选择协议 ID：`aee7705019f76e21ce16aefc3c187412ef829f8dac6bae7a04c1b6fe5a798716`，未改变。
- 冻结采集配置 ID：`c5b2d1764f4bfc18a8d906d24dd2a8228144d757bdf4133d7d31f1c42a7b6a7b`。
- 配置文件：`TAG_CH2_C4_3_PILOT_CAPTURE_CONFIGURATION_V1.json`；其语义身份不含路径、PID、时间戳或容器名。

## CP-A：RUN-1 收尾

`TAG_CH2_C4_1_C2_VERIFY_4_SERVICE_DISCOVERY_FIX_RUN1_REAL_20261124` 的 Batch manifest、Ledger、9 条 Attempt 的 manifest/request/audit/proof/qualification/liveness 已原样复制到 `TAG_CH2_C4_3_C1_PILOT_CAPTURE_PREPARATION_ARTIFACTS/historical_run1_batch/`，并以 `export_manifest.json` 绑定源路径和 SHA-256；没有修改历史文件。历史 Graph 37/1819、22/1060、27/1315 回归由生产验证器复核通过。

Graph 验证器现在支持显式分类版本/配置约束、非有效观察清空稳定性累计，并拒绝确认期限之后的追加观察。提交统计在 Ledger 已观察提交而 Audit 不完整时返回 `UNKNOWN`；`coordinator_run_count` 与逐边 `runner_invocation_count` 分离。RUN-1 shell 入口增加实际容器删除核查字段。旧历史 `deployment_preflight.json` 未被改写，新入口使用 Python JSON 序列化。

## CP-B/C：通用采集、身份和选择冻结

新增 `scripts/c4/c4_3_pilot_capture.py` 与 `scripts/c4/c4_3_validate_pilot_capture.py`。生产离线路径通过 `read_c1_problem()` 读取真实 Problem，校验 manifest 的实际 `effective_horizon`、严格 M² 有向关系集合和 Problem ID；不再信任调用方自填 `c1_valid`。capture metadata 逐字段绑定 `environment_id`、`episode_id`、`capture_sequence`、`problem_id`，冲突或缺失不会获得选择资格。

首个合格选择严格按实际 `capture_sequence` 升序：目标 M 不匹配保留 `NOT_SELECTED_TARGET_M_MISMATCH`，首个合法记录为 `SELECTED_PRE_QUERY`，后续为 `NOT_SELECTED_AFTER_FIRST_ELIGIBLE`。`capture_attempts.json`、`capture_records.csv` 和 `selection_result.json` 通过新目录原子无覆盖发布，并附 SHA manifest。测试产物明确标记 `SYNTHETIC_TEST_ONLY`，不冒充正式 Pilot 文件。

## CP-D：诊断及资格接入

严格 C1 有效、metadata 完整但参考资格缺失的案例进入正式 `C4_DIAGNOSTIC_ONLY` registry，缺 metadata 的记录保持 pending，不生成 `experiment_input.json`。新案例来源、Context、Batch、矩阵和 A/B 风险资格仍必须由既有正式验证器提供；本阶段没有授予任何新案例资格。A/B 仍保持 `ORIGINAL_FROZEN_INPUT` 与 `CONTROLLED_INPUT_VARIANT` 独立。

## CP-E：通用参考入口

新增 `scripts/c4/run_c4_3_pilot_reference_batch.sh` 作为下一阶段入口的准备门禁。它要求冻结 `selection_result` 和配置身份，在无 ROS 模式下生成合法 `reference_entry_preflight.json`；没有 `SELECTED_PRE_QUERY`、镜像身份或选择身份时在 ROS 初始化前拒绝。当前入口明确为 `PREPARATION_ONLY_NOT_EXECUTED`，不会提交 Action。RUN-1 入口的容器删除核查改动保留，真实删除状态仍需下一次在线运行验证。

## CP-F：测试验收矩阵

| 项目 | 结果 | 证据 |
|---|---|---|
| CP-T1 RUN-1 原始证据/Graph 回归 | PASS | `historical_run1_batch/`、`historical_graph_regression.json` |
| CP-T2 提交统计/前置门禁 | PASS | 新离线测试结果 |
| CP-T3 协议/配置/C1 绑定 | PASS | `capture_configuration_validation.json` |
| CP-T4 M²/effective horizon | PASS | `validate_capture_record()` 生产路径 |
| CP-T5 身份冲突 | PASS | `capture_identity_test_result.json` |
| CP-T6 首个合格选择/失败保留 | PASS | `selection_freeze_test_result.json` |
| CP-T7 不可覆盖冻结发布 | PASS | `capture_identity_test_result.json` |
| CP-T8 诊断 registry/pending 分离 | PASS | `diagnostic_registration_test_result.json` |
| CP-T9 新案例/A-B独立门禁 | PASS | 诊断与资格组合回归 |
| CP-T10 通用入口/无 ROS 预检 | PASS | `reference_entry_preflight_payload.json` |
| CP-T11 采集到资格离线控制流 | PASS | CP-T1—T10 联合测试 |
| CP-T12 必要静态检查/Git覆盖 | PASS | `py_compile`、`bash -n`、显式 staged diff |

执行命令：

```bash
python3 scripts/c4/tests/test_c4_3_c1_pilot_preparation.py ...
python3 scripts/c4/tests/test_c4_3_b_selection_protocol.py ...
python3 scripts/c4/tests/test_c4_3_a_case_assembly.py ...
python3 scripts/c3/tests/test_c4_1_c2_verify_4_service_discovery_fix.py
python3 -m py_compile scripts/c4/*.py scripts/c4/tests/test_c4_3_c1_pilot_preparation.py
bash -n scripts/c3/run_c4_1_c2_verify_4_service_discovery_fix_run_1.sh scripts/c4/run_c4_3_pilot_reference_batch.sh
```

## 遗留与边界

`TAG_CH2_OPEN_ISSUES.md` 已更新 SR-OPEN-1—7、A-OPEN-1—5、B-OPEN-1—3 的实际状态。严格地图同源、真实新 Pilot 参数、容器删除在线状态、跨冻结能力和论文实验仍为 `NEEDS_ONLINE_VALIDATION`/`OPEN`；历史 M=3 不计入新 Pilot，不生成替代矩阵。

下一阶段执行计划见 `TAG_CH2_C4_3_C2_PILOT_EXECUTION_PLAN_V1.md`。当前不进入 C4-3-C2。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：新增 Python/Shell 入口、配置、测试、台账、报告和小型结构化证据均纳入算法仓库；真实地图、ROS 原始运行目录、Docker 镜像和系统库留在仓库外并以身份记录。
