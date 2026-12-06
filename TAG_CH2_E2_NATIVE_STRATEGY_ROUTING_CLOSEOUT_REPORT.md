# TAG_CH2-E2-NATIVE-STRATEGY-ROUTING-AND-ASYNC-LIFECYCLE-CLOSEOUT

状态：`COMPLETE_PENDING_GPT_REVIEW`

Explorer source revision used for the final build and tests: `28c69d7` (`tag-ch2-dev`).
Algorithm source baseline for the final build: `98ff4afe342abd0b20a51dbd1f849aca2d789868` (algorithm changes in this closeout are documentation/evidence only).

## 1. 范围与边界

本收尾修复仅处理 Explorer 策略路由、TAG_CH2 异步结果身份映射和导航目标取消/终态竞态。未修改风险评分、统一访问代价、DP、预算或两阶段查询数学定义；未启动 Bookstore/Gazebo/Explorer，未提交真实 `NavigateToPose` 或 `ComputePathToPose`。

运行计数：`bookstore=0`，`gazebo=0`，`explorer_start=0`，`NavigateToPose=0`，`ComputePathToPose=0`。

## 2. 实际修改

Explorer：

- `frontier_explorer_core_dispatch.cpp/.hpp` 增加唯一 `active_selection_policy()` 解析；TAG_CH2 的 Preemption、Blocked Goal 和 Escape 重选使用 TAG 当前策略，Original 使用 Native 策略；策略结果先入待派发队列，旧目标终态确认后才派发替代目标。
- `frontier_selection_policy.hpp` 增加独立 `selected_sequence_index`，异步结果可将过滤后的序列索引与原始 source index 分离绑定。
- `frontier_explorer_node.cpp/.hpp` 增加显式 `tag_ch2_legacy_decision_path_enabled`；新 TAG_CH2 生产模式拒绝策略完成失败后的旧接口回退，旧路径仅在显式启用时保留。
- `config/params.yaml` 与 `config/tag_ch2_online_explorer.yaml` 固化策略及旧接口门禁。
- `test_preemption_flow.cpp` 增加真实 Core 调度路径的 TAG-vs-Native 路由测试，并验证取消后终态再派发；`test_frontier_selection_policy.cpp` 增加 source/sequence 分离映射测试；节点生命周期测试显式声明 legacy 测试模式。

## 3. 状态所有权与异步生命周期

`FrontierExplorerCore` 是唯一的 Goal/Selection 调度状态所有者；策略只产生带 `SelectionIdentity` 的结果。Node 负责 ROS 消息身份和冻结候选端点校验，不直接绕过新策略进入旧接受入口。Preemption 结果写入单一 `pending_frontier_sequence`，先请求当前目标取消，只有可信终态回调才调用 `dispatch_pending_frontier_goal()`。Stop 会清除活动请求和待派发队列，迟到结果由 request id/session/batch/decision 校验拒绝。

## 4. 验收矩阵

| 要求 | 实际入口/测试 | 结果 | 证据 |
|---|---|---|---|
| Original→Native | `try_send_next_goal`, `test_frontier_selection_policy` | PASS | Explorer CTest |
| Heuristic/Ours 策略绑定 | Node strategy construction, policy tests | PASS | Explorer source + CTest |
| TAG Preemption 不调用 Native | `FrontierExplorerCore::consider_preempt_active_goal`, `TagCh2PreemptionUsesActiveTagPolicyInsteadOfNativePolicy` | PASS | Explorer test output |
| 取消后再派发 | `BlockedGoalReplacementLogsSkipVerb` | PASS | Explorer test output |
| source/sequence 分离 | `ExplicitSequenceIndexIsIndependentFromSourceIndex` | PASS | Explorer test output |
| 迟到、取消、Stop、旧终态 | `test_preemption_flow`, `test_control_service_and_idle` | PASS | Explorer CTest |
| TAG 旧接口回退隔离 | `tag_ch2_legacy_decision_path_enabled=false` 与显式 legacy 节点测试 | PASS | Node source + CTest |
| 研究算法回归 | Path Refinement 16/16 | PASS | `/tmp/e2_pilot_build_ws/build_native_closeout_final/tag_ch2_path_refinement` |
| ROS adapter 回归 | ROS adapter 24/24 | PASS | `/tmp/e2_pilot_build_ws/build_native_closeout_final/tag_ch2_ros_adapter` |
| NDEBUG 检查 | 四个 `compile_commands.json` 中测试命令检索 | PASS（0 条 NDEBUG） | 容器命令记录 |

### 运行命令

```bash
ctest --test-dir /tmp/e2-native-build/build/frontier_exploration_ros2 --output-on-failure
ctest --test-dir /tmp/e2_pilot_build_ws/build_native_closeout/tag_ch2_path_refinement --output-on-failure
ctest --test-dir /tmp/e2_pilot_build_ws/build_native_closeout/tag_ch2_ros_adapter --output-on-failure
```

构建使用 `autonomous-exploration-benchmark:jazzy-harmonic`，Debug、`BUILD_TESTING=ON`、`CMAKE_EXPORT_COMPILE_COMMANDS=ON`。ROS adapter 所需 C1 输入以只读历史证据目录复制到隔离容器，未修改 benchmark 工作区。

## 5. 研究配置边界

共同执行参数沿用已冻结 `config/params.yaml`（包括 `goal_preemption_enabled=true`、`escape_enabled=true`、`frontier_candidate_min_goal_distance_m=0.8`、`frontier_selection_min_distance=0.8`、`frontier_visit_tolerance=0.40`、`occ_threshold=65`、`dp_planning_horizon=8`）；TAG 在线配置明确 `tag_ch2_legacy_decision_path_enabled=false`。真实运行前仍需重新执行部署身份和无仿真 preflight，不能由本次离线通过自动取得运行授权。

## 6. 交付完整性

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`。本阶段正式依赖为 Explorer 源码、配置和测试，均纳入 Explorer 本轮提交；Algorithm 报告和结构化结果纳入 Algorithm 本轮提交。Docker/ROS Jazzy 镜像及历史 C1 输入属于外部依赖，版本和路径已在本报告及证据包中记录；大型日志、构建目录和真实运行原始数据不提交。

真实 native runtime：`NOT_VERIFIED`。
