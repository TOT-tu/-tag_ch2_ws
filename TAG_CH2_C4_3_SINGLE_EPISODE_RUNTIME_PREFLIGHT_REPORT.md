# TAG_CH2-C4-3-SINGLE-EPISODE-RUNTIME-PREFLIGHT

## 状态

`COMPLETE`（本轮仅完成运行前修复与预检；未授权、未执行 EP01）。

## PF-1 / PF-6 权威入口

新增唯一宿主机入口：`scripts/c4/run_c4_3_single_episode_capture.sh`。本轮仅允许 `--preflight`；默认不启动真实探索，`--real-execution-authorized` 明确拒绝并要求新授权任务。

该入口实际挂载算法仓库、冻结 Explorer checkout 和部署目录，设置两个显式 `safe.directory`，采用 `set +u` 初始化 ROS overlay，并调用生产 runner 的 `--deployment-preflight-only`。预检容器使用 `--network none`，未启动任何 ROS 节点。

## PF-2 / PF-3 身份根因与修复

RUN-1 失败的空 checkout/embedded revision 结果来自诊断挂载冻结源码到非参数父目录，并且诊断命令未设置项目级 `safe.directory`；同时 Explorer executable 本身没有 revision 字符串，正确身份位于 `libfrontier_exploration_ros2_node.so`。本轮将冻结 checkout 挂载到 `/workspace/frontier_exploration_ros2`，配置两个项目路径 safe.directory，并复用生产 `embedded_source_revision()` 的 node-library fallback。

实际容器内 `git rev-parse --verify HEAD` 返回：`37db975e0ec26cba504a194b0d5dad2a22d6d012`，node library 读取到同一 revision，`validate_deployment()` 的全部检查及 `overall_configuration_match` 均为 true。

## PF-4 / PF-5 生产修复

- 修复 `owned[0].poll()` 为统一的 `owned_process_alive(entry)`，实际读取 `(name, process, stream)` tuple 中的进程对象。
- 简化模式取消实时严格 C1 验证及 pending 验证队列；采集阶段仅按成功导出、导航数量、90 秒窗口和安全进程状态停止。
- Stop、终态与清理完成后，按 `capture_events.jsonl` 原始顺序逐个运行严格 C1 验证，再选择首个 2≤M≤4 且时间窗口有效的 Problem。
- 新增采样修订：`TAG_CH2_C4_3_SIMPLIFIED_CAPTURE_DESIGN_V1_AMENDMENT_1.md`。
- 修正历史 XR 三条记录的完整 `session_id#batch=1` 候选批次身份；保留同一工程 episode 事实。

## 专项测试

| 项目 | 结果 | 证据 |
|---|---|---|
| PF-T1 | PASS | 权威入口实际 Docker 预检，退出码 0；`...RUNTIME_PREFLIGHT_192514/preflight.log` |
| PF-T2 | PASS | `test_c4_3_single_episode_capture.py`，真实 subprocess poll 存活/退出及停止边界断言 |
| PF-T3 | PASS | 同一生产选择与窗口路径；严格验证已明确延后到 Stop 后 |
| Python/脚本检查 | PASS | `py_compile`、`bash -n`、runner `--self-test`、入口 `--help` |

## 运行边界与依赖覆盖

本轮实际计数全部为 0：benchmark、Gazebo、Explorer、Exporter、Explorer Start、NavigateToPose、ComputePathToPose、正式 capture container。预检容器已退出并清理。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`。权威脚本、生产 runner、专项测试、修订文档、CSV 和本报告均纳入算法仓库 Git；Docker、ROS 系统库、冻结 checkout、部署二进制及预检原始日志作为外部依赖记录身份和路径。

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`（仅针对本轮运行前修复和预检；不表示真实采集已验收）。

仍需新的明确授权才能执行 EP01；本轮不自动启动 EP01、EP02 或任何参考查询。
