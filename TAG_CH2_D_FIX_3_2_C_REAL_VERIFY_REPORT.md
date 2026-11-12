# TAG_CH2-D-Fix-3.2-C-REAL-VERIFY 报告

## 结论

`BLOCKED_BY_RUNTIME_ENVIRONMENT`（严格说是现有真实运行链与本任务禁止动作之间的运行约束阻断）。未运行 RV4--RV5，未发出任何 `ComputePathToPose` Goal，也未调用 `NavigateToPose`。

## RV1--RV2：环境、部署与构建

- benchmark 工作区 `/home/robot/autonomous-exploration-demo-benchmark`、bookstore 启动脚本及镜像均存在；镜像为 `autonomous-exploration-benchmark:jazzy-harmonic`，ID `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。
- 使用该镜像的临时容器、只读挂载算法和探索器源码，在 `/tmp/tag_ch2_real_verify_ws` 完成 Debug 构建（`BUILD_TESTING=ON`）。算法 SHA 为 `0cc48bd53af8523e07cd7d24c63371ed0f1d1a9e`，探索器 SHA 为 `43c2d60b926190d615670d38f7d765124f42b037`。
- 初次无图形设备启动失败于 Gazebo OpenGL 上下文；按基准脚本的 X11、`/dev/dri` 与 NVIDIA runtime 方式重启后，bookstore、SLAM 和 Nav2 正常运行。这是容器运行配置问题，不是算法或 ROS 依赖问题。
- 最终运行二进制 `tag_ch2_real_decision_probe` SHA-256：`aeac54301dc804ba0b4ee4e0626cc230122d43f2a9fbbb5db29fa2deefb18d59`（首次隔离 Debug 构建）。两个相关 `compile_commands.json` 均未定义 `NDEBUG`。

## RV3：真实接口与安全预检

以下均为 `REAL_ROS_VERIFIED`（外部原始证据目录见下）：

- `/map` 是 `nav_msgs/msg/OccupancyGrid`；`/global_costmap/costmap_raw` 是 `nav2_msgs/msg/Costmap`；两者均由真实 bookstore/SLAM/Nav2 栈提供。
- `/compute_path_to_pose` 存在，类型为 `nav2_msgs/action/ComputePathToPose`。`/planner_server` 的 `planner_plugins=['GridBased']`，`GridBased.plugin=nav2_navfn_planner::NavfnPlanner`。
- 当前固定 SHA 的正式 `frontier_exploration_ros2` 候选发布器成功启动，发布 `/explore/tag_ch2/frontier_batch`（`frontier_exploration_ros2/msg/TagCh2FrontierBatch`），并报告 `source_revision='43c2d60b926190d615670d38f7d765124f42b037'`。

候选发布器以 `autostart=false` 冷闲置模式运行，因此未生成候选批次。该模式保证审计动作数为零，但现有探索器只在启动探索/选择路径中生成候选批次；启动该路径会调用本任务明确禁止的 `NavigateToPose`。为取得一个批次而启动它将违反本任务边界，故未继续。

## RV4--RV5

`NOT_VERIFIED`。没有可认证的实时候选批次，不能建立合法冻结，也没有真实 Oracle/DP 运行。没有合成地图、FakeTransport、真实 Nav2 查询、导航目标派发或源码修改。

这不是新发现的 D-Fix-2 算法缺陷，也不是本轮运行后可在授权范围内修复的问题；需要后续明确允许一个不会触发 `NavigateToPose` 的正式候选批次驱动方式，或修改任务运行边界后再验证。

## 证据与工作区

- 外部原始证据：`/home/robot/TAG_CH2_D_FIX_3_2_C_REAL_VERIFY_20261112`（含 `precheck/`、`runtime/`；未纳入 Git）。
- 关键证据：`precheck/live_interfaces_after_wait.txt`、`precheck/final_candidate_precheck.txt`、`runtime/benchmark_launch_graphics.log`、`runtime/overlay_reconfigure_source_revision.log`。
- 算法仓库仅新增本报告；探索器仓库未修改。

## 交付状态

本报告对应提交将在推送后补充于最终交付回执。真实 ROS 的接口可用性已证实；D-Fix-3.2-C 的完整真实在线决策验收仍为 `NOT_VERIFIED`，不具备进入 D-Fix-3.3 的真实闭环验收条件。
