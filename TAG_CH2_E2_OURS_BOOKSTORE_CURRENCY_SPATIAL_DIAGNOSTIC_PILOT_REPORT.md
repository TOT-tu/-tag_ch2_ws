# TAG_CH2-E2-OURS-BOOKSTORE-CURRENCY-SPATIAL-DIAGNOSTIC-PILOT

状态：`INCOMPLETE / OBSERVABILITY_NOT_QUALIFIED`

本轮完成一次真实 Ours Bookstore Pilot。唯一确认的 Explorer Start 为 1 次；未发送第二次 Start，也未进入正式论文 episode。运行在 recovery 输入刷新预算耗尽后停止，随后 Stop 与 Cleanup 均确认。

## 结果

- G0 Preflight：PASS；最终 readiness：PASS；Persistent GetState：PASS。
- 正式参数回读：PASS，`raw_costmap_pair_observability_enabled=true`。
- Ours 方法参与：PASS。D1/D2 各执行 2 次 Phase 1、1 次 Phase 2 查询；Phase 2 的选择依据为 `RISK_SENSITIVITY`。
- D1/D2 的最终 DP 均采用 `WORKING` Matrix，版本分别为 2、3；不是 Baseline。
- D1/D2 各 3 次 Planner 查询均提交并被 `B3_CURRENT` 接纳；后续有 2 次 pre-submit 拒绝，原因是 Currency 未处于 CURRENT。
- NavigateToPose 提交 2 个，均取消，无成功；未出现自然 `FRONTIER_EXHAUSTED → RETURN_SUCCEEDED`。
- 首个结构化停止原因：`EXPLORATION_RECOVERY_EXHAUSTED:INPUT_REFRESH_COUNT_LIMIT`。不能把该结果统称为 Currency 失败：直接链条是 raw cost 变化导致 Currency stale，随后 Input Refresh/恢复预算耗尽。

## 空间证据与资格限制

真实运行写出 1 个完整 raw costmap pair：186166 bytes，冻结/current content version 38→39，同一几何 312×298，98 个 cell 变化，变化包围盒为 x=93..172、y=106..139。该 pair 的原始文件、事件 JSON 和 SHA 在外部 evidence root。

但运行时 observer 在每个 Decision 重建，导致跨 Decision 使用相同文件名并覆盖先前 pair。因此本轮只能证明一个 pair 的空间变化，不能证明完整 Currency invalidation 时间序列。已修复为 Decision/Freeze/Batch 唯一文件名；修复后完成 Debug 构建和 raw observer/deterministic ROS-chain 专项 CTest，但由于本轮已 recovery exhausted，合同禁止再次真实 Start，故该修复没有真实 ROS Pilot 复测资格。

## 证据路径

外部大型证据：`/home/robot/TAG_CH2_E2_OURS_BOOKSTORE_CURRENCY_SPATIAL_DIAGNOSTIC_PILOT_20261208/pilot_01/`

本仓库小型索引：`BOOKSTORE_ATTEMPT_LEDGER.csv`、`CURRENCY_INVALIDATION_TIMELINE.csv`、`RAW_COSTMAP_PAIR_MANIFEST.csv`、`RAW_COSTMAP_SPATIAL_CHANGE_SUMMARY.csv`、`DECISION_PLANNER_NAVIGATION_TIMELINE.csv`、`EXPLORER_RECOVERY_AND_STOP_AUDIT.csv`、`OBSERVABILITY_RESOURCE_AUDIT.csv`、`ACTION_TERMINAL_AND_CLEANUP_AUDIT.csv`。

实际 Pilot 源码 SHA 为 `8e87eee31f2216167ba43609c637153f64c65b3f`；后续 observer 唯一性修复 SHA 为 `25bb89c96aaf2c2ffd0f0305589a3fd06bc5af1c`。本报告不把后续修复冒充为真实 Pilot 的运行身份。

## 交付自审

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：正式 E2/E1 入口、参数门禁、observer 实现、测试和小型索引均在本仓库；Docker/ROS/Nav2、构建产物及大型原始日志按外部环境身份和路径记录。

`CORE_READINESS_EVIDENCE_COMPLETE: PASS`；`FULL_DIAGNOSTIC_EVIDENCE_COMPLETE: FAIL`，原因是跨 Decision raw pair 文件被覆盖，后续唯一性修复尚未获得真实 ROS 复测证据。

`ACCEPTANCE_EVIDENCE_INTEGRITY: FAIL`：强制的完整空间时间线和自然探索完成条件未满足，因此本任务不能标记 `COMPLETE`，也不具备进入下一阶段正式论文实验的条件。
