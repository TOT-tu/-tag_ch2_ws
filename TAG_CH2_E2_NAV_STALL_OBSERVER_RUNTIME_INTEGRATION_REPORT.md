# TAG_CH2-E2-NAV-STALL-OBSERVER-RUNTIME-INTEGRATION-CLOSEOUT

## 状态

`NAV_STALL_OBSERVER_RUNTIME_INTEGRATION_COMPLETE_PENDING_GPT_REVIEW`

本轮仅完成被动观测器的生产 ROS 运行时接入和隔离 Jazzy 合成传输验证。未启动 Bookstore、Gazebo、Nav2 生产节点或 Explorer，未发送 `NavigateToPose`/`ComputePathToPose`。

## 1. 修改与生产入口

- `scripts/e2/nav_stall_observer.py`：保留 `PassiveObserver` 作为唯一数据核心，新增 `NavStallObserverNode`，通过 `rclpy.spin_once` 持续订阅 `/clock`、`/odom`、局部 Costmap、NavigateToPose status/feedback，以及显式配置的速度来源。节点只订阅，不创建 ActionClient、不发布、不取消、不调用控制服务。
- `scripts/e2/nav_stall_observer_config_v1.json`：更新为 v2 schema；速度 Topic 仍为 `null`，因此不会猜测 `/cmd_vel` 角色；运行时可显式绑定并记录类型。
- `scripts/e1/run_e1_online.sh`：在 Metrics Collector Ready 后启动观测器，使用 `runtime_guards.py` 保存 PID/start_ticks/PGID 身份，等待实际 Clock/Odometry 新鲜 Ready；在既有 G8 清理流程中有界终止并核对 `observer_shutdown.json`。未启用时写 `NOT_APPLICABLE`，不改变原路径。
- `scripts/e2/run_e2_experiment.sh`：既有显式 `--enable-nav-stall-observer` 继续转发；默认关闭保持不变。
- 新增 `scripts/e2/test_nav_stall_observer_production_ros.py`，实际启动生产 Observer 入口并通过隔离 ROS DDS 发送真实 Jazzy 消息。

## 2. 验收矩阵

| 项目 | 结果 | 证据 |
|---|---|---|
| 生产 rclpy Node、持续 spin | PASS | `OBSERVER_JAZZY_TRANSPORT_TEST.log` |
| 真实 Clock/Odometry/Costmap/Status 接收 | PASS | Jazzy 生产进程测试输出及落盘记录 |
| Ready PID、start_ticks、run/episode 身份 | PASS | `observer_ready.json` 与生产测试断言 |
| Goal 终态闭合、迟到反馈隔离 | PASS | `test_nav_stall_observer.py` |
| UUID 优先；无可信 dispatch 映射保持空值 | PASS（安全记录） | 单元测试；真实 Explorer 映射仍 NOT_VERIFIED |
| STALL_PROXY 窗口及终态抑制 | PASS | 单元/合成测试 |
| Odometry、Feedback、Velocity、Clock 限频 | PASS | `test_sampling_and_terminal_events_are_enforced` |
| JSONL 扩展名与实际格式一致 | PASS | 生产测试记录及文件 Manifest |
| 分类预算、Costmap 独立截断、总预算 | PASS | `test_costmap_limit_and_shutdown` |
| Callback P50/P95/P99、Flush 实测 | PASS | `observer_performance.json` |
| E1 G5/G8 生产分支 | PASS_OFFLINE_TESTED | E1 受控分支、脚本语法和回归；真实环境未启动 |
| E2 默认关闭兼容性 | PASS | 42 项既有回归及 E1/E2 集成测试 |
| Jazzy 受控 ROS transport | PASS | 独立 Domain 231；不连接 Bookstore |
| Bookstore/真实 Nav2 图/速度链/RTF | NOT_VERIFIED | 本轮明确禁止真实仿真 |

## 3. 受控 Jazzy 运行

镜像：`autonomous-exploration-benchmark:jazzy-harmonic`，ID 为
`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。
容器仅运行隔离 ROS Domain 231 的合成 Publisher 和生产 Observer；ROS_DISTRO 为 `jazzy`，未启动 Gazebo/Nav2/Explorer。Publisher 发送真实 `rosgraph_msgs/Clock`、`nav_msgs/Odometry`、`nav_msgs/OccupancyGrid`、`geometry_msgs/Twist/TwistStamped`、`action_msgs/GoalStatusArray` 消息。Observer 实际生成 Ready、记录文件、Shutdown 和性能文件。

## 4. 测试命令

```text
python3 -m unittest scripts/e2/test_nav_stall_observer.py \
  scripts/e2/test_nav_stall_observer_ros_transport.py \
  scripts/e2/test_nav_stall_observer_e1_e2_integration.py   # 15/15

docker exec tagch2_observer_jazzy_test bash -lc \
  'source /opt/ros/jazzy/setup.bash; cd /workspace/tag_ch2_ws; \
   python3 -m unittest scripts/e2/test_nav_stall_observer_production_ros.py' # 1/1

python3 -m unittest scripts/e2/test_diagnose_p01_navigation.py \
 scripts/e1/test_runner_exit_diagnostics.py \
 scripts/e2/test_e2_online_readiness_closeout.py \
 scripts/e2/test_metric_admission.py scripts/e1/test_runtime_guards.py \
 scripts/e2/test_three_mode_pilot_contract.py                  # 42/42

python3 -m py_compile scripts/e2/nav_stall_observer.py \
 scripts/e2/test_nav_stall_observer_production_ros.py
bash -n scripts/e1/run_e1_online.sh scripts/e2/run_e2_experiment.sh
git diff --check
```

## 5. 安全与边界

静态审计确认 Observer 没有 NavigateToPose/ComputePathToPose ActionClient、Goal submission/cancel、速度发布、Control service、参数或地图修改。`REAL_BOOKSTORE_OBSERVATION`、`REAL_NAV2_TOPIC_GRAPH`、`REAL_VELOCITY_CHAIN`、`REAL_RTF_OVERHEAD`、P01 物理根因均保持 `NOT_VERIFIED`。Explorer 仓库未修改，真实 Start/Action 计数均为 0。

## 6. 证据位置

证据目录：
`/home/robot/TAG_CH2_E2_RUNTIME_RECOVERY_AND_FULL_EXPLORATION_20261130_EVIDENCE_REPO/nav_stall_observer_runtime_integration_closeout_20261205/`

其中保存 Jazzy 传输日志、核心/回归日志、容器环境和源码摘要、生产 Observer 合成记录及测试矩阵。大型构建产物和认证信息未提交。

## 7. Git身份

`IMPLEMENTATION_TESTED_SHA=7ebf350850405790395e46023c32a6072a7615e3`；本报告及结果文件的最终文档提交 SHA 与实现 SHA 分开记录。历史未跟踪 E1 文件保持不变。
