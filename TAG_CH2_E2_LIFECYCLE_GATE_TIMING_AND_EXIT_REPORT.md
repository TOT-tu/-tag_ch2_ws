# TAG_CH2-E2-LIFECYCLE-GATE-TIMING-AND-EXIT-CLOSEOUT

状态：`OFFLINE_CLOSEOUT_COMPLETE_PENDING_GPT_REVIEW`

本轮严格未启动 Bookstore、Gazebo、Explorer，未发送 Explorer Start、ComputePathToPose 或 NavigateToPose。

## 1. P0 时间基准

修复前的确定性错误是 FINAL_CONFIRMATION 请求仍用 Gate 总运行时间扣减 30 秒阶段期限。现在每个阶段独立建立 `phase_started = monotonic()` 与 `phase_deadline = phase_started + phase_limit`；每个请求使用 `min(request_started + request_timeout, phase_deadline)`。最终阶段重新发送三个 GetState，不复用初始响应。

注入式单调时钟测试覆盖初始等待 17、45、175 秒后的独立 30 秒窗口，以及阶段边界响应。测试未真实等待这些秒数。

## 2. Shell 退出与清理

Gate 调用改为 `if python3 ...; then ... else gate_rc=$?; fi`，因此 RC 0、1、2、124 均保留。非零时写入 `lifecycle_gate_failed`、`RUNNER_CLEANUP_TRIGGER=PERSISTENT_LIFECYCLE_GATE_FAILED`，随后仍进入既有 cleanup；不再被 `set -e` 绕过分类。

## 3. Pending Future

Jazzy 实际 API 检查确认 `rclpy.client.Client.remove_pending_request` 存在且有文档。请求超时后，Gate 记录 `REQUEST_TIMEOUT`，调用该 API（若可用）并再尝试 `future.cancel()`；旧 Future 不进入下一验证轮。迟到响应不能覆盖新轮结果。受控 ROS 延迟服务测试覆盖超时和清理路径。

## 4. 状态来源与单调证据

Runner 现在记录 `lifecycle_gate_mode`、`lifecycle_state_source`、`lifecycle_gate_result`。CLI 模式来源为 `CLI`；持久模式来源为 `PERSISTENT_GET_STATE`。兼容状态变量来自 Gate 最终轮实际响应摘要，不再冒充 CLI 原始输出。Gate 写入实际 `first_all_active_monotonic_ns` 与墙钟时间，Runner直接转存，不通过墙钟伪造单调时间。

## 5. 实际专项测试

当前源码 SHA：`33a87f81dcce9763a53735b1690323078426428e`。

| 测试 | 实际命令 | 结果 |
|---|---|---|
| 阶段时间/新鲜轮次 | `cd scripts/e1 && python3 test_persistent_lifecycle_gate.py -v` | 6/6 PASS |
| RC 0/1/2/124 捕获 | `cd scripts/e1 && python3 test_lifecycle_gate_shell_exit.py -v` | 1/1 PASS |
| Runner 清理与失败阶段 | `python3 scripts/e1/test_runner_exit_diagnostics.py -v` | 7/7 PASS |
| 探针退出/只读矩阵 | `python3 scripts/e1/test_persistent_lifecycle_probe.py -v` | 3/3 PASS |
| E2 证据隔离 | `python3 scripts/e2/test_capture_e2_runner.py -v` | 3/3 PASS |
| Shell 语法 | `bash -n scripts/e1/run_e1_online.sh scripts/e2/run_e2_experiment.sh` | PASS |
| 受控 Jazzy GetState | `python3 scripts/e1/test_persistent_lifecycle_gate_ros.py`，ROS_DOMAIN_ID=229 | PASS |
| Jazzy ROS adapter CTest | `ctest --test-dir /tmp/out/build/tag_ch2_ros_adapter -R 'test_tag_ch2_(real_decision_oracle\|real_decision_probe_support\|online_admission)' --output-on-failure` | 3/3 PASS |

受控 ROS 测试覆盖 `UNCONFIGURED→INACTIVE→ACTIVE`、`ACTIVE→INACTIVE`、服务不可用、延迟超时、Active/Inactive Gate 判定。原始 stdout/stderr、退出码、SHA 和命令见私有证据仓库：`lifecycle_gate_timing_exit_closeout_20261204/`。

## 6. 交付边界

- `TIMING_FIX=VERIFIED`
- `EXIT_CODE_HANDLING=VERIFIED`
- `PENDING_REQUEST_HANDLING=VERIFIED`
- `CONTROLLED_ROS_TESTS=PASS`
- `BOOKSTORE_REPEATABILITY=GPT_REVIEWED`（沿用前序状态）
- `G0_G5` 本轮未重新运行真实环境，保持前序证据状态
- Explorer Start=0，Action submissions=0
- `EVIDENCE_REMOTE_READBACK=PASS`
- `CLEANUP=PASS`（受控测试进程均退出）

后续 2–3 次独立 Bookstore Readiness 验证前，不更新运行指南或将 persistent 模式列为正式默认；当前默认仍为 `cli`。以下资格继续保持：`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`、`COVERAGE_REFERENCE=NOT_VERIFIED`、`DATASET_ADMISSION=NOT_GRANTED`、`FORMAL_THESIS_STATISTICS=NOT_AUTHORIZED`。
