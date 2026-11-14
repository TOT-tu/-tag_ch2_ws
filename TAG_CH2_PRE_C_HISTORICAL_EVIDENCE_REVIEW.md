# PRE-C 历史证据复核

状态：`REVIEW_COMPLETE`。本文件只复核已有提交证据；不重跑 Nav2、不重写历史 CSV，也不把不可恢复的数据补造出来。

## B3 P2-01：Action 与资格统计

复核对象为 [B3 closeout 报告](TAG_CH2_B3_CLOSEOUT_2_REPORT.md)、`TAG_CH2_B3_CLOSEOUT_2_EVIDENCE/BATCH_SUMMARY.csv` 与 `QUERY_WINDOWS.csv`。三条动态记录均有 `submitted=1`、`status=STALE`、`post_currency=OCCUPANCY_CONTENT_CHANGED`，而历史 `success=0` 是“当前有效精化成功”的旧统计口径，不是可恢复的 Nav2 Action 成功计数。

| 指标 | 严格定义 / 对应字段 | 可由现有小型证据确认 |
|---|---|---|
| `N_action_success` | Action 的可信终态为 `PlannerExecutionStatus::SUCCESS`（B3 原始执行字段 `action_terminal`） | `NOT_VERIFIED`：提交的 `BATCH_SUMMARY.csv` 未保留该列；不得因报告文字改写为 3 |
| `N_planner_path_returned` | 成功终态且返回路径对象/路径长度已记录 | `NOT_AVAILABLE`：历史 `QUERY_WINDOWS.csv` 无路径字段 |
| `N_stale` | 最终 B3/currency 状态为 `STALE` | 3（`QUERY_WINDOWS.status`；`BATCH_SUMMARY.stale` 总和） |
| `N_b3_current` | 结果在 use-time 具有 `B3_CURRENT` 资格 | 0（`refined_current=0`；三条均 `STALE`） |
| `N_online_admission_accepted` | `AdmissionKind` 为 `B3_CURRENT` 或 `ONLINE_ESTIMATE` 且已写入工作矩阵 | 0：三条 `current_refined_cost` 为空且 `refined_current=0`；历史摘要没有独立 admission ledger |

因此历史叙述“Nav2 成功返回后因 currency 变为 STALE”只能作为当时运行日志的文字陈述，不能提升为可机读的 `N_action_success=3`。正确勘误是：`success=0` 应解释为**当前有效精化/资格成功为零**，而不是反证规划器执行失败。

## B3 P2-02：查询窗口字段可恢复性

`QUERY_WINDOWS.csv` 可以可靠提供 `run_id`、`query_id`、冻结时的地图版本、submit/terminal steady 时间、窗口地图事件计数、pre/post currency、最终 `STALE` 与空的 `current_refined_cost`。它不能恢复下列原始对象；本次不以重新规划补充它们。

| 需要字段 | 历史状态 | 原因 |
|---|---|---|
| source / target endpoint | `NOT_AVAILABLE` | 提交的窗口 CSV 未包含端点 |
| returned path start / goal | `NOT_AVAILABLE` | 无保存 Path 消息或路径端点列 |
| path point count / polyline length | `NOT_AVAILABLE` | 无保存路径点或长度 |
| refined cost | `NOT_AVAILABLE`（对当前精化）；空值是合规的 STALE 结果 | `current_refined_cost` 为空，不能估算 |
| Nav2 error code | `NOT_AVAILABLE` | 小型 CSV 未含字段 |
| 原 planner execution status | `NOT_VERIFIED` | 运行代码可输出 `action_terminal`，但提交摘要没有它 |
| final currency status | `VERIFIED` | 三行均为 `OCCUPANCY_CONTENT_CHANGED`，最终状态 `STALE` |

历史原始 CSV 未改写。后续若找到同一 `run_id/query_id` 的原始 `QUERIES.csv`，必须先核验该复合身份再形成补充表。

## B3 P2-03：时间窗口、几何和走廊

实现核查：`tag_ch2_single_edge_query.cpp` 将事件的 `steady_time_ns` 与单条查询的 `[query_submit_steady_ns, query_terminal_steady_ns]` 作包含边界比较；ROS/header 时间另列保存，未替代 steady 时间。地图 content/receive version 来自 `MapSnapshotStore`，而不是 header 时间推断。几何不同时，`compare_occupancy_content`/`compare_costmap_content` 标记 `geometry_changed`，不进行同索引栅格差分；走廊内/外计数仅输出诊断，未进入 currency 判定。

现有 `test_tag_ch2_query_diagnostics` 实际覆盖同几何内容变化、几何变化不进行索引比较及 64 位身份 JSON；B3 证据的窗口边界及 header/steady 分列可由 `QUERY_WINDOWS.csv` 和 `MAP_UPDATE_EVENTS.csv` 复核。未发现需要改变资格规则的缺口；本阶段不重构已验收的 B3 诊断系统。

## C-1 风险模式与降级原因复核

来源：`/home/robot/TAG_CH2_D_FIX_3_3_C_1_REAL_VERIFY_20261114/run_01/TAG_CH2_D_FIX_3_2_C_AUDIT.json`（仓库外原始生产审计，run 5501）。

| 选择 | freeze / revision-before | mode / basis | 关键候选事实 | 结论 |
|---|---:|---|---|---|
| 第二次 | 1 / 1 | `RISK_SENSITIVITY` / `RISK_SENSITIVITY` | 三候选均 `risk_valid=true`，risk/priority 分别不同；3→1 被选择 | 联合模式实际运行，风险值进入 priority 计算；在相同 sensitivity 条件下，风险区分候选，故“风险实质改变选边”=`VERIFIED` |
| 第三次 | 1 / 2 | `SENSITIVITY_ONLY` / `SENSITIVITY_ONLY` | 候选均 `risk_valid=false`、`risk_score=null`；sensitivity 已评估，选中 0→1 | 直接原因是风险资格不足；生产审计未把“过期/缺失/身份不一致”分开，因此其更深原因=`NOT_VERIFIED`。选择依据是实际 `SENSITIVITY_ONLY`，非 DP 预算回退 |

审计逐项摘录（所有条目 `phase=PHASE2`、`sensitivity_evaluated=true`、`sensitivity_state=STRICT_FLIP`、`priority_tier=0`、`not_evaluated=false`）：

| revision-before / selected edge | 候选 edge | risk_valid / risk_score | sensitivity_score | priority_score / selected |
|---|---|---|---:|---|
| 1 / 3→1 | 0→3 | true / .1871864979681198 | 14.475177654759733 | 2.709557812660856 / false |
| 1 / 3→1 | 3→1 | true / .43623208460925345 | 14.475177654759733 | 6.3145369234251225 / true |
| 1 / 3→1 | 1→4 | true / .31529613146182817 | 14.475177654759733 | 4.563967516768442 / false |
| 2 / 0→1 | 0→1 | false / null | 95.89312269477205 | 95.89312269477205 / true |
| 2 / 0→1 | 1→3, 3→4 | false / null | 95.89312269477205 | 95.89312269477205 / false |

结论：联合模式实际运行=`YES`；风险是否实质改变选边=`VERIFIED`；降级直接原因=`risk_valid=false`（仅此可证）；降级后依据=`SENSITIVITY_ONLY`。

## R4 / C-1 / C-2 统一代价参数复核

R4 指 `TAG_CH2_D_FIX_3_2_C_REAL_VERIFY_R4_REPORT.md`；C-1/C-2 指对应 3.3-C 报告。`实际` 必须有报告或审计/启动证据；源码默认值不是运行实证。

| 参数 | 源码默认 | R4 | C-1 | C-2 | C 阶段建议 |
|---|---:|---|---|---|---|
| distance_weight | 1.0 | `DEFAULT_ONLY` | `DEFAULT_ONLY` | `DEFAULT_ONLY` | manifest 固化实际值 |
| sensor_range_m / gain_exponent | 0.0 / 0.0 | `DEFAULT_ONLY` | `DEFAULT_ONLY` | `DEFAULT_ONLY` | manifest 固化实际值 |
| start_tolerance_m / goal_tolerance_m / cost_epsilon | 0.0 / 0.0 / 1e-9 | `DEFAULT_ONLY` | `DEFAULT_ONLY` | `DEFAULT_ONLY` | 显式记录 |
| corridor_half_width_m / occupied_threshold | 0.5 / 65 | `DEFAULT_ONLY` | `DEFAULT_ONLY` | `DEFAULT_ONLY` | 显式记录 |
| risk weights occupied / unknown / nav-cost | .4 / .2 / .4 | `DEFAULT_ONLY` | `DEFAULT_ONLY` | `DEFAULT_ONLY` | 显式记录 |
| planner id / use_start / configuration version | GridBased / true / 1 | GridBased / true / `DEFAULT_ONLY` | GridBased / true / `DEFAULT_ONLY` | GridBased / true / `DEFAULT_ONLY` | 固化配置内容及版本 |
| horizon / query budget / dp budget / alpha | 3 / 1 / 32 / .4 | `NOT_VERIFIED` | 3 / 3 / 32 / .4 | 3 / 3 / 32 / .4 | 按问题 manifest 固化 |
| cost_max_age_s / risk_max_age_s | .5 / .5 | `NOT_VERIFIED` | .5 / .5 | .5 / .5 | 显式记录 |

当前 `QueryConfigurationValues` 和统一代价实现只使用距离、信息收益、端点容差与 epsilon 等配置；已决定移除的**起点运动时间项不在统一访问代价公式中**。本表不把 launch 默认值误说成 R4/C-1/C-2 的运行时审计值；C 阶段应在 manifest 中保存解析后的实值和配置指纹。
