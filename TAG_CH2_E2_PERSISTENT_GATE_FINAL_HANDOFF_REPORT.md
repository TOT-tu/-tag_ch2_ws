# TAG_CH2-E2-PERSISTENT-GATE-FINAL-HANDOFF-FIX

## 状态

`FINAL_HANDOFF_COMPLETE_PENDING_GPT_REVIEW`

本轮完成Bookstore三模式Pilot前的离线Lifecycle Gate最终交接修复。没有启动Bookstore/Gazebo/Explorer，没有发送Explorer Start、`ComputePathToPose`或`NavigateToPose`。

## 生产路径修复

1. 新增 `scripts/e1/lifecycle_final_assertion.sh`，由 `run_e1_online.sh` 实际source并调用。CLI模式继续使用原有 `active [3]` 文本契约；Persistent模式只消费已由 `lifecycle_gate_result.py` 严格验证的最终GetState结果，完全不进入CLI正则。
2. Persistent模式删除所有人工 `planner_state="active [3]"`、`controller_state="active [3]"`、`navigator_state="active [3]"` 覆盖。日志字段来自真实最终轮，包含node、state_id、state_label、request_id、verification_round_id，并标记 `PERSISTENT_GET_STATE`。
3. Summary校验拒绝顶层数组/null/数字/字符串；最终确认阶段取最后一条实际记录，校验run_id、非空verification_round_id、严格节点集合、非空request_id、`ok=true`及`state_id=3`。不再跳过后续失败轮而接受更早成功轮。

## 生产Runner集成测试

`test_runner_persistent_gate_integration.py` 现在source同一个生产 `lifecycle_final_assertion.sh`，并通过实际验证器生成validation结果，再由该生产函数控制Readiness边界。测试不直接写入预期Readiness值。结构化case矩阵位于证据仓库 `case_matrix.json`。

正例2项：Persistent完整PASS进入Readiness；CLI三节点 `active [3]` 保持原行为。反例7项：Gate rc=1/2/124、顶层数组、最终轮缺失、run_id错误、Inactive节点，全部实际拒绝Readiness。另有CLI inactive文本反例，实际生产CLI函数拒绝。

Gate进程失败分类为 `PERSISTENT_LIFECYCLE_GATE_FAILED`，Gate rc=0但Summary/最终判定失败分类为 `PERSISTENT_GATE_RESULT_INVALID`；两类均保留非零退出码并触发cleanup边界测试。

## 验证矩阵

| 验收项 | 实际命令 | 结果 | 证据 |
|---|---|---|---|
| Summary类型/身份/状态验证 | `cd scripts/e1 && python3 test_lifecycle_gate_result.py -v` | PASS，6 tests | `summary_validation_tests.log` |
| 生产Runner最终函数集成 | `cd scripts/e1 && python3 test_runner_persistent_gate_integration.py -v` | PASS，4 tests | `runner_production_integration_tests.log` |
| CLI/失败cleanup/退出码 | `test_runner_exit_diagnostics.py -v`; `test_lifecycle_gate_shell_exit.py -v` | PASS，8 tests | `failure_cleanup_tests.log` |
| Gate/probe/query回归 | `test_persistent_lifecycle_gate.py -v`; `test_persistent_lifecycle_probe.py -v`; `test_lifecycle_query_diagnostics.py -v` | PASS | `affected_regression_tests.log` |
| Shell/JSON静态检查 | `python3 -m py_compile ...`; `bash -n run_e1_online.sh lifecycle_final_assertion.sh` | PASS | `cli_compatibility_tests.log` |
| Jazzy Debug构建 | `autonomous-exploration-benchmark:jazzy-harmonic`, Debug, `BUILD_TESTING=ON` | PASS，3 packages | `jazzy_debug_build_ctest_ros.log` |
| 核心CTest | `ctest --test-dir <build>/tag_ch2_path_refinement --output-on-failure` | PASS，16/16 | 同上 |
| 受影响adapter CTest | `ctest --test-dir <build>/tag_ch2_ros_adapter -E c4_3_c2_a_first_slot_gate_patch --output-on-failure` | PASS，22/22 | 同上 |
| 受控GetState ROS测试 | `python3 test_persistent_lifecycle_gate_ros.py` | PASS | 同上 |

完整adapter集合中的两个历史 `c4_3_c2_a_first_slot_gate_patch*` 测试仍依赖仓库外缺失的Problem manifest；本轮按指令未伪造该输入、未修改历史测试，受影响22项集合全部通过。

## 证据、身份与交付

实现及测试源码提交：`aa71a6dab575ddbdded78b11ef97c424e4259e83`。当前最终报告提交为 `388280980adda5afd5c94ba469533ba0a300ef1c`，远程 `origin/main` 已核对一致；后续仅有本勘误元数据提交时，将同步更新机器结果身份。

证据目录：

`/home/robot/TAG_CH2_E2_RUNTIME_RECOVERY_AND_FULL_EXPLORATION_20261130_EVIDENCE_REPO/persistent_gate_final_handoff_fix_20261204/`

证据仓库提交及远程readback：`51ae4482fc261750b3cf27cb5450edfc90c4d413`。

`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`

`COVERAGE_REFERENCE=NOT_VERIFIED`

`DATASET_ADMISSION=NOT_GRANTED`

`FORMAL_THESIS_STATISTICS=NOT_AUTHORIZED`

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`

尚未授权或验证真实Bookstore重复性运行；本轮不自动进入Pilot。
