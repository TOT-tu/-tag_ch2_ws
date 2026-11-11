# TAG_CH2 D-Fix-3.2-A 阶段报告

## 1. 范围与基准

- 算法仓库基准：`a83d2c6224637ca2f36ee2b9744aef2231a41f07`，本阶段只修改算法仓库。
- 探索器仓库保持 `tag-ch2-dev` / `43c2d60b926190d615670d38f7d765124f42b037`，未修改。
- 构建环境：`autonomous-exploration-benchmark:jazzy-harmonic`，镜像
  `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`，
  `ROS_DISTRO=jazzy`。
- 源码以只读挂载方式提供，在容器 `/tmp` 独立工作区构建；未覆盖
  `/opt/benchmark_ws`。

## 2. Action 执行器提取与 B3 迁移

原 B3 的单条 `ComputePathToPose` 生命周期（服务器等待、Goal 提交、Goal
响应、结果回调、期限、取消、迟到回调隔离及清理）从
`tag_ch2_single_edge_query.cpp` 提取为：

- `include/tag_ch2_ros_adapter/tag_ch2_planner_action_executor.hpp`
- `src/tag_ch2_ros_adapter/tag_ch2_planner_action_executor.cpp`

执行器复用现有 `QueryLifecycle`、`make_compute_path_goal()` 和
`adapt_nav2_action_result()`，公开非阻塞 `start()`、`tick()`、
`request_stop()`、`can_start_next()` 及事件回调。输入请求为
`shared_ptr<const PlannerQueryRequest>`；执行器不修改端点、planner 身份或
`use_start`，也不包含冻结、选边、Admission、预算、统一代价或证据输出逻辑。

`tag_ch2_single_edge_query` 已实际改为通过该执行器完成 Action 操作：
上层保留快照构建、关系顺序、前后 currency 检查、`QueryBudget`、
`gate_planner_result_by_currency()`、批次停止和 CSV/JSON 输出。执行器发出
唯一的 `SUBMISSION_ATTEMPT` 事件，B3 在该事件中调用既有
`QueryBudget::record_submission()`，因此每个实际发送 Goal 只记账一次；
服务器等待失败或提交前 currency 失败不消耗预算。

生命周期边界保持如下：

- 服务器等待超时为 `SERVER_UNAVAILABLE`，不发送 Goal；
- Goal 拒绝保留已提交事实且不产生 refined cost；
- pending 超时进入 `CANCEL_PENDING_HANDLE`，迟到 handle 必须取消；
- active 超时锁定 `TIMEOUT`，迟到成功不能覆盖；
- 清理期限耗尽报告 `CLEANUP_UNCONFIRMED`，并由 B3 保持
  `UNCONFIRMED_ACTION_CLEANUP` 停止规则；
- 回调使用 query ID、活动状态和销毁保护隔离迟到事件，最终完成事件只发出一次。

## 3. 确定性测试

新增 `test_tag_ch2_planner_action_executor`，注入假 Transport，实际驱动新
执行器并覆盖：

| 用例 | 结果 |
|---|---|
| T1 正常成功查询 | PASS |
| T2 服务器等待超时 | PASS |
| T3 Goal 拒绝 | PASS |
| T4 active 超时后迟到成功 | PASS |
| T5 pending 超时后迟到 accepted handle | PASS |
| T6 清理未确认 | PASS |
| T7 重复启动与迟到 query ID | PASS |
| T8 外部停止与提交事件 | PASS |

专项二进制输出：`D-Fix-3.2-A executor tests passed: 8/8`。

必要回归：

- `test_tag_ch2_planner_query_contract`：PASS
- `test_tag_ch2_online_admission`：PASS
- `test_tag_ch2_decision_ros_bridge`：PASS
- 核心 `tag_ch2_path_refinement` CTest：14/14 PASS（含
  `competition`、`online_decision`、`query_selection`、`decision_cycle`）
- ROS adapter CTest：7/7 PASS（含新增执行器测试）

## 4. Debug 断言与构建证据

容器内使用独立 Debug 工作区执行：

```bash
source /opt/ros/jazzy/setup.bash
colcon build --packages-select frontier_exploration_ros2 \
  tag_ch2_path_refinement tag_ch2_ros_adapter \
  --cmake-args -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON \
  -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
```

检查两份 `compile_commands.json` 中五个重点测试的实际编译命令：
`test_tag_ch2_decision_cycle.cpp`、`test_tag_ch2_query_selection.cpp`、
`test_tag_ch2_online_decision.cpp`、`test_tag_ch2_competition.cpp`、
`test_tag_ch2_online_admission.cpp` 均含 `-g`，且均未定义 `NDEBUG`（也未见
其他使 `assert()` 失效的选项）。测试运行的是本次独立 Debug 构建产物。

## 5. 真实 ROS 边界与后续依赖

本阶段未启动真实 Nav2 查询或 bookstore 烟测，真实 B3 Action 状态标记为
`NOT_VERIFIED`；未发送 `NavigateToPose`，未修改探索器，未修改旧 B3 证据或
开放问题台账。

D-Fix-3.2-B 可复用本执行器的不可变请求、提交/终态/清理身份和非阻塞事件，
但仍必须自行实现 DecisionContext 与完整在线决策链。以下三项继续作为前置
约束，不能由本阶段关闭：

1. 初始 DP、真实查询提交、Admission 和最终输出前的完整 currency 检查；
2. 冻结 `PlannerConfigurationIdentity` 与实际 Action 请求（尤其非默认
   planner ID、`use_start`）的一致性；
3. 同一逻辑决策复用一个 `DecisionContext`，地图更新不得无条件重置
   `B_q`/`B_dp`。

OI-02、OI-05、OI-06、OI-07、OI-09 及真实 ROS 收敛边界保持开放。
