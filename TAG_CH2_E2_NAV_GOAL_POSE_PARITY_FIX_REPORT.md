# TAG_CH2-E2 Goal-Pose Parity Fix Report

修复文件：

- `src/tag_ch2_ros_adapter/include/tag_ch2_ros_adapter/tag_ch2_goal_pose_semantics.hpp`
- `src/tag_ch2_ros_adapter/src/tag_ch2_online_decision_node.cpp`
- `src/tag_ch2_ros_adapter/test/test_tag_ch2_goal_pose_parity.cpp`
- `src/tag_ch2_ros_adapter/CMakeLists.txt`

生产入口现在将 request 中的机器人姿态和冻结候选端点传入统一目标姿态规则。修复后在同一输入下 Original 与 TAG_CH2 的 x/y 完全相同，远目标 yaw 差小于 `1e-6`，近目标保留当前 yaw；测试还拒绝非有限端点。Explorer 下游仅校验并转发，不再有姿态覆盖。

Heuristic 零查询、显式 fallback 和 Ours 两阶段均通过同一 `selected_goal` 结果路径，因此均受益；本轮没有改变其选择、风险、DP、规划查询或预算语义。

真实 ROS 运行次数全部为 0。该修复解决的是接口语义一致性，不是导航性能保证；历史导航失败的其他根因仍保持未决。
