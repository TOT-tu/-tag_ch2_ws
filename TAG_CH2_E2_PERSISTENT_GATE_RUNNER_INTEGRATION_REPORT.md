# TAG_CH2-E2-PERSISTENT-GATE-RUNNER-INTEGRATION-CLOSEOUT

## 状态

`INTEGRATION_CLOSEOUT_COMPLETE_PENDING_GPT_REVIEW`

本轮仅完成持久化 Lifecycle Gate 到 E1 Runner 的离线交接收尾。没有启动 Bookstore、Gazebo、Explorer，也没有提交任何 `ComputePathToPose` 或 `NavigateToPose` Action。

## 修改

- `scripts/e1/lifecycle_gate_result.py`：生产与测试共用的 Summary 完整性验证器。
- `scripts/e1/run_e1_online.sh`：持久模式在 Gate rc=0 后必须通过验证器；失败分类为 `PERSISTENT_GATE_RESULT_INVALID`，触发原有 cleanup，禁止 Readiness；成功时从验证后的最终确认轮保留真实 `GetState` 字段、request ID 和 verification round ID。
- `scripts/e1/test_lifecycle_gate_result.py`：缺失、损坏、身份、schema、阶段、终态、节点集合及状态失败反例。
- `scripts/e1/test_runner_persistent_gate_integration.py`：生产交接分支契约测试，调用正式验证器并核对 Readiness 允许/拒绝、验证输出和状态来源。

此前的 `planner_state="active [3]"` 等人工覆盖已删除。持久结果现在标注 `state_source=PERSISTENT_GET_STATE`；无效交接事件也保留该来源、错误原因和 cleanup trigger。

## 交接门禁

只有同时满足以下条件才允许继续：Gate 进程 rc=0；Summary 存在且 JSON/schema/run_id/mode/status 合法；`INITIAL_WAIT` 和 `FINAL_CONFIRMATION` 均为 true；同一 run_id 的最终确认轮存在且 `passed=true`；三个且仅三个节点均为 `ok=true,state_id=3`。任一条件失败均写出验证结果 JSON 的 `status=INVALID` 与具体原因，并阻断 Readiness。验证器不会把初始轮结果与最终轮拼接。

## 测试矩阵

| 项目 | 实际命令/环境 | 结果 | 证据 |
|---|---|---|---|
| Summary 完整校验及负例 | `cd scripts/e1 && python3 test_lifecycle_gate_result.py -v` | PASS，5 tests | `summary_validation_tests.log` |
| Runner 交接生产分支契约 | `cd scripts/e1 && python3 test_runner_persistent_gate_integration.py -v` | PASS，2 tests | `runner_integration_tests.log` |
| Gate 时间/轮次回归 | `python3 test_persistent_lifecycle_gate.py -v` | PASS，6 tests | `lifecycle_runner_regression_tests.log` |
| Shell 退出码/cleanup | `python3 test_lifecycle_gate_shell_exit.py -v` | PASS，1 test | 同上 |
| Runner 诊断 | `python3 test_runner_exit_diagnostics.py -v` | PASS，7 tests | 同上 |
| Persistent probe/query 回归 | `python3 test_persistent_lifecycle_probe.py -v`, `python3 test_lifecycle_query_diagnostics.py -v` | PASS | 同上 |
| Jazzy Debug 构建 | `autonomous-exploration-benchmark:jazzy-harmonic`，Debug、`BUILD_TESTING=ON`、导出 compile commands | PASS，3 packages | `jazzy_debug_build_target_ctest_ros.log` |
| 核心 CTest | `ctest --test-dir <build>/tag_ch2_path_refinement --output-on-failure` | PASS 16/16 | 同上 |
| 受影响 adapter CTest | `ctest --test-dir <build>/tag_ch2_ros_adapter -E c4_3_c2_a_first_slot_gate_patch --output-on-failure` | PASS 22/22 | 同上 |
| 受控 ROS GetState | `python3 test_persistent_lifecycle_gate_ros.py`，同一 Jazzy 容器 | PASS | 同上 |

未过滤的 adapter 24项集合中，两个历史 `c4_3_c2_a_first_slot_gate_patch*` 测试因缺少仓库外固定 Problem manifest 失败；该输入不属于本轮交接功能，也未被伪造或补造。受影响的 22项集合实际全通过，完整失败输出保留在同一原始日志中。

Debug 编译数据库未发现 `-DNDEBUG` 或 `/DNDEBUG`。容器镜像 ID 为 `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。

## 证据与身份

原始日志和机器清单位于仓库外证据仓库：

`/home/robot/TAG_CH2_E2_RUNTIME_RECOVERY_AND_FULL_EXPLORATION_20261130_EVIDENCE_REPO/persistent_gate_runner_integration_closeout_20261204/`

证据仓库提交：`424289c4d582d9a77a1dcfe8f87c3916a23aa961`，远程 `main` 已核对一致。算法实现及测试提交为 `37b83d06472072a9940673b8d0d3d2efcb377b50`；最终算法提交为 `6ce286afab9d730b3ad33652d9d8066d4ec35f0c`，`origin/main` 已核对一致。Explorer 保持 `7cbfeb61e448bb085af2dd8f31dc418bbe0f28e1`。

算法仓库工作区仅保留此前用户已有的两个未跟踪 E1 报告/结果文件；本轮授权文件均已提交。未修改或纳入这些文件。证据仓库另有此前未跟踪的历史诊断文件，也未修改或纳入本轮提交。

本轮计数：真实仿真 0、Explorer Start 0、ComputePathToPose 0、NavigateToPose 0。`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`、`COVERAGE_REFERENCE=NOT_VERIFIED`、`DATASET_ADMISSION=NOT_GRANTED`、`FORMAL_THESIS_STATISTICS=NOT_AUTHORIZED`。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`

正式运行前仍需 GPT 审查；本轮不自动进入 Bookstore 或后续 E2 阶段。
