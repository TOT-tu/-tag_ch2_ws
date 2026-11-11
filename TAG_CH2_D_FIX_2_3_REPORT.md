# TAG_CH2-D-Fix-2.3 阶段报告

## 完成状态

D-Fix-2.3 已完成，交付纯 C++ 合成 Oracle 驱动的两阶段在线决策闭环。本阶段未引入 `rclcpp`/Nav2 依赖，不执行真实 `ComputePathToPose`、`NavigateToPose` 或探索器修改。

## 新增接口与职责

- `tag_ch2_decision_cycle.hpp/.cpp`
  - `DecisionOracle`：可替换的初始冻结、重冻结、currency观察、风险观察和查询提交接口；时间由 `now()` 注入。
  - `SyntheticDecisionOracle`：脚本化冻结批次、查询结果、currency事件、风险和steady时间推进。
  - `OracleQueryResponse` 明确区分 `NOT_SUBMITTED/SUBMITTED/COMPLETED`、原始B3状态、Admission类型、时间、来源身份和清理状态。
  - `run_decision_cycle()`：复用 `DecisionContext`、`FrozenDecisionContext`、`DpBudgetExecutor`、`QuerySelectionState`、`select_next_query()` 及既有冻结/接纳接口。
  - `DecisionResult` 提供三维终态、冻结身份、首目标/序列、累计预算和查询/代价/撤销轨迹。

## 闭环行为

1. 获取正式初始候选池并建立决策上下文、首次冻结和基准DP。
2. 每轮重新观察currency与风险，再调用两阶段选择器；选择器不扣查询预算。
3. Oracle只有在 `query_submitted=true` 时才调用 `record_query_submitted()`；失败/STALE/超时不退还预算，未提交不计预算。
4. 仅合法 `B3_CURRENT`/`ONLINE_ESTIMATE` 写入 `C_work`；`DIAGNOSTIC_ONLY`/`NO_RESULT` 保留 attempted 但不写矩阵。STALE与ONLINE_ESTIMATE在轨迹中保持区分。
5. 查询后执行currency硬失效检查、清理门禁、代价接纳、矩阵更新和下一轮DP；硬失效可通过新的正式候选批次调用 `refreeze_decision()`，不重置累计预算或阶段。
6. 最终输出前再次检查currency、代价年龄和当前矩阵DP；过期代价先撤销，不能继续使用旧 `C_work` 结果。清理未确认立即终止，不能通过重冻结绕过。

## 预算、期限和认证隔离

- `N_q`只由实际 `record_query_submitted()` 增加；`N_dp`只由 `DpBudgetExecutor` 的新增求解增加，首次baseline单独记录，缓存命中不计数。
- 两阶段选择器保留查询后至少一个DP单位；`T_cycle`到期后不提交新查询或启动新DP，但已提交查询仍可由Oracle返回并进行清理处理。
- `ONLINE_SELECTED`、`FALLBACK_SELECTED`、`NO_VALID_DECISION`、`RESTART_REQUIRED`、`QUERY_CLEANUP_UNCONFIRMED` 与 `StopReason`、`EvidenceLevel`、`VerificationScope` 分离。
- 本阶段不输出 `CERTIFIED`/`STRICT_CERTIFIED`；合成验证范围固定为 `SYNTHETIC_TEST`。在线估计保持 `ONLINE_HEURISTIC`，B3当前结果才可标记 `B3_OBSERVABLE_CURRENT`。

## 测试证据

证据等级：`SYNTHETIC_TEST`。

新增 `test_tag_ch2_decision_cycle.cpp` 覆盖：

- T1 正常两阶段闭环、累计查询/DP预算和首次baseline计数；
- T2 接纳在线代价后矩阵/DP更新及首目标真实翻转；
- T3 B3 `STALE` 保持原状态但以 `ONLINE_ESTIMATE` 接纳；
- T4 未提交、失败/无结果和清理未确认的预算与终止语义；
- T5 代价年龄、重新冻结和新批次隔离；
- T6 raw Costmap硬失效、停止旧冻结并成功重冻结；
- T7 微型exact-K问题的DP首目标/序列一致性；
- T8 清理异常和预算/期限门禁。

专项还直接断言 `a_before != a_after`、新的 `matrix_revision`/序列/首目标，以及 `max_refreezes=2` 时重复 freeze ID 在仍有额度时被拒绝。D-Fix-2.2选择器测试同步验证有效风险下的 `RISK_SENSITIVITY + DETERMINISTIC_BUDGET_FALLBACK` 语义。

本机临时目录执行：

```bash
colcon build --packages-select tag_ch2_path_refinement \
  --build-base <temporary> --install-base <temporary> \
  --cmake-args -DBUILD_TESTING=ON
colcon test --packages-select tag_ch2_path_refinement \
  --build-base <temporary> --install-base <temporary> \
  --event-handlers console_direct+
```

结果：`tag_ch2_path_refinement` 14/14 通过，包括 `competition`、`refinement`、`online_decision`、`query_selection` 和新增 `decision_cycle`。

因新增公开纯C++接口，使用 `autonomous-exploration-benchmark:jazzy-harmonic` 容器和只读探索器消息接口完成 `tag_ch2_path_refinement` 与 `tag_ch2_ros_adapter` 构建检查。仅有既有测试 warning，无本阶段新增编译错误。

## D-Fix-3边界与限制

D-Fix-3仍需将真实B3 Action生命周期、`build_planner_observation()`/`admit_cost()`受控证据链、真实多维currency观察和清理执行适配到本闭环；本阶段的Oracle资格只能用于合成测试。真实ROS/Nav2、bookstore探索、性能实验和严格地图同源认证均未验证。OI-05、OI-02、OI-06、OI-09不因本阶段关闭。

## CLOSEOUT-1 摘要

后续 CLOSEOUT-1 修正了合成查询事件时间推进、最终矩阵资格判定、最终硬失效终态和 Oracle 生命周期/Admission 合同检查，并补足真实 `run_decision_cycle()` 首目标翻转、第二阶段提交和过期撤销回退的回归。详见 `TAG_CH2_D_FIX_2_3_CLOSEOUT_1_REPORT.md`；真实 ROS 适配仍未验证。
