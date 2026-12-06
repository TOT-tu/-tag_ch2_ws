# TAG_CH2-E2-NAV-STALL-OBSERVER-BOOKSTORE-READINESS-VERIFY

状态：`COMPLETE_PENDING_GPT_REVIEW`

本轮完成一次受控真实 Bookstore readiness-only 验证。未发送 Explorer Start，未提交 `ComputePathToPose` 或 `NavigateToPose`，未形成正式实验 episode。

## 运行身份与门禁

- 运行源码 Algorithm：`daea4ce6669bd74052175d7bdcc6d9dda7717622`
- Algorithm 文档 HEAD：`d896382897d7883f69cc58c1cb58d25bcd59ce3a`（未作为运行源码身份）
- Explorer：`87e32da84764c55a178aee89950564b0849d0463`
- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`
- 镜像 ID：`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`
- ROS：Jazzy；runtime `runc`；network `bridge`；shm `1 GiB`；`ROS_DOMAIN_ID=221`；`ROS_LOCALHOST_ONLY=0`；`DISPLAY=:0`
- 持久部署：`/home/robot/TAG_CH2_E2_DEPLOYMENT_PREFLIGHT_FIX_20261206/install`
- Manifest：证据仓库 `deployment_manifest.json`，SHA-256 `57850eb1d4ad4be21c14fe4af39b3986dfc9176e2595a9f52f80b88ce48819cf`
- Observer 配置 SHA-256：`4827b2d9892fe187a50c94af82dcce4783ba26c2a84727277afded4f66e31645`

G0—G2 均通过。G1 宿主 `xdpyinfo` 成功；容器内 `xdpyinfo` 工具不存在，但 `glxinfo -B` 实际连接 `:0` 成功（renderer 为 llvmpipe），未切换 offscreen/headless/server-only，也未修改 GPU 或传感器配置。

## 实际运行与 G4—G8

本轮先有两次 wrapper 参数/输出目录错误（RUN-05、RUN-06），均在 E2/capture 创建 Bookstore 之前失败，不计入 Bookstore 启动次数。随后唯一一次实际 Bookstore 启动为 `RUN-20261206-OBS-READINESS-07`。

实际入口为：

```text
capture_e2_runner.py
  -> scripts/e2/run_e2_experiment.sh --readiness-only
  -> scripts/e1/run_e1_online.sh --readiness-only
  -> /opt/benchmark_ws/launch.sh bookstore
```

固定参数：`ORIGINAL_MRTSP`、`bookstore`、`persistent` lifecycle gate、Observer enabled、`autostart=false`、`--skip-tag-ch2`。内部 readiness deadline 为 180 秒，稳定复查为 30 秒并保留至少 10 秒间隔；外层 capture deadline 为 420 秒，E2 wall-time limit 为 300 秒。

- 首次 readiness：PASS；所有 lifecycle ACTIVE，Clock 持续推进，OccupancyGrid/Costmap 非空，三条 TF 有效，两个 Action server 可发现，goal 提交计数为零。
- 稳定 readiness：PASS。
- E1 结果：`READY_NO_START`，`explorer_start_sent=false`，`action_submission_count=0`。
- Explorer Start：0；ComputePathToPose：0；NavigateToPose：0；正式 episode：0。

## Observer 真实采集

`nav_diagnostic/observer_ready.json` 显示：

- `ready=true`、`clock_ready=true`、`odometry_ready=true`；
- run/episode ID 与本轮一致；source revision 为 `daea4ce…`；
- 5 个订阅建立；`observer_clock_anchors.jsonl` 4 条有效记录；`odom_pose.jsonl` 15 条有效记录；
- `dropped_count=0`、`flush_complete=true`、`shutdown_observed=true`。

因此 T3 为 PASS。Observer 只观察空闲状态，未要求出现非零速度或导航停滞事件；`real_rtf_overhead` 保持 `NOT_VERIFIED`。

## 速度 Topic 图

证据：`RUN-20261206-OBS-READINESS-07/topic_graph/velocity_topic_graph.json` 及同目录 `topic_info_*.txt` 原始输出。实际链路为：

```text
controller_server -> /cmd_vel_nav -> velocity_smoother
velocity_smoother -> /cmd_vel_smoothed -> collision_monitor
collision_monitor -> /cmd_vel -> ros_gz_bridge
```

所有消息类型为 `geometry_msgs/msg/Twist`；实际 publisher/subscriber 数量、节点身份、GID 和 QoS 保留在原始 `ros2 topic info -v` 输出及派生 JSON。`/odom`、`/scan` 的类型、QoS、节点和 GID 也已保存。`ros2 node info` 在 readiness-only 清理后才执行，返回空文本，因此该子项保持 `NOT_AVAILABLE_AFTER_E1_CLEANUP`；这不影响 T4，因为每条速度链端点身份和 QoS 已由同一运行期间捕获的 topic info 原文确认。

T4：`PASS_WITH_RAW_ENDPOINT_QOS`，未推测或伪造 `/cmd_vel` 关系。

## G8 清理与证据

`process_cleanup_summary.txt` 确认 Explorer、Benchmark、metrics collector、Observer、control session 均按 PID/PGID 身份完成清理；Observer flush 已确认。运行容器已停止并删除，未使用全局 `pkill`/`killall`/`docker prune`。原始日志、JSON、topic graph 和 SHA-256 manifest 已保存并可读。

关键验收：

| 项目 | 结果 |
|---|---|
| T1 部署身份 | PASS |
| T2 Bookstore readiness | PASS |
| T3 Observer Clock/Odometry | PASS |
| T4 速度 Topic 图 | PASS_WITH_RAW_ENDPOINT_QOS |
| T5 G8/零 Start/零 Action | PASS |

证据类型为 `REAL_ROS_VERIFIED`（仅限 readiness、Observer 数据和静态 ROS 图）；导航行为、非零速度、规划结果和正式实验指标为 `NOT_VERIFIED`。

## 交付自审

- `RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：本轮未修改生产代码；使用的 E2/E1 入口、Observer 配置和验证器均来自冻结 Git checkout，部署二进制及大型原始日志保留在私有证据仓库。
- `ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`：readiness、Observer 数据和 Topic 图均来自实际运行；没有以文件存在或空集合替代有效数据。
- 真实 Bookstore 启动次数：1；Explorer Start、Planner Action、Navigate Action、正式 episode：均为 0。

详尽原始证据及摘要：

`/home/robot/TAG_CH2_E2_RUNTIME_RECOVERY_AND_FULL_EXPLORATION_20261130_EVIDENCE_REPO/nav_stall_observer_bookstore_readiness_verify_20261206/`

本轮不进入导航诊断、三模式 Pilot 或正式论文实验。
