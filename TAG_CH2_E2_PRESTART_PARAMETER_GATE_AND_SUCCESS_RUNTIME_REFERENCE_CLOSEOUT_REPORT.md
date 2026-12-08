# TAG_CH2-E2-PRESTART-PARAMETER-GATE-AND-SUCCESS-RUNTIME-REFERENCE-CLOSEOUT

状态：`COMPLETE_PENDING_GPT_REVIEW`

本轮严格未启动真实 Bookstore、Gazebo、Explorer，未发送真实 Start、NavigateToPose 或 ComputePathToPose。完成了 Start 前正式 ROS 参数回读阻塞门禁、隔离 ROS/Fake 节点验证、E1/E2 Preflight 回归，以及 Original/Heuristic 成功运行参考和共同 Playbook 固化。

## P0 结果

`scripts/e1/run_e1_online.sh` 在 `require_control_service`、在线 Topic 检查之后且 `control_request START` 之前调用 `scripts/e1/prestart_parameter_gate.py`。门禁从正式 ROS 参数服务读取 `/frontier_explorer`；Heuristic 还读取 `/tag_ch2_online_decision_node`。它根据生产 YAML、E2 配置和正式 Launch 覆盖项生成参数清单，逐项校验 bool/integer/double/string 类型和值、算法源码 revision、Run ID 绑定和查询预算。

门禁通过后写入 `prestart_parameter_readback.json`，再以同一宿主机单调时钟写入 `prestart_start_gate_audit.json`。只有 `readback_completed_monotonic_ns < start_attempted_monotonic_ns` 且所有项目 PASS 才允许唯一 Start；失败时 Start count=0 并进入现有清理路径。Original 不要求在线 TAG_CH2 节点；Preflight 不要求运行参数节点；Readiness-only 回读但不发送 Start。

## P1 参考文档

- `TAG_CH2_ORIGINAL_BOOKSTORE_SUCCESSFUL_RUNTIME_REFERENCE_V1.md`：分别保留 2026-12-07 identity verify 与 2026-12-06 pilot R2 两个历史 Original 成功样本，不拼接不同 SHA/Episode。
- `TAG_CH2_HEURISTIC_BOOKSTORE_SUCCESSFUL_RUNTIME_REFERENCE_V1.md`：保留 2026-12-08 Heuristic `FRONTIER_EXHAUSTED → RETURN_SUCCEEDED`，并明确 `PRESTART_PARAMETER_READBACK_TIMING_NOT_VERIFIED` 历史缺口。
- `TAG_CH2_BOOKSTORE_ORIGINAL_HEURISTIC_RUNTIME_PLAYBOOK_V1.md`：固化环境、身份、Preflight、Persistent readiness、Start 前门禁、监测、成功判据和清理链路，明确两模式差异。

用户提供的 `TAG_CH2_Original_Heuristic_Bookstore_成功运行配置与复现规范_V1_20261208.md` 作为组织草案读取并逐项与源码、当前配置和历史报告核对；未直接覆盖提交。历史报告只支持其明确记录的字段；历史配置逐文件 SHA 缺失的地方标记 `NOT_VERIFIED`，当前配置 SHA 不冒充历史 SHA。

## 测试矩阵

| ID | 入口/测试 | 实际断言 | 状态 |
|---|---|---|---|
| T1/T2 | `test_prestart_parameter_gate.py` | Original/Heuristic 全参数匹配 | PASS |
| T3–T10 | 同上 | autostart、budget、strategy、revision、类型、缺失、超时/失败语义拒绝 | PASS（门禁单测及 ROS 服务失败路径） |
| T11/T12 | Runner audit 集成测试 | 旧结果不参与；完成时间晚于 Start 不授权 | PASS |
| T13 | `test_prestart_parameter_gate_ros.py` | Original 无 Algorithm 节点仍可回读 | PASS |
| T14/T15 | `test_runner_prestart_gate_integration.py` | PASS 恰好一次 START；FAIL 为零次 | PASS |
| T16/T17 | E1/E2 readiness/preflight tests | Readiness-only/Preflight 不发送 Start | PASS |
| T18 | cleanup/lifecycle integration tests | 现有清理和失败保留行为 | PASS |
| E1/E2 | Jazzy container Preflight | E1 invoked、Manifest valid、Preflight PASS、Start/Action=0 | PASS |

实际证据摘要文件：`prestart_parameter_gate_tests.log`、`original_parameter_readback_tests.log`、`heuristic_parameter_readback_tests.log`、`runner_preflight_regression.log`、`cleanup_regression.log`、`source_revision_validation.log`。

## G1–G22 验收

全部要求已写入机器可读 Result JSON 的 `acceptance_matrix`，包括生产入口、实现位置、测试命令、实际断言、观察结果、证据范围和状态。G22 明确为本轮真实 Bookstore/Start/Action 次数均为 0；这不是遗漏，而是当前合同禁止真实运行。

`PRODUCTION_ALGORITHM_UNCHANGED: PASS`；`EXPLORER_PRODUCTION_SOURCE_UNCHANGED: PASS`；`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`；`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`。

本轮相关文件已显式暂存并提交；最终推送状态将在本报告随后的 delivery-state 提交中核对。

## 未混淆的历史限制

上一轮 Heuristic 成功运行仍保持其原结论：探索和返航成功，但 Start 前完整参数回读时序当时未验证；本轮门禁修复和隔离验证不能 retroactively 改写该历史 Episode，也不授予新的真实运行权限。下一阶段只有在新合同授权后，才可用本门禁执行真实运行。
