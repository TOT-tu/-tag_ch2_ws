# TAG_CH2 构建环境说明

## 已核实的 ROS adapter 环境

本说明的已验证事实来自 `TAG_CH2-BUILD-ENV-VERIFY-1`：

- Docker 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`
- 实际镜像 ID：`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`
- ROS：`ROS_DISTRO=jazzy`；容器内 `nav2_msgs`、`nav_msgs`、`rclcpp`、`rclcpp_action` 均由 `/opt/ros/jazzy` 发现。
- 已核实版本：`nav2_msgs 1.3.13`、`nav_msgs 5.3.8`、`rclcpp 28.1.21`、`ament_cmake 2.5.6`、GCC 13.3.0。

宿主机可以用于不依赖 ROS 的纯 C++ 核心构建；它不是 ROS adapter/Jazzy 兼容性验收环境。若宿主环境找不到 `nav2_msgs`，先检查环境，而不是将其归因于 adapter 源码。

## 探索器接口前提

adapter 还依赖 TAG_CH2 的 `frontier_exploration_ros2` 消息接口。镜像中预装的 `/opt/benchmark_ws/install/frontier_exploration_ros2` 可以被发现，但本次验证确认其不含 `tag_ch2_frontier_batch.hpp`，不能单独作为当前 adapter 的接口来源。

已验证的隔离构建使用只读挂载的探索器源码 `/home/robot/frontier_exploration_ros2`，SHA `43c2d60b926190d615670d38f7d765124f42b037`，在容器 `/tmp` 独立工作区先构建该包，再构建算法核心和 adapter。此操作不写入探索器仓库或 benchmark 工作区。

## 最小可复现的已验证命令

以下命令使用当前算法源码的只读挂载；容器内所有 build/install/log 均位于 `/tmp`。将 `ALGORITHM_WS` 与 `FRONTIER_WS` 替换为相应的绝对路径。

```bash
docker run --rm \
  -v "$ALGORITHM_WS:/workspace/tag_ch2_ws:ro" \
  -v "$FRONTIER_WS:/workspace/frontier_exploration_ros2:ro" \
  autonomous-exploration-benchmark:jazzy-harmonic bash -lc '
    set -e
    source /opt/ros/jazzy/setup.bash
    ws=/tmp/tag_ch2_build_env_verify_ws
    mkdir -p "$ws/src"
    ln -s /workspace/tag_ch2_ws/src/tag_ch2_path_refinement "$ws/src/tag_ch2_path_refinement"
    ln -s /workspace/tag_ch2_ws/src/tag_ch2_ros_adapter "$ws/src/tag_ch2_ros_adapter"
    ln -s /workspace/frontier_exploration_ros2 "$ws/src/frontier_exploration_ros2"
    cd "$ws"
    colcon --log-base "$ws/log" build --executor sequential \
      --packages-up-to tag_ch2_ros_adapter \
      --build-base "$ws/build" --install-base "$ws/install" \
      --cmake-args -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
    ctest --test-dir "$ws/build/tag_ch2_path_refinement" \
      -R test_tag_ch2_decision_cycle --output-on-failure
    ctest --test-dir "$ws/build/tag_ch2_ros_adapter" --output-on-failure
  '
```

在本次验证中，算法源码 SHA 为 `5e7570c778e5044a4d143078f96705656e2f8eaa`；上述构建成功，`test_tag_ch2_decision_cycle` 为 1/1，通过；adapter 的五项 CTest 为 5/5，通过。

## 边界

本说明只验证编译和离线 CTest 兼容性，不验证真实 Nav2 Action、`NavigateToPose`、bookstore 动态探索、真实 ROS 话题或论文实验。不得根据本说明启动真实导航；不得将镜像内陈旧的探索器安装前缀视作当前 TAG_CH2 消息接口。
