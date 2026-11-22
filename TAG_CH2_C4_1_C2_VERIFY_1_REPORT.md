# TAG_CH2-C4-1-C2-VERIFY-1

## 状态

`BLOCKED`（一次性真实查询授权已消耗；安全门禁在 Action 提交前阻断，未自动重试）

本阶段没有授予 `C4_1_C2_VERIFY_1_REAL_ACTION_GATE_PASS`，也没有生成 L3 或正式参考矩阵。

## 身份与边界

- 算法仓库：`/home/robot/tag_ch2_ws`，真实执行时 HEAD：`e2bf58854487f6d3a2aedde6c3142c35bdb2cfa2`。
- 探索器仓库：`/home/robot/frontier_exploration_ros2`，HEAD：`37db975e0ec26cba504a194b0d5dad2a22d6d012`。
- Docker：`autonomous-exploration-benchmark:jazzy-harmonic`，ID：`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。
- Probe：`tag_ch2_controlled_query_probe`，SHA-256：`58538298dea4f745ac079fc6d666808babaf92062c54c02d757b823cb06b1ec0`。
- C1 problem：`5eea582d2cba674b2832e1409d4923d867d9f60ec5f43313b83095b45dcb1126`。
- 固定关系：`0→2`。正式计划解析得到 `relation_index=1`、`planned_sequence=1`、`query_id=2`；未手工重排。
- 未启动 Explorer，未发送 `NavigateToPose`，未执行 M² 或第二次 Action。

## PREPARE_ONLY

实际入口：

```bash
scripts/c3/run_c4_1_c2_verify_1.sh \
  --problem <C1 problem directory> \
  --output /home/robot/TAG_CH2_C4_1_C2_VERIFY_1_PREPARE_20261123_02
```

结果文件：
`/home/robot/TAG_CH2_C4_1_C2_VERIFY_1_PREPARE_20261123_02/run/run_result.json`

结果：

- C1 Loader、受控 Context、Graph、Planner identity：`PASS`。
- H0 双次 Costmap 内容一致：`PASS`。
- `0→2` 正式关系身份：`PASS`。
- `action_submission_count=0`：`PASS`。
- 环境有界清理：`PASS`。

## 唯一真实执行尝试

实际入口：

```bash
scripts/c3/run_c4_1_c2_verify_1.sh \
  --problem <C1 problem directory> \
  --output /home/robot/TAG_CH2_C4_1_C2_VERIFY_1_REAL_ACTION_20261123_01 \
  --execute-one-action
```

原始证据目录：
`/home/robot/TAG_CH2_C4_1_C2_VERIFY_1_REAL_ACTION_20261123_01/run/diagnostic_request_bundle/work/291d7308e2c4c7c57ba6ffe8ee9b1e9c36a437390e3d1163f6b5ca3deb196b0f/`

关键原始字段：

- `controlled_query_audit.json` SHA-256：`b15a3df25d3c5175afceaff9a68f848d1d60cf2118c2fc09ebfc71b36d09ba0c`。
- `controlled_request.json` SHA-256：`6c5c27b03999e0e75ec52799ddcd4fec2fb8472bf0f5a3180b0808fccb23e46d`。
- `status=STOP_INVALID`。
- `failure_reason=GRAPH_DISCOVERY_TIMEOUT: map source identity mismatch`。
- `graph_confirmation.status=GRAPH_SOURCE_IDENTITY_MISMATCH`。
- `submission_count=0`；因此没有 Goal、没有 Action 终态、没有路径、没有参考代价，也没有 Execution Proof 或 L1/L2 资格。
- 环境 `cleanup_audit.json`：`status=PASS`，所有受控进程已结束且服务/发布者已清理。

该样本是 Action 提交前的安全阻断，不应解释为 `NO_VALID_PATH`、Nav2 规划失败或真实路径失败。因本阶段是一次性授权，未执行重试。

## 入口实现与已知入口缺陷

新增并已提交：

- `scripts/c3/c4_1_c2_verify_1_single_action.py`
- `scripts/c3/run_c4_1_c2_verify_1.sh`

入口复用 `C3RealControlledQueryRunner`、`ControlledPlannerEnvironment.run_prebound_controlled_query` 和正式 Probe；不创建 `C3BatchCoordinator`，不循环关系，只有显式 `--execute-one-action` 才允许一次 Runner 调用。

唯一执行后发现 Python 入口把 `RunnerResult` 的字段误当作顶层字段读取，造成入口在保存审计摘要前抛出 `AttributeError`。原始 Probe audit 已完整落盘，且其 `submission_count=0` 与清理证据可独立核查。该读取缺陷已在工作区修正，但修正发生在唯一真实执行之后，未用修正后的代码伪造或重跑真实证据。

## 验收矩阵

| 项目 | 结果 | 证据 |
|---|---|---|
| V1 身份认证 | PASS | PREPARE `source_identity.json`、Probe SHA、Context manifest |
| V2 严格冻结 Request | PASS | PREPARE `non_executed_preview.json`，正式 `relation_index=1` |
| V3 Graph/H0 提交前门禁 | BLOCKED | 唯一执行 `controlled_query_audit.json` |
| V3 Action 一次提交 | NOT_RUN | Graph 身份门禁前 `submission_count=0` |
| V4 独立 Proof/路径/代价复验 | NOT_RUN | 无 Action 终态和路径 |
| 清理 | PASS | `environment/cleanup_audit.json` |

## 依赖覆盖与未验证项

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：正式入口及其 Python/Shell 依赖已纳入算法仓库；Docker、ROS Jazzy、Probe 安装树和 C1 原始问题属于已记录的外部部署/输入证据。修正后的结果读取逻辑尚未由真实 Action 运行验证。

仍未验证：真实 `ComputePathToPose` 终态、路径、独立统一代价、Execution Proof、L1/L2，以及任何 L3 条件。需要重新授权后，才可针对 Graph 身份发现问题设计下一次单独验证；本报告不自动申请或执行重试。
