# TAG_CH2-E2-HEURISTIC-REFRESH-CHAIN-VERIFICATION

## 状态

`INCOMPLETE / EVIDENCE_NOT_VERIFIED`

本轮完成 G6、G7 的确定性离线验证，并验证 Explorer Core 的新决策派发路径；未将 Algorithm 结果通过真实 ROS `TagCh2DecisionResult` 订阅回调与同一测试进程中的 Explorer 接收路径串成单一跨仓测试，因此 G8 不标记为完整 PASS。

## 测试环境

- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`
- ROS：Jazzy
- 隔离工作区：`/tmp/tagch2_chain_ws`
- `CMAKE_BUILD_TYPE=Debug`、`BUILD_TESTING=ON`
- Path Refinement 与 Explorer 测试编译命令检查未定义 `NDEBUG`，包含 Debug 符号。
- 未启动 Bookstore、Gazebo、Explorer、Nav2 或任何 Action。

## G6：新 Candidate Batch

测试：`ControlCoreSessionTests.InputRefreshReentersCandidateBatchAndDispatchesNewDecision`

实际执行：

```bash
ctest --test-dir /tmp/tagch2_chain_ws/build/frontier_exploration_ros2 \
  -R test_control_service_and_idle --output-on-failure
```

测试通过真实 `FrontierExplorerCore::try_send_next_goal()`、frontier search callback、`observe_candidate_batch()`、正常 refinement request、Goal 终态和再次调度路径。断言包括：

- 两次搜索和两次决策请求均实际发生；
- Batch ID 发生变化；
- Session 保持一致；
- 第二次 Decision ID 与第一次不同；
- 第二次请求仍经过 TAG_CH2 refinement 路径；
- 未设置 Baseline Fallback。

结果：`PASS`。

## G7：新冻结输入与零查询 DP

测试：`test_tag_ch2_decision_cycle` 中的 `P0 G7` chain case。

实际执行：

```bash
/tmp/tagch2_chain_ws/build/tag_ch2_path_refinement/test_tag_ch2_decision_cycle
```

测试通过生产 `run_decision_cycle()`，对两个合法冻结输入执行两次零查询决策：

- Candidate Batch：17 → 18；
- Costmap content version：5 → 6；
- Decision ID：101 → 102；
- Freeze ID：501 → 502；
- `submitted_q=0`；
- `baseline_dp_count=1`；
- 两次均产生合法 `selected_first`；
- 未复用旧冻结身份。

矩阵数值不要求人为变化；测试验证新身份输入确实重新进入冻结和 DP 生产路径。结果：`PASS`。

## G8：结果接收与目标派发

Explorer Core 测试已证明：第二个合法 Decision 通过 `accept_tag_ch2_decision()` 后进入 `send_selected_frontier_goal()`，并产生第二次 `tag_ch2_refinement` 派发；旧目标没有被重复派发，派发次数为 2（Decision 1 与 Decision 2 各一次）。

但本轮没有在同一测试进程中实际调用 ROS 节点的 `receiveTagCh2DecisionResult()`，也没有把 Algorithm 生成的 `TagCh2DecisionResult` 序列化/发布后再由 Explorer 订阅接收。因此：

`G8 = PARTIAL / EVIDENCE_NOT_VERIFIED`

这不是对生产路径完整跨仓闭环的声明。

## 回归结果

- Path Refinement：16/16 PASS。
- Explorer：10/10 PASS。
- 受影响 ROS adapter：`test_tag_ch2_online_admission`、`test_tag_ch2_decision_ros_bridge`、`test_tag_ch2_real_decision_oracle`：3/3 PASS。
- Ours Admission、Action cleanup、身份门禁及预算回归未修改且通过受影响测试。

## 运行边界

Bookstore、Gazebo、Explorer Start、NavigateToPose、ComputePathToPose、正式 Heuristic/Ours episode：均为 0。本轮 Fake/合成 Action 仅用于接口生命周期测试，不构成真实导航证据。

## 剩余工作

需要下一轮补充最小 ROS message bridge harness：Algorithm 生产 `TagCh2DecisionResult` → ROS publisher/subscriber → Explorer `receiveTagCh2DecisionResult()` → 新请求/派发，并保存消息身份和请求模式摘要。完成后才能将 G8 提升为完整 PASS。
