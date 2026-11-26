# TAG_CH2-C4-3-SINGLE-EPISODE-CAPTURE-RUN-1

## 状态

`INCOMPLETE`；最终分类：`PRE_START_GATE_BLOCKED`。

RUN-A 的 shell 初始化修复已实际通过，RUN-B 的非阻塞验证与安全检查已实现并通过；但唯一正式采集路线在 benchmark 启动前被冻结部署身份门禁阻断，未取得科学案例。

## RUN-T1～T3

| 项目 | 结果 | 实际证据 |
|---|---|---|
| RUN-T1 Shell 预检 | PASS | `docker run --rm --network none ...`；容器实际 `source /opt/ros/jazzy/setup.bash` 与部署 overlay，导入 `rclpy/yaml`，runner self-test/help、包发现及配置检查均成功；退出码 0。原始日志：`/home/robot/TAG_CH2_C4_3_SINGLE_EPISODE_CAPTURE_RUN1_PREFLIGHT_190141/preflight.log` |
| RUN-T2 范围/窗口 | PASS | `python3 scripts/c3/tests/test_c4_3_single_episode_capture.py`；实际调用 `inspect_problem`、`capture_window_is_valid`、候选范围函数，M=1/5 拒绝，M=2/3/4 接受，窗口边界及历史 M=2 Problem 通过。 |
| RUN-T3 安全路径 | PASS（离线/预检范围） | `python3 -m py_compile ...`、runner `--self-test`、RUN-A 容器预检；正式采集循环未进入，因此真实运行安全状态为 `NOT_VERIFIED`。 |

## RUN-B 修改

- `simplified_pilot` 与 `engineering_verification` 互斥。
- 简化模式使用 2≤M≤4；保留 90 秒 Exporter 时间字段约束。
- 严格 C1 验证在简化模式改为单个 `Popen` 子进程并由主循环轮询，不再在实时采集循环同步阻塞 60 秒。
- 采集循环增加 benchmark 与 Explorer 非预期退出检查；Exporter Trigger 前增加存活检查。

## RUN-C 实际结果

RUN-T1 通过后执行正式 runner。实际 runner 日志均为：

```text
C4_1_C1_CAPTURE_FATAL: DEPLOYMENT_CONFIGURATION_MISMATCH
```

容器内独立调用 `validate_deployment` 的实际结果见 `TAG_CH2_C4_3_SINGLE_EPISODE_CAPTURE_RUN_1_ARTIFACTS/deployment_validation.json`：

- image、参数文件、SLAM/Nav2 配置、benchmark launch 及安装文件摘要匹配；
- `source_checkout_verified=false`：容器内冻结源码 checkout revision 为空；
- `build_source_revision_verified=false` / `embedded_source_revision_verified=false`：安装 Explorer executable 未嵌入期望 revision；
- 因此 `overall_configuration_match=false`，runner 在 benchmark 启动前安全拒绝。

观察到两个独立的正式 runner attempt 目录，均只有 `host_runner.log` 和创建的空 attempt 目录，未启动 benchmark、Explorer、Exporter，未发送 Explorer Start 或 Nav2 Action。为避免超出授权，之后不再启动或重试。

## 科学数据与边界

`ACTUAL_CANDIDATE_BATCH_COUNT=0`、`ACTUAL_SUCCESSFUL_EXPORT_COUNT=0`、`STRICT_C1_VALID_COUNT=0`、`SELECTED_CASE_COUNT=0`。`FORMAL_EPISODES_CONSUMED` 按实际正式 runner 启动尝试记录为 2；不存在非空采集成果。

`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`、`REFERENCE_QUERY_SUBMISSION_COUNT=0`、`REFERENCE_QUALIFICATION=NOT_RUN`、`RISK_EXPORT=NOT_RUN`、`DATASET_ADMISSION=NOT_GRANTED`。

## Git 与依赖覆盖

`RUNTIME_ALGORITHM_SHA=c0369e9fb9f619e66627d807561b258fb1e296e4`。运行前源码已提交并推送，运行期间未修改源码。正式入口及新增测试均在 Git；Docker、ROS、冻结部署和大型原始日志留在仓库外并已记录身份。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`（项目自有运行入口覆盖通过）。
`ACCEPTANCE_EVIDENCE_INTEGRITY: FAIL`（真实 episode 强制项被部署身份门禁阻断，不扩大为 PASS）。

报告及小型结构化证据仅记录实际失败，不授予案例资格。下一步需新的授权任务修复/重建带有可验证 source identity 的部署，不能在本任务内更换部署或自动重试。
