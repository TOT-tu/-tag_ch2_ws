# TAG_CH2-E2 Original vs TAG_CH2 Goal-Pose Parity Audit

## 状态

`COMPLETE_PENDING_GPT_REVIEW`。本任务仅进行了源码修改、隔离 Debug 构建和离线测试；Bookstore、Gazebo、Explorer Start、NavigateToPose、ComputePathToPose 和正式 episode 均为 0。

## 审计结论

已确认 `OnlineDecisionNode::finalize_completed_request()` 在修复前只写入候选 x/y 并令 `selected_goal.pose.orientation.w = 1.0`，即固定 yaw=0。Explorer 的 `receiveTagCh2DecisionResult()`、`accept_tag_ch2_decision()` 和最终 `send_pose_goal()` 不会重写该姿态。Original 的 `build_goal_pose()`/`build_dispatch_goal_pose()` 则在目标距离大于 0.05 m 时使用机器人到目标的连线 yaw，近目标保留当前姿态。

因此差异分类为 `CONFIRMED_NAVIGATION_GOAL_ORIENTATION_MISMATCH`，同时影响 `ONLINE_SELECTED`、`FALLBACK_SELECTED` 以及 Heuristic/Ours 的最终导航目标。没有证据表明 Planner 查询目标会自动修正最终 NavigateToPose 姿态；查询 yaw 与旧 TAG_CH2 最终执行 yaw 可能不一致。

目标位置、header frame/stamp、身份检查和 Explorer 的近距离点位调整均未在本轮改变；历史目标位置差异仍需独立在线证据，未被本修复掩盖。

## 修复

新增 `tag_ch2_goal_pose_semantics.hpp`，由生产在线节点直接调用。规则与 Original 一致：距离 `>0.05 m` 使用 `atan2` 连线朝向，距离 `<=0.05 m` 保留请求中可信机器人姿态；非有限机器人/目标位置拒绝生成目标。修复没有改变 selected source、x/y、风险、敏感性、DP、查询预算、Fallback 选择、Planner 或 Action 生命周期。

## 验收证据

- 修改前差异：`goal_pose_parity_before_fix.csv`（源级 legacy reconstruction，非历史 ROS 回放）。
- 修复后生产辅助调用链测试：`test_tag_ch2_goal_pose_parity`，5 个方向、近距离、初始非零 yaw、非有限输入，PASS。
- ROS adapter 受影响回归：`test_tag_ch2_planner_query_contract`、`test_tag_ch2_online_admission`、`test_tag_ch2_decision_ros_bridge`、`test_tag_ch2_goal_pose_parity`，4/4 PASS。
- Explorer 回归：`test_frontier_snapshot_and_search`、`test_preemption_flow`、`test_control_service_and_idle`，3/3 PASS。
- Debug 编译数据库未发现 `NDEBUG`；构建日志和测试日志位于 Evidence 目录。

证据目录：
`/home/robot/TAG_CH2_E2_RUNTIME_RECOVERY_AND_FULL_EXPLORATION_20261130_EVIDENCE_REPO/e2_nav_goal_pose_parity_audit_and_fix_20261206/`

## 未解决问题

本修复不能证明 Ours 一定比 Original 更快，也不能从历史 Pilot 反推出完整目标地图坐标、odom→map TF 或目标距离变化。P02 局部导航失败和 P03 长时间执行仍可能有 Controller、Recovery、Costmap 或其他因素；建议由 GPT 审查后，再决定是否授权新的受控 Bookstore Pilot。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`
