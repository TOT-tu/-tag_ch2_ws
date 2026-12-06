# TAG_CH2-E2-BOOKSTORE-THREE-MODE-PILOT-V2

状态：`INCOMPLETE`

本任务按合同启动了 P01 Original 一次。Bookstore 成功启动，G4 readiness 与稳定 readiness 均通过；在 Explorer Start 之前，E1 runtime guard 拒绝了部署 Manifest：Manifest 期望
`/deployment/install/frontier_exploration_ros2/lib/libfrontier_exploration_ros2_node.so`，实际 Explorer 可执行文件为
`/deployment/install/frontier_exploration_ros2/lib/frontier_exploration_ros2/frontier_explorer`。

因此 P01 的 Explorer Start、NavigateToPose、ComputePathToPose 均为 0。按合同不创建新的 P01 Run ID，也不执行 P02/P03。

## 身份与构建

- Algorithm 生产源码：`51746d30933791e35bdab9fdf57a30a9759333c8`。
- Algorithm 文档 HEAD：`60d01922be529265b082a96866d27f6c236e8c5e`。
- Explorer：`5c62a42d695e2d299880198d0218644b0c80c78e`。
- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`，ID 为任务冻结的 `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。
- Debug overlay 从冻结源码构建；无仿真 Manifest 预检最终 `MANIFEST_VALID`。

最终冻结源码的三包 Debug `colcon build` 通过；构建时显式设置
`TAG_CH2_BUILD_SOURCE_REVISION_OVERRIDE=51746…` 和
`FRONTIER_EXPLORATION_SOURCE_REVISION_OVERRIDE=5c62…`。复制构建目录到独立测试容器后，CTest 缓存了原容器 `/tmp` 绝对路径，导致该次搬运后的 CTest 为 `NOT_RUN`，不能冒充回归通过。相同 Explorer 提交的先前隔离 Debug 回归为 Explorer 9/9、Path Refinement 16/16、ROS adapter 22/22（排除两个外部历史证据测试）；本次没有源码变更，因此这些结果仅作为已有回归证据，不作为最终 overlay 的新 CTest 执行证明。

## P01 结果

| 项目 | 结果 |
|---|---|
| Bookstore 启动 | 1 |
| 初始 readiness | PASS |
| 稳定 readiness | PASS |
| Explorer Start | 0 |
| NavigateToPose | 0 |
| ComputePathToPose | 0 |
| 探索完成/返航 | NOT_RUN |
| 清理 | Benchmark、记录器和运行容器已清理 |

这不是导航算法失败，也不能作为三模式 Pilot 数据。P02/P03 保持 `NOT_RUN`，Heuristic 零查询 DP 和 Ours 两阶段查询没有真实运行证据。

## 运行证据

原始证据：`/home/robot/TAG_CH2_E2_BOOKSTORE_THREE_MODE_PILOT_V2_20261206/P01_ORIGINAL/`。
可复核小型摘要已提交至 Evidence 仓库：
`bookstore_three_mode_pilot_v2_20261206/P01_ORIGINAL/`。

## 准入结论

`CORRIDOR_PILOT_RECOMMENDATION=NO`。

后续必须先修正 Manifest 的实际 Explorer executable 身份映射，完成新的无仿真预检；本任务合同不允许用新的 Run ID 重试 P01，也不允许自动进入 Corridor Pilot。
