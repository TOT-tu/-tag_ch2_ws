# TAG_CH2-BUILD-ENV-VERIFY-1 报告

## 结果

本任务补齐了 D-Fix-2.3-CLOSEOUT-1 的 ROS adapter 构建兼容性验证，并固化环境规则；没有修改 D-Fix-2 算法、Dockerfile、镜像、benchmark 工作区或探索器源码。

## 上轮 `nav2_msgs` 缺失的原因

上轮在宿主机的独立 colcon 环境中构建 adapter。宿主机不具备本项目规定的 Jazzy/Nav2 依赖，因此 CMake 在 `find_package(nav2_msgs REQUIRED)` 处失败。该现象是**错误构建环境/缺少宿主依赖**，不是 `tag_ch2_ros_adapter` 源码不能在已验证 Jazzy 环境中编译。

## Docker 环境核查

- 镜像存在：`autonomous-exploration-benchmark:jazzy-harmonic`。
- 实际镜像 ID：`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。
- 容器内确认 `ROS_DISTRO=jazzy`，`nav2_msgs`、`nav_msgs`、`rclcpp`、`rclcpp_action` 均解析到 `/opt/ros/jazzy`；`nav2_msgs` CMake 版本为 1.3.13。
- 镜像中预装的探索器包可被发现，但缺少当前 adapter 所需的 `frontier_exploration_ros2/msg/tag_ch2_frontier_batch.hpp`。这是**陈旧探索器接口前缀**，不是 Nav2 或 adapter 源码问题。

为保证实际接口一致性，容器将算法仓库（SHA `5e7570c778e5044a4d143078f96705656e2f8eaa`）和探索器仓库（SHA `43c2d60b926190d615670d38f7d765124f42b037`）只读挂载；在 `/tmp/tag_ch2_build_env_verify_with_frontier_ws` 独立构建探索器接口、`tag_ch2_path_refinement`、`tag_ch2_ros_adapter`。未覆盖 `/opt/benchmark_ws`，未向两个源码仓库写入构建产物。

## 实际构建与测试

执行的核心命令已记录在 `TAG_CH2_BUILD_ENV.md`。实际结果：

- `frontier_exploration_ros2`、`tag_ch2_path_refinement`、`tag_ch2_ros_adapter` 构建成功；adapter 配置实际发现隔离安装前缀下的探索器包。
- `test_tag_ch2_decision_cycle`：1/1 通过。
- adapter CTest：5/5 通过：`map_snapshot`、`joint_snapshot`、`planner_query_contract`、`query_diagnostics`、`online_admission`。
- 构建中存在既有测试源码的编译 warning；无 adapter 编译错误。没有运行真实 Nav2 查询或导航。

因此 D-Fix-2 的 ROS adapter **离线 Jazzy 构建兼容性验证已补齐**，证据等级为 `SYNTHETIC_TEST`/离线构建验证；真实 ROS/Nav2 行为仍为 `NOT_VERIFIED`。

## 固化修改

- `AGENTS.md`：纯 C++ 可用宿主构建，ROS adapter 必须优先使用已验证 Jazzy 容器；缺依赖先核对环境。
- `TAG_CH2_BUILD_ENV.md`：记录镜像 ID、依赖、只读源码/隔离工作区方式、已验证复现命令和边界。
- `.agents/skills/tag-ch2-delivery/SKILL.md`：要求 ROS adapter 交付核对规定环境；否则明确 `NOT_VERIFIED`，不得误报为源码失败。

未进入 D-Fix-3；探索器仓库保持未修改。
