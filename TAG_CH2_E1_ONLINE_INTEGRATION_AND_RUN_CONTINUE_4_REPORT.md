# TAG_CH2-E1-ONLINE-INTEGRATION-AND-RUN-CONTINUE-4

## 状态

`INCOMPLETE（通信预检通过；真实 episode 因重复 Explorer 实例门禁阻断）`

## CONTINUE-2 失效诊断

已读取 `/home/robot/TAG_CH2_E1_ONLINE_INTEGRATION_AND_RUN_CONTINUE_2_20261128_R1` 的 36 个决策 JSON 和 Explorer 日志，并生成：

`/home/robot/CONTINUE_2_DECISION_DIAGNOSTIC.csv`

统计结果：

| 项目 | 数量 |
|---|---:|
| 决策记录 | 36 |
| 查询提交总数 | 38 |
| `ACTION_FAILURE` | 22 |
| `HARD_INVALIDATION` | 10 |
| `QUERY_BUDGET_EXHAUSTED` | 2 |
| `PREPARATION_TIMEOUT` | 2 |
| `POST_QUERY_CURRENCY_CHECK` | 8 |
| `DECISION_CURRENCY_CHECK` | 2 |
| `INITIAL_FREEZE_ACQUIRE` | 2 |

失败后存在很短间隔的再次请求。现有证据能确认 currency、Action completion 和 initial freeze 失败均出现，但不足以证明地图或 Costmap 变化是唯一主要根因；具体未能确定的记录保持 `ROOT_CAUSE_NOT_DETERMINED_FROM_EXISTING_EVIDENCE`。

## CONTINUE-4-B 无 Gazebo 通信预检

使用已验证 Jazzy 镜像、ROS domain 215、当前独立 Debug overlay，启动 `frontier_explorer` 且 `autostart=false`，未启动 Gazebo、未发送 Start、未发送任何 Nav2 Action。

预检首次探测即确认：

- `/frontier_explorer` 可发现；
- `/control_exploration` 可发现；
- 类型为 `frontier_exploration_ros2/srv/ControlExploration`；
- Explorer 日志显示 service ready；
- overlay 中 Explorer 身份为 `f3675a7966b5fe4dd739c012ee49ed49d961b6b3`。

预检证据目录：`/home/robot/TAG_CH2_E1_ONLINE_INTEGRATION_AND_RUN_CONTINUE_4_DIAG`。

## CONTINUE-4-D 真实运行

本轮使用完整 Explorer revision 启动一次 Bookstore，并且控制客户端输出明确为：

```text
Exploration started [state=running, accepted=true, scheduled=false]
```

但随后图检查发现同一 ROS domain 中存在两个同名 `/frontier_explorer` 节点。`ros2 node info` 明确提示：

```text
There are 2 nodes in the graph with the exact name "/frontier_explorer".
```

这违反了本任务的唯一 Explorer 实例门禁。为避免把不确定的候选来源或导航行为当作正式证据，立即通过已有 Stop 接口安全停止：

```text
Stopping exploration [state=idle, accepted=true, scheduled=false]
```

本次运行没有生成任何 `decision_*.json`，也未将其计为有效在线闭环：

| 项目 | 结果 |
|---|---:|
| Bookstore 启动 | 1 |
| Explorer Start 请求 | 1（accepted） |
| 唯一 Explorer 实例 | 否，发现 2 个同名节点 |
| TAG_CH2 决策请求 | 0 |
| ComputePathToPose | 0 |
| NavigateToPose（验证节点） | 0 |
| 连续闭环 | 0 |

原始运行目录：`/home/robot/TAG_CH2_E1_ONLINE_INTEGRATION_AND_RUN_CONTINUE_4_R1`。

## 结论与剩余工作

服务发现问题已在最小环境中复现为可用；CONTINUE-3 的服务发现失败不是稳定的容器通信故障。CONTINUE-4 真实运行暴露的实际阻断是 Bookstore 启动后图中已有一个 Explorer，脚本又启动第二个 Explorer，造成重复实例。当前授权不允许再发送 Start 或开启第二个 episode，因此本轮停止，未达到三次连续闭环和 COMPLETE 条件。

后续必须先确定并移除 Bookstore 自带 Explorer 或调整入口使其只保留一个实例，再在新的授权下重新运行。不得把本轮 0 条决策记录描述为在线算法通过。
