# TAG_CH2-E2-BOUNDED-EXPLORATION-RECOVERY-CONTINUE-1

## 状态

`PARTIAL_PENDING_GPT_REVIEW`。C1/C2 的在线恢复实现已提交并完成 Debug 构建及受影响回归；真实 Ours 运行取得恢复相关决策和两次精化导航闭环，但未取得可信正常探索完成事件，因此 `FULL_EXPLORATION=NOT_COMPLETED`。

## 源码与交付身份

- 算法仓库提交：`46529ed6fc84ea753a8ae9bd7f83266aff0f5074`
- Explorer 仓库提交：`0c6ffa604ea6d58b69156fb8d493ffa8b4c40c55`
- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`
- ROS：Jazzy；Debug，`NDEBUG` 未定义
- 外部证据仓库：`https://github.com/TOT-tu/TAG_CH2_E2_BOUNDED_EXPLORATION_RECOVERY_CONTINUE_1_20261129`
- 外部证据提交：`91ad580d09e58eb0d4d83fe545d72519c305a155`

## C1/C2/C3 修改

算法在线节点将请求接收与初始准备推进分离：请求进入唯一 pending 状态，由 ROS timer 在同一 `steady_clock` 准备窗口内重复捕获输入；地图/Costmap 回调不被阻塞，准备超时输出 `INITIAL_FREEZE_PREPARATION_TIMEOUT`。`runtime_guards.py capture-pid` 现在传递 `--process-group` 并保存 PGID。

Explorer 增加统一 `tag_ch2_recovery_waiting` 调度门禁，地图、Costmap 和恢复 timer 的所有调度入口均受门禁保护；仅显式恢复原因前缀可恢复，终止阶段字符串不再单独触发恢复；Stop 时清理恢复状态。

## T1—T6 当前证据矩阵

| 项目 | 状态 | 证据 |
|---|---|---|
| T1 初始冻结短时变化 | PARTIAL | pending/5 s 生产路径已构建；尚无独立确定性注入测试 |
| T2 0.2 s 等待与新鲜输入 | PASS（在线行为） | attempt_06 decision 3→4，`frontier_explorer.log`；仍需专门夹具反例 |
| T3 4 次/60 s 上限 | PASS（在线行为） | attempt_06 decision 3—6 后 `EXPLORATION_RECOVERY_EXHAUSTED` |
| T4 安全阻断/Stop | PASS | `test_control_service_and_idle`、清理摘要 |
| T5 身份、预算、PGID | PASS | Debug CTest、`PROCESS_GROUP_IDENTITY_PASS`、attempt_06 identities |
| T6 真实完整探索 | NOT_COMPLETED | attempt_06 无正常完成事件 |

## 构建与回归

同一持续 Jazzy 容器内完成三个包的 Debug 构建。实际通过：

```text
ctest --test-dir /tmp/ws/build/tag_ch2_ros_adapter -R "test_tag_ch2_(real_decision_oracle|real_refreeze|decision_cycle|planner_action_executor)" --output-on-failure   PASS (3/3)
ctest --test-dir /tmp/ws/build/frontier_exploration_ros2 -R test_control_service_and_idle --output-on-failure   PASS
runtime_guards.py capture-pid $$ --process-group ...   PROCESS_GROUP_IDENTITY_PASS
```

## 真实运行

attempt_06 是唯一发送 Explorer Start 的本轮运行；readiness PASS，Planner、Controller、BT Navigator、SLAM、TF、Clock、Costmap 和两个 Action server 均通过门禁。实际统计：6 次决策请求、8 次 Planner 提交、7 次可信规划结果、5 次矩阵更新、2 次成功精化 NavigateToPose。决策 3 为 `HARD_INVALIDATION:DECISION_CURRENCY_CHECK`，决策 4 为 `HARD_INVALIDATION:FINAL_OUTPUT_CURRENCY_CHECK`，决策 5 为 `PREPARATION_TIMEOUT:INITIAL_FREEZE_ACQUIRE`，随后达到有界恢复上限并记录 `EXPLORATION_RECOVERY_EXHAUSTED`。两次导航终态均 `SUCCEEDED`，但没有正常探索完成事件，未宣称完整探索或论文统计资格。

attempt_01—05 的启动前失败证据分别保留；所有已启动进程和容器已执行有界清理。

## 结论与剩余问题

- `RECOVERY_IMPLEMENTATION=PASS_PENDING_GPT_REVIEW`（T1 专项夹具仍缺）。
- `RECOVERY_ONLINE_SUPPORT=PARTIAL`。
- `FULL_EXPLORATION=NOT_COMPLETED`。
- `FORMAL_THESIS_STATISTICS=NOT_AUTHORIZED`。
- 地图严格同源、覆盖率参考及完整探索完成资格仍 `NOT_VERIFIED`。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：本轮生产入口、脚本和源码均已在两个对应仓库提交；ROS/Docker 外部依赖及大型原始证据按运行指南记录在外部私有证据仓库。
