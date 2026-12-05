# TAG_CH2-E2-PILOT-METRIC-ADMISSION-CLOSEOUT

Status: `METRIC_ADMISSION_CLOSEOUT_COMPLETE_PENDING_GPT_REVIEW`

本轮完成指标资格后处理、连续里程边界、Collector Ready及Explorer事件专项补强。生产后处理入口为 `scripts/e2/finalize_episode_metrics.py`：读取原始 episode request、collector metrics/status、runner status、cleanup summary，调用 `scripts/e1/analyze_e1_runtime.py::analyze()`，再调用 `validate_completion_crosscheck()`。交叉核验嵌套 `episode_completion`、Episode 完成/返航成功/CONFIRMED、返航 UUID、dispatch ID 和 terminal status=4；runner 退出码单独保留，不被指标结果覆盖。

## 证据与实现

- Odometry 仅由单一累计来源提供；事件边界使用有界线性插值。
- 全区间检查时间倒退、frame 变化、间隔阈值 `2.0 s`、连续段及速度一致性 `3.0 m/s`；跨段或不连续时距离为 `NOT_MEASURED`，时间仍独立保留。
- Collector Ready 只有在有效 `/clock`、`/odom`、事件订阅、Episode 身份及新鲜 PID/ready 文件均满足后才为 true。
- Explorer 生产节点专项测试直接触发生产回调并验证每 episode 只发布一次 `FRONTIER_EXHAUSTED`。

## 实际测试矩阵

| 项目 | 命令/环境 | 结果 |
|---|---|---|
| 生产指标资格后处理 | `python3 scripts/e2/test_metric_admission.py` | PASS，3/3 |
| 边界与连续性 | `python3 scripts/e2/test_episode_metric_boundary.py` | PASS，11/11 |
| 受控ROS传输 | `python3 scripts/e2/test_episode_metric_ros_transport.py`，Jazzy，ROS_DOMAIN_ID=22 | PASS；ready=true，3事件，125s/30m |
| Explorer生产事件 | Jazzy Debug `colcon test --packages-select frontier_exploration_ros2` | PASS，166/166 |
| 回归 | `test_experiment_metrics.py`, `test_monitor_regression.py`, `test_analyze_e1_runtime.py`, `test_e2_online_readiness_closeout.py`, `test_capture_e2_runner.py` | PASS |
| 静态检查 | `py_compile`, `bash -n`, `git diff --check` | PASS |

负例覆盖 UUID 不匹配、runner 非零、odometry discontinuity、跨 segment 距离拒绝；均实际得到预期非接纳/不可测状态。历史三模式合同已更新为 Explorer `87e32da84764c55a178aee89950564b0849d0463` 与算法测试实现 `e1171b4783f513a16d4671eb57a6107b3afc0605`。

本轮受控ROS测试使用合成Publisher，不是Bookstore真实Explorer transport；真实Bookstore、Gazebo、SLAM、Nav2、Explorer Start、ComputePathToPose、NavigateToPose均未启动，故真实在线指标能力仍为 `NOT_YET_OBSERVED`。不自动进入P01。

原始与派生证据见证据仓库 `pilot_metric_admission_closeout_20261205/`；未跟踪的历史E1文件保持不变。
