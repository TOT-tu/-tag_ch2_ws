# Lifecycle Gate 测试报告

任务：`TAG_CH2-E2-LIFECYCLE-QUERY-RELIABILITY-FIX`

源码基准：算法 `13cae26e8ebc45e7d006f28023046ae39bdfaa66`，Explorer `7cbfeb61e448bb085af2dd8f31dc418bbe0f28e1`。测试环境为 Jazzy Debug 镜像 `autonomous-exploration-benchmark:jazzy-harmonic`（`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`）。

## 实际命令与结果

| 项目 | 命令 | 结果 | 证据类型 |
|---|---|---|---|
| Gate 状态矩阵/跨轮新鲜度 | `cd scripts/e1 && python3 test_persistent_lifecycle_gate.py -v` | 4/4 PASS | `SYNTHETIC_TEST` |
| 诊断探针矩阵 | `python3 scripts/e1/test_persistent_lifecycle_probe.py -v` | 3/3 PASS | `SYNTHETIC_TEST` |
| Runner 清理/身份回归 | `python3 scripts/e1/test_runner_exit_diagnostics.py -v` | 7/7 PASS | `SYNTHETIC_TEST` |
| E2 capture 回归 | `python3 scripts/e2/test_capture_e2_runner.py -v` | 3/3 PASS | `SYNTHETIC_TEST` |
| Shell/语法 | `bash -n scripts/e1/run_e1_online.sh scripts/e2/run_e2_experiment.sh` | PASS | `STATIC_REVIEW` |
| Jazzy ROS adapter CTest | `ctest --test-dir /tmp/out/build/tag_ch2_ros_adapter -R 'test_tag_ch2_(real_decision_oracle\|real_decision_probe_support\|online_admission)' --output-on-failure` | 3/3 PASS | `SYNTHETIC_TEST` |
| 受控 ROS GetState 替身 | `python3 scripts/e1/test_persistent_lifecycle_gate_ros.py`（Jazzy 容器，ROS_DOMAIN_ID=229） | PASS：Active 与 Inactive 均实际调用 `GetState` | `SYNTHETIC_TEST` |

受控 ROS 测试的服务端实际创建三个 `lifecycle_msgs/srv/GetState` 服务；Inactive 案例返回非零，不是手工设置最终 Gate 结果。

## 反例覆盖

- Planner/Controller/BT Navigator 任一非 Active：拒绝。
- `SERVICE_NOT_AVAILABLE`、`REQUEST_TIMEOUT`：当前轮拒绝。
- 旧轮 Active 不会与新轮响应拼接；只有同一轮三个新鲜响应全部为 `ACTIVE(3)` 才通过。
- Executor/Context 退出由探针显式处理 `ExternalShutdownException`，`rclpy.shutdown()` 仅在 `rclpy.ok()` 时调用。
- `--enable-lifecycle-probe` 未指定时不启动旁路探针；非法 `--lifecycle-gate-mode` 明确返回非零。

## 当前限制

受控测试不是 Bookstore 真实环境；真实验证结果见阶段报告和私有证据仓库。未改变 180 秒初始期限、30 秒最终确认期限、Readiness 检查范围、RMW/DDS、Nav2、SLAM 或 Explorer 策略。
