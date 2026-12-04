# TAG_CH2-E2-BOOKSTORE-READINESS-REPEATABILITY-VERIFY

状态：`REPEATABILITY_PARTIAL_WITH_EVIDENCE`

本轮只验证 Bookstore 启动准入、持久化 Lifecycle Gate、初始/稳定 Readiness 和清理；未执行 Explorer Start、ComputePathToPose、NavigateToPose 或完整探索。

## 1. G0 修复与冻结

- 删除 `scripts/e1/run_e1_online.sh` 中对 `active [3]` 的人工覆盖；Persistent 模式继续使用最终 GetState 响应。
- 相关回归、shell/python 检查及受控 Jazzy GetState 测试均通过。
- 冻结算法实现：`ed2f7a7fff64c92649508edd111963637ec99e08`。
- Explorer 冻结源码：`7cbfeb61e448bb085af2dd8f31dc418bbe0f28e1`。

## 2. 固定环境

镜像为 `autonomous-exploration-benchmark:jazzy-harmonic`，实际镜像 ID 为 `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。三次容器均使用 `runc`、`bridge`、1 GiB `/dev/shm`、`ROS_DOMAIN_ID=221`、`ROS_LOCALHOST_ONLY=0`、`:0` X11 及只读 Xauthority 挂载；源码和部署清单为只读挂载。每次均为独立容器并在结束后删除。

容器检查中没有保存 `RMW_IMPLEMENTATION` 覆盖，且本轮没有保留容器内 `ros2 doctor`/RMW 查询输出，因此 `RMW_IMPLEMENTATION=NOT_VERIFIED`，不能以历史值代替本轮确认。这是本报告保持 PARTIAL 的原因之一。

每次正式运行均通过既有 `capture_e2_runner.py` 入口，使用 `--readiness-only --algorithm-id ORIGINAL_MRTSP --configuration scripts/e2/e2_pilot_configuration.json --scene bookstore --lifecycle-gate-mode persistent --source-revision 7cbfeb61e448bb085af2dd8f31dc418bbe0f28e1`；未传入 `--enable-lifecycle-probe`。固定环境变量为 `ROS_DOMAIN_ID=221`、`ROS_LOCALHOST_ONLY=0`、`DISPLAY=:0`、`QT_X11_NO_MITSHM=1`、`LIBGL_ALWAYS_SOFTWARE=0`。

G0 实际执行并通过：`test_lifecycle_gate_result.py`、`test_runner_persistent_gate_integration.py`、`test_runner_exit_diagnostics.py`、`test_persistent_lifecycle_gate.py`、`test_lifecycle_gate_shell_exit.py`，`bash -n`、相关 Python `py_compile`、`git diff --check`，以及受控 Jazzy `test_persistent_lifecycle_gate_ros.py`。

## 3. 三次实际运行

| Run | Benchmark 启动 | Gate | 首次 Active 延迟（单调时钟） | 初始 Readiness | 稳定 Readiness | TF | 清理 |
|---|---:|---|---:|---|---|---|---|
| R01 | 1 | PASS | 15.653482462 s | PASS | PASS | 三项均 PASS | PASS |
| R02 | 1 | PASS | 13.476696717 s | PASS | PASS | 三项均 PASS | PASS |
| R03 | 1 | PASS | 13.534358992 s | PASS | PASS | 三项均 PASS | PASS |

每次 `readiness_only_result.json` 均为 `READY_NO_START`，Explorer Start、ComputePathToPose 和 NavigateToPose 提交数均为 0。每次 Lifecycle 最终确认均来自 `PERSISTENT_GET_STATE`，planner/controller/bt_navigator 为 state id 3；初始及稳定 Readiness 均包含 `/clock`、SLAM、OccupancyGrid、global/local Costmap、TF 和规划/导航服务检查。

R01 在 Benchmark 启动前保留了两次捕获目录已存在错误和一次部署身份清单错误；这些失败未启动 Benchmark。修正后 R01 正式运行一次。因此本轮 Benchmark 实际启动总数为 3，而不是 6；无自动重试正式运行。

## 4. 清理与异常

三次均保存 `docker_cleanup_verification.json`，容器已删除且进程清理通过；`application_stop=NOT_RUN`、`start_request_state=NOT_SENT`、`oracle_cleanup=NOT_APPLICABLE`。Benchmark 日志中观察到 ROS_LOCALHOST_ONLY 弃用提示、Gazebo/SLAM 队列丢弃与 EKF 更新率警告，以及关闭时 RViz exit code -11；这些是观察到的环境现象，根因未在本轮确定，未被解释为算法故障。

`runner_exit_diagnostics.jsonl` 原文件为 root:root、0600。原始证据清单保留其字节数和 SHA-256，但当前宿主用户不能复制其内容；报告不把它描述为已读回。其余核心 JSON、日志、部署清单、容器 inspect 和清理验证已归档。

## 5. 证据与边界

原始证据目录：`/home/robot/TAG_CH2_E2_BOOKSTORE_READINESS_REPEATABILITY_20261204/`。

可提交证据目录：`bookstore_readiness_repeatability_20261204/`（证据仓库）。证据仓库最终提交为 `31d28962d13069a3c7d94a8ca24fab0b36cf5cdc`，`git ls-remote origin refs/heads/main` 已回读相同 SHA。派生汇总为 `TAG_CH2_E2_BOOKSTORE_READINESS_REPEATABILITY_SUMMARY.json`；机器结果为 `TAG_CH2_E2_BOOKSTORE_READINESS_REPEATABILITY_RESULT.json`。

本轮不能证明：`SOURCE_MAP_ASSOCIATION`、`COVERAGE_REFERENCE`、`DATASET_ADMISSION`、正式论文统计、完整探索期间 TF 稳定性或 DDS 底层问题已彻底消失。三次 Readiness 通过仅表示冻结配置下的有限启动重复性；不授予三模式 Pilot 自动授权。

## 6. 结论

Gate、初始/稳定 Readiness 和清理在 R01–R03 均通过，且未产生任何未授权 Action。由于 RMW 身份未被本轮直接确认、一个 root-only 原始诊断文件无法由当前用户读回，状态保留为 `REPEATABILITY_PARTIAL_WITH_EVIDENCE`，等待 GPT 审查，不自动进入三模式 Pilot。
