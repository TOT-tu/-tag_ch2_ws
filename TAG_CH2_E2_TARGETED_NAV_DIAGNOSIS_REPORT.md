# TAG_CH2-E2-GOAL-CHECKER-MPPI-SMOOTHER-TARGETED-DIAGNOSIS

状态：`COMPLETE_PENDING_GPT_REVIEW`

本轮完成A、B；阶段C未执行。Bookstore、Gazebo、Explorer Start、ComputePathToPose、NavigateToPose均为0。

## A：参数来源

在已验证镜像 `autonomous-exploration-benchmark:jazzy-harmonic`（`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`）中只读核查了 `/opt/benchmark_ws/launch.sh`、Bookstore导航YAML、Nav2 Jazzy包及默认NavigateToPose BT。实际链为 `launch.sh → bme_ros2_navigation/navigation_with_slam.launch.py → navigation.yaml`。Goal5历史运行没有runtime parameter dump，因此所有静态值均标为 `LAUNCH_EFFECTIVE_DERIVED`，没有冒充 `RUNTIME_CONFIRMED`。

关键值：SimpleProgressChecker `required_movement_radius=0.2`、`movement_time_allowance=20.0`；SimpleGoalChecker `xy=0.15`、`yaw=0.12`、`stateful=true`；MPPI `wz_max=3.2`、`az_max=4.2`，GoalCritic/GoalAngleCritic启用；Velocity Smoother `OPEN_LOOP`、20 Hz、`deadband_velocity=[0.03,0,0.08]`、timeout 1.0 s；Collision Monitor输入 `cmd_vel_smoothed`、输出 `cmd_vel`、FootprintApproach启用。参数来源详见 `nav2_effective_parameter_trace.json`。

## B：真实Jazzy组件测试

隔离ROS域 `230` 中启动实际安装的 `nav2_velocity_smoother`（版本 `1.3.13-1noble.20260921.024954`），完成 configure/activate。对每个 ±0.005、±0.010、±0.020、±0.040、±0.060、±0.080、±0.100 rad/s 输入各保持1秒。±0.060及以下输出为零；±0.080和±0.100输出非零，输入输出轨迹和生命周期日志已保存。

因此得到 `COMPONENT_MECHANISM_REPRODUCED`：0.08 rad/s角速度死区能够解释Goal5停滞窗口中低于约0.04227 rad/s的微小角速度被Smoother输出为零。该结论不是 `HISTORICAL_GOAL5_ROOT_CAUSE_CONFIRMED`，因为Goal5没有运行时参数转储，且`/cmd_vel_nav`存在多Publisher，无法证明每条上游消息均来自MPPI。

## C：未执行理由

B已获得可复现的组件机制；继续真实运行不能补齐历史运行时参数覆盖、Goal请求yaw或Publisher身份，且会消耗本任务明确授权的Bookstore运行预算。因此C按合同停止，未启动Bookstore。缺失目标姿态和TF也使Goal Checker位置/朝向是否满足仍为 `NOT_VERIFIED`。

## 定位结论

最高等级：`L2`（控制链机制缩小）；候选解释为配置死区与Controller近零命令共同作用。MPPI实现缺陷、Goal Checker未满足朝向、Collision Monitor额外限制和桥接执行问题均未被充分排除。当前不建议修改共同Nav2参数，也不建议直接恢复三模式Pilot；需GPT先审查证据包并决定是否授权只读运行时参数观测。

证据仓库目录：`goal_checker_mppi_smoother_targeted_diagnosis_20261206/`。
GPT审查ZIP：`/home/robot/TAG_CH2_TARGETED_NAV_DIAGNOSIS_REVIEW_20261206/TAG_CH2_TARGETED_NAV_DIAGNOSIS_REVIEW_BUNDLE_20261206.zip`（最终SHA见交付回复）。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`；本轮未修改生产源码、Explorer或实验配置。
