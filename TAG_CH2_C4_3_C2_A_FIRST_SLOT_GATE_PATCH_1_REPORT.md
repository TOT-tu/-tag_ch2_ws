# TAG_CH2-C4-3-C2-A-FIRST-SLOT-GATE-PATCH-1

## 状态

`COMPLETE（离线七项定点修复及验收完成，等待GPT源码审查）`

本轮未启动 Gazebo、bookstore、Explorer、Nav2 或任何真实 Action：

```text
GAZEBO_ENVIRONMENT_START_COUNT = 0
REAL_EXPLORATION_ENVIRONMENT_START_COUNT = 0
EXPLORER_START_REQUEST_COUNT = 0
FORMAL_PILOT_EPISODE_COUNT = 0
REAL_NAVIGATE_TO_POSE_SUBMISSIONS = 0
REAL_COMPUTE_PATH_SUBMISSIONS = 0
REAL_FORMAL_CAPTURE_VERIFICATION = NOT_RUN
DATASET_ADMISSION = NOT_GRANTED
SOURCE_MAP_ASSOCIATION = NOT_VERIFIED
```

## 基线与缺陷复现

基线：`26f1fccf589d87c56a9a1ff35eb0fa50700db893`。

上一轮专项夹具的 `make_attempt()` 缺少
`effective_configuration_validation.overall_configuration_match`，实际生产
`metadata_from_event()` 因此返回 `EFFECTIVE_CONFIGURATION_MISMATCH`，非空选择数为
0。该失败已保留在
`TAG_CH2_C4_3_C2_A_FIRST_SLOT_GATE_PATCH_1_ARTIFACTS/baseline_reproduction.json`；
没有用手工 PASS 字段掩盖失败，修复后的正向夹具通过同一生产路径重新生成配置事实。

## 七项修复

| FIX | 实际修改与生产入口 | 结果 |
|---|---|---|
| FIX-01 | `run_episode()` 读取 `attempt/runtime/process_cleanup.json`；保存并校验 Docker remove 返回码、删除后 inspect 不存在事实；`qualify_attempt()` 缺失/失败清理拒绝资格。 | PASS |
| FIX-02 | `qualify_episode()` 统一接受 `STRICT_TARGET_M_OBTAINED`、`NAVIGATE_GOAL_LIMIT_REACHED`、`C1_EXPORT_LIMIT_REACHED`、`EXPORT_LIMIT_REACHED`、`CAPTURE_DEADLINE_REACHED`；`C1_EXPORTER_EXITED`、显式 error 失败。 | PASS |
| FIX-03 | `records_from_capture()` 计算 deployment∧episode∧problem 配置资格；`validate_capture_record()` 不再用 metadata 覆盖该结果；完整选择链验证配置失败不会入选。 | PASS |
| FIX-04 | 最终 Episode 资格要求来源、Start、导出数量、终止、限制、时长、Stop/Action、清理全部成立；失败映射为 `EPISODE_QUALIFICATION_FAILED` 并阻止后续 slot。 | PASS |
| FIX-05 | `validate_pilot_freeze()` 使用只读 `records_from_capture(..., write_metadata=False)`，重新读取运行摘要、清理和原始事件；正常配置不匹配保留为排除记录；选中不匹配仍拒绝。 | PASS |
| FIX-06 | 正式入口要求显式 `first-slot` 或 `resume-remaining`；首槽按资格暂停/阻断；恢复执行 P02–P09，不重跑 P01；批次 run_id 唯一持久化；九槽合成冻结执行独立复验。 | PASS |
| FIX-07 | 新增 `clock_progresses()`，按相邻观察及最近 steady 时间窗口判断推进；不再只比较首尾时刻。 | PASS |

## 实际测试

```bash
python3 scripts/c4/tests/test_c4_3_c2_a_first_slot_gate_patch_1.py
python3 scripts/c4/tests/test_c4_3_c2_a_first_slot_gate_patch.py
python3 scripts/c4/tests/test_c4_3_c2_a_source_identity_gate.py
python3 scripts/c4/tests/test_c4_3_c2_a_new_pilot_capture.py
python3 scripts/c4/tests/test_c4_3_c2_a_exporter_recovery.py
python3 scripts/c4/tests/test_c4_3_c2_a_pilot.py
python3 -m py_compile scripts/c3/run_c4_1_c1_real_capture.py scripts/c4/*.py scripts/c4/tests/*.py
```

全部实际退出码为0。

关键正向闭环：

- 合法非空选择数：`1`；
- 合法非空原始来源复验：`PASS`，两条源事件记录、metadata 只读哈希不变；
- 首槽调用：`PILOT-01`；
- 恢复调用：`PILOT-02` 至 `PILOT-09`，无重复首槽；
- 最终九槽合成冻结：`PASS`，9条记录并完成独立来源重建；
- 合成证据类型：`SYNTHETIC_TEST_ONLY`，未授予正式参考准入。

## 证据与完整性

小型结构化证据位于：

`TAG_CH2_C4_3_C2_A_FIRST_SLOT_GATE_PATCH_1_ARTIFACTS/`

包括基线失败、修复后输出、七项验收映射和首槽/恢复调用序列。大型历史 Problem、Docker、ROS 原始日志及部署产物仍保留在仓库外。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`

## 尚未验证

- 真实首槽及正式九槽采集尚未执行；
- 真实地图同源仍为 `NOT_VERIFIED`；
- C4-3-C2-B 及后续参考/风险阶段未授权。

下一步：`GPT_SOURCE_REVIEW_REQUIRED`。不自动启动真实首槽。
