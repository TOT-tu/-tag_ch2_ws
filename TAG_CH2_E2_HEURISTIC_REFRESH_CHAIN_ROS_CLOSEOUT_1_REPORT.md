# TAG_CH2-E2-HEURISTIC-REFRESH-CHAIN-ROS-CLOSEOUT-1

## 状态

`PARTIAL / END_TO_END_EVIDENCE_INCOMPLETE`

本轮补齐了隔离 ROS 消息桥接中 Explorer 生产接收回调、恢复计时器和目标派发的实际证据；但 Algorithm 的生产 `run_decision_cycle()` 结果发布与 Explorer 的生产候选重新生成尚未在同一次 ROS 测试运行中串联，因此不将 G6—G8 宣称为完整闭环。

## 实际修改

- Explorer：`test/test_control_service_and_idle.cpp`
  - 新增 `FrontierControlNodeTests.RosDecisionBridgePublishesRequestReceivesResultAndRefreshes`。
  - 通过正式 `/explore/tag_ch2/decision_request` publisher 验证请求身份及 source-index 映射。
  - 通过正式 `/explore/tag_ch2/decision_result` publisher 和 `FrontierExplorerNode` subscription 验证 `ONLINE_SELECTED` 接收、`send_selected_frontier_goal()` 及 Fake NavigateToPose dispatch。
  - 通过实际 `STATUS_RESTART_REQUIRED` 消息验证输入刷新恢复定时器、`baseline_fallback=false` 和旧 Decision 结果隔离。
- Algorithm：新增本报告、结构化结果和小型 JSONL 事件摘要；未修改生产算法源码。

## ROS桥接测试证据

测试源码：`frontier_exploration_ros2/test/test_control_service_and_idle.cpp`

实际命令（Jazzy Debug 容器，隔离 `/tmp/tagch2_ros_chain` 工作区）：

```bash
test_control_service_and_idle \
  --gtest_filter=FrontierControlNodeTests.RosDecisionBridgePublishesRequestReceivesResultAndRefreshes
ctest --test-dir /tmp/tagch2_ros_chain/frontier_exploration_ros2/build/frontier_exploration_ros2 \
  -R test_control_service_and_idle --output-on-failure
```

结果：专项测试 `1/1 PASS`；受影响 Explorer CTest `1/1 PASS`；完整 GTest 二进制 `37/37 PASS`。

关键断言：

1. `TagCh2DecisionRequest` 由 `FrontierExplorerNode::requestTagCh2Decision()` 发布，收到的 `session_id=test-session`、`batch_id=42`、`decision_id=61`、`source_indices=[7]` 与冻结候选一致。
2. `TagCh2DecisionResult(ONLINE_SELECTED)` 经真实 ROS publisher/subscriber 到达 `receiveTagCh2DecisionResult()`，并产生一次 `tag_ch2_refinement` Fake Goal dispatch。
3. `STATUS_RESTART_REQUIRED` 的 `FINAL_OUTPUT_CURRENCY_CHECK:INPUT_REFRESH_REQUIRED` 消息实际触发 `receiveTagCh2DecisionResult()` 的恢复分支；恢复等待状态被观察为 `true` 后由 200 ms 有界计时器清为 `false`，且未请求 baseline fallback。
4. 旧 `decision_id=61` 迟到结果被生产身份门禁拒绝，dispatch 数保持 1。

这部分属于 `SYNTHETIC_TEST` / `OFFLINE_ROS`，Fake Action 不构成真实 Nav2 证据。

## G6/G7/G8判定

| 项目 | 结果 | 依据 |
|---|---|---|
| G6 新 Candidate Batch/Request | `NOT_VERIFIED_IN_SAME_ROS_CHAIN` | 上一轮 Core 独立测试已 PASS，但本轮 ROS 恢复计时器未能在真实候选生成回调中取得新的生产 Batch |
| G7 新冻结输入与 Heuristic 零查询 DP | `PASS_SEPARATE_PRODUCTION_TEST` | `test_tag_ch2_decision_cycle` P0 G7：Decision 101/102、Batch 17/18、Costmap 5/6、查询数 0 |
| G8 ROS Result→Explorer Dispatch | `PASS` | 本轮正式 Result topic、Explorer subscription、身份检查及 Fake dispatch 测试 |
| G6—G8 同一连续因果链 | `NOT_VERIFIED` | 缺少 Algorithm 生产 ROS Result publisher 与生产候选生成的同一运行桥接 |

## 安全边界

- 旧目标重复派发：0。
- Input Refresh Baseline Fallback 请求：0。
- Heuristic `ComputePathToPose`：0。
- 真实 Bookstore/Gazebo/Explorer Start/NavigateToPose/ComputePathToPose：均为 0。
- 未修改 Currency、Admission、DP、Action 生命周期或探索器生产逻辑。

## 证据文件

- `TAG_CH2_HEURISTIC_REFRESH_CHAIN_EVENTS.jsonl`：`STRUCTURED_TEST_RESULT`，记录本轮事件顺序和未验证边界。
- `TAG_CH2_E2_HEURISTIC_REFRESH_CHAIN_ROS_CLOSEOUT_1_RESULT.json`：机器可读结果。
- 外部容器工作区及完整日志留在 `/tmp/tagch2_ros_chain` 和容器内，不纳入 Git。

## 交付自审

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：本轮新增测试修改位于 Explorer 仓库并随其提交；Algorithm 报告、结果和小型事件摘要位于本仓库。ROS Jazzy 镜像为外部依赖，身份为 `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。

`ACCEPTANCE_EVIDENCE_INTEGRITY: FAIL`：由于同一运行的 G6—G8 连续跨仓链仍未完成，不能标记 `COMPLETE_PENDING_GPT_REVIEW`。

## 遗留事项

需要后续在同一隔离 ROS 运行中接入 Algorithm 节点的正式 `run_decision_cycle()`/`TagCh2DecisionResult` 发布，并让恢复计时器重新进入 Explorer 生产候选流程、形成新的 Batch/Request/Decision 3。完成前不得把本报告状态升级为 COMPLETE，也不得进入真实 Pilot。

## Git交付

- Algorithm implementation/evidence commit：`86a66293cf21e8b9af74248a7fddd43b7b367647`；本报告追加勘误 commit：`d121be2`（远程 `origin/main` 已推送）。
- Explorer commit：`cecd7b18b7c63215dabb4aa6f70f1bc81e2e29af`（ROS桥接测试；远程 `origin/tag-ch2-dev` 已推送）。
- 两仓均保留用户已有未跟踪 E1 文件；未纳入本轮提交。
