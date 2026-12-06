# TAG_CH2-E2-SMOOTHER-DEADBAND-CAUSAL-VALIDATION

状态：`COMPLETE_PENDING_GPT_REVIEW`

本阶段仅完成离线、隔离的 `nav2_velocity_smoother` 组件验证。没有启动 Bookstore、Gazebo、Explorer，未发送 `ComputePathToPose` 或 `NavigateToPose`。

## 1. A：配置与来源审计

使用镜像 `autonomous-exploration-benchmark:jazzy-harmonic`，ID 为
`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`，ROS Jazzy，`nav2_velocity_smoother` 版本 `1.3.13-1noble.20260921.024954`。

镜像内 `/opt/benchmark_ws/launch.sh` 使用
`bme_ros2_navigation/navigation_with_slam.launch.py`；实际导航 YAML 为
`simulation/Week-7-8-ROS2-Navigation/bme_ros2_navigation/config/navigation.yaml`。
其中生产值 `deadband_velocity=[0.03,0,0.08]`、20 Hz、`OPEN_LOOP`、角速度上限/加速度上限 `[3.2]/[4.2]` 已冻结到证据目录。由于本阶段不启动生产系统，所有参数来源明确标记为 `LAUNCH_EFFECTIVE_DERIVED`，没有把静态配置冒充运行时参数。

## 2. B：配对组件实验

入口脚本 `deadband_replay_component.py` 每个重复均启动一个全新生命周期节点，执行 `configure`、`activate`，通过 `/cmd_vel` 输入、`/cmd_vel_smoothed` 输出，并保存实际 `ros2 param dump`。A/B/C 除 `deadband_velocity[2]` 外参数完全一致：

| 组 | 角向 deadband (rad/s) | 重复 |
|---|---:|---:|
| A | 0.08（生产值） | 3 |
| B | 0.01 | 3 |
| C | 0.00 | 3 |

历史输入是 `SAMPLED_HISTORICAL_INPUT_REPLAY`，来源文件 SHA-256 为
`9a94271729a6d8003d6044a73ec647e8500b5ed7c01ed72baccbee5b5028e7b8`，仿真时间窗 79–156 s，833 个原始样本，无重采样，时间缩放 0.2。实际输入、输出、参数转储和生命周期日志均在证据仓库目录中。

以实际输出 `receive_monotonic_ns` 做梯形积分（`|w| > 1e-4` 作为非零）得到三次重复均值：

| 组 | 非零输出比例 | 平均 `|w|` | 有符号积分 | 绝对积分 | 方向切换 | 最长同向区间(s) |
|---|---:|---:|---:|---:|---:|---:|
| A | 0.0000 | 0.000000 | 0.000000 | 0.000000 | 0.0 | 0.000 |
| B | 0.3950 | 0.006149 | -0.007805 | 0.096719 | 46.3 | 0.967 |
| C | 0.9918 | 0.009232 | -0.005761 | 0.148100 | 139.0 | 1.167 |

三次重复范围分别为 A `0/0/0`，B 非零比例 `0.3887–0.4058`、绝对积分 `0.09487–0.09795`，C 非零比例 `0.9847–0.9969`、绝对积分 `0.14547–0.15151`。线速度在三组均被 0.03 m/s 线向 deadband 清零，符合固定参数且不构成角向结论。

执行记录：首次批量回放在 A 第二次启动时因生命周期服务竞态中止；第二次尝试因 DDS 域号超出 Fast-DDS 端口范围中止。两次均未用于指标，最终批次修复了生命周期等待、使用每次唯一节点名和进程组清理，并完整完成 A/B/C 各三次。上述失败产物未混入最终指标。

另有确定性阶跃测试：在生产 0.08 角向 deadband 下，`±0.005…±0.060` 输出为零，`±0.080` 与 `±0.100` 输出非零。该测试使用同一 Jazzy 生产组件，不是手工模拟。

## 3. 因果结论与真实实验门禁

`A→B→C` 的差异在同一历史上游输入、同一组件、同一生命周期和同一参数集合下稳定复现，确认角向 deadband 是 Goal5 低角速度输出被清零的直接组件机制。B 相比 A 恢复约 39.5% 的非零角速度样本，C 恢复约 99.2%；方向仍频繁切换且有符号积分接近零，组件实验本身不能证明真实导航覆盖率或目标完成率改善。因此结论为：

`DEADBAND_EFFECT_CONFIRMED_NAVIGATION_BENEFIT_UNSUPPORTED`

本阶段不授权、不执行真实 A/B Bookstore 实验；真实在线因果效果仍为 `NOT_VERIFIED`。本结果也不改变任何风险、Admission、DP 或控制器配置。

## 4. 证据与身份

- 算法源码基线：`d1c62379e240618b042905b9f934a7d7316479b0`（本报告提交后仅新增文档）。
- Explorer：`87e32da84764c55a178aee89950564b0849d0463`。
- 证据目录：`/home/robot/TAG_CH2_E2_RUNTIME_RECOVERY_AND_FULL_EXPLORATION_20261130_EVIDENCE_REPO/e2_smoother_deadband_causal_validation_20261206/`。
- 机器结果：`TAG_CH2_E2_SMOOTHER_DEADBAND_CAUSAL_VALIDATION_RESULT.json`。
- 原始/派生文件清单及 SHA：证据目录 `evidence_manifest.json`。
- 本阶段无真实 ROS 运行：Bookstore=0，Explorer Start=0，ComputePathToPose=0，NavigateToPose=0。

## 5. 验收状态

| 项目 | 状态 |
|---|---|
| A 配置、镜像、参数来源冻结 | PASS |
| B 组件 A/B/C 三组、三次重复 | PASS |
| 历史输入身份及时间窗 | PASS |
| 实际时间戳积分及重复性 | PASS |
| 真实导航收益 | NOT_VERIFIED |
| C 真实 Bookstore A/B | NOT_AUTHORIZED |

本报告不宣称真实导航改进，只提供进入后续受控实验决策所需的组件级证据。

## 6. Git交付

- 算法仓库本阶段提交链：`8889d0d9eb1c461bb46ef3948712914b5e2a6481`、`bb056ff2da0f53232d6006d70cfdbb24cab10959`、`0ff342feecb74814498d6e180c1629b5f63eb5b5`，最终已推送 `origin/main`。
- 证据仓库本阶段提交链：`82e28b9935cba6cd101992515a27a45adaf0c287`、`932979e9d3811ba88f8c2ff713d05e68ea34e2a4`、`26b930487e1492f854e53030798e432db6defcef`，最终已推送 `origin/main`。
- 本报告及结果文件是本次新增文档；生产算法、探索器源码和历史原始运行证据未修改。
