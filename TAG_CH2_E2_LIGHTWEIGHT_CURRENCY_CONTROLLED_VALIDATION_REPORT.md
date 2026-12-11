# TAG_CH2-E2 Lightweight Currency Controlled Validation

状态：`LIGHTWEIGHT_LIVENESS_GAIN_SAFETY_NOT_PROVEN`

本轮未修改正式在线 Currency 放行条件，未修改 Ours、Planner、DP 或 Input Refresh 预算，未启动真实 ROS/Bookstore。新增内容仅为生产核心库参与的确定性测试夹具和报告。

## 1. 生产接纳语义

### FullCurrency

`FullCurrencyStatus::CURRENT` 要求冻结与当前地图内容、Epoch、几何、Candidate 身份、参数、Planner 配置及其它来源条件一致。Raw Costmap 内容变化会产生 `raw_cost_changed` 和 `STALE`，不能通过布尔条件改写为 CURRENT。

### Risk admission

`admit_risk()` 要求风险特征有效、关系身份匹配、正式 Candidate 来源、地图来源可用、年龄合格，并把 Raw Costmap、Candidate、Epoch、Geometry、端点、参数、Planner 和 Source 变化作为 hard invalidation。Raw-only 变化不会被转换为有效风险分数。

### Cost admission

`admit_cost()` 首先要求成功 Action、有效路径、完整 query identity、diagnostic refined cost、Planner identity 和清理确认。它逐项检查 submit/complete/use 三个时间点：Raw、Epoch、Geometry、Candidate、端点、参数、Planner 或 Source 任一 hard invalidation 都会留下原因并返回 `DIAGNOSTIC_ONLY`。

只有没有这些 hard invalidation、且代价年龄和 deadline 合格时，结果才可能进入普通可用代价；三个时间点均为 CURRENT 且原始 B3 成功时为 `B3_CURRENT`，否则为 `ONLINE_ESTIMATE`。因此当前 `ONLINE_ESTIMATE` 不能直接复用于 Raw-only stale 结果。

## 2. 不可放宽与可估计边界

必须保留：所有 source/query identity、Action 成功及有效路径、时间顺序、清理确认、地图来源、Candidate/端点、Epoch、Geometry、参数、Planner identity、年龄和 deadline 检查。

可以成为普通估计的条件，只能是生产 `admit_cost()` 已经允许的非 hard 状态差异，例如没有 Raw/Epoch/Geometry/Candidate/参数/Planner 等失效，且输入身份和执行证据完整。Raw-only 变化不属于当前可估计类别。

风险特征当前来自冻结 Joint Snapshot 的 Occupancy/Raw Costmap。Raw 变化后，风险要么在新的合法 Snapshot 中重算，要么不能作为当前 Decision 的有效风险；不能只更新风险分数后保留旧 Freeze。

## 3. 受控对照实验

相同候选池、身份、Planner 响应、查询预算和 Decision Cycle 下，测试了三种测试策略：

| 策略 | Raw 变化序列 | 目标输出 | 质量状态 |
|---|---|---|---|
| Strict | 生产 hard invalidation | 无可采用首目标 | `DECISION_QUALITY_VERIFIED=false` |
| Lightweight（测试专用） | 将同一 Planner 估计作为非 hard 输入 | 有可输出首目标 | `DECISION_QUALITY_VERIFIED=false` |
| No Raw Gate（诊断上限） | 不提供质量资格 | 可输出仅作为上限 | `REFERENCE_NOT_AVAILABLE` |

结果：Lightweight 相对 Strict 提高了测试中的 `DECISION_OUTPUT_AVAILABLE`，但没有可认证参考 Decision，且尚未通过当前 ROS Adapter 的 `admit_cost()` 生产路径证明 Raw-only 估计安全。因此结论必须是 `LIGHTWEIGHT_LIVENESS_GAIN_SAFETY_NOT_PROVEN`，不能批准生产实施。

这不是证明旧 Decision 仍最优，也不是证明新首目标质量；输出目标与质量验证被明确分开。

## 4. T5–T7 状态

- T5 Candidate 身份变化：生产 `same_frozen_source_identity()` 拒绝 batch identity 不一致；受控 C++ 测试 PASS。
- T6 Planner 结果资格：当前生产规则已明确 Raw-only stale 应为 `DIAGNOSTIC_ONLY`，但本轮没有可用的当前 Jazzy ROS Adapter 构建环境来执行 `admit_cost()` 的完整 T6 夹具，状态 `NOT_RUN`。
- T7 Working Matrix/Final DP：受控 C++ 测试确认 Strict 不采用 stale 结果，测试专用 Lightweight 只有在显式非生产策略下才输出 Working Matrix，并记录 `FINAL_DP_RESULT`；状态 PASS（核心 Decision Cycle 范围）。

## 5. 最终判断

1. Raw 全图一致性是当前生产严格认证 Decision 的必要条件之一，但不是所有普通滚动输出的唯一理论条件。
2. 身份、来源、Action、路径、清理、Epoch、Geometry、Candidate、参数、Planner、年龄和 deadline 检查必须保留。
3. 当前 `ONLINE_ESTIMATE` 不能直接复用 Raw-only stale 语义；需要新的、单独命名且经过 T6 生产 Adapter 验证的证据等级，不能修改 hard invalidation 布尔值。
4. 测试专用 Lightweight 在同输入下减少了完整废弃，但只证明输出率，不证明质量或安全。
5. 未接受旧 Planner 结果或不合法 Candidate；Strict 路径没有采用 stale 结果。
6. 不需要改变论文方法定义；若未来引入估计模式，必须独立披露，不能记作 B3_CURRENT 或 Ours 严格认证。
7. 当前不允许实施最小生产改造。下一步唯一入口是补齐当前 ROS Adapter 的 T6 生产资格测试和参考决策证据，然后独立审查是否定义新的估计证据等级。

环境核查记录：尝试以当前 Algorithm HEAD 配置 ROS Adapter 时，主机 ROS 2 Humble 可找到 `ament_cmake` 和 `nav_msgs`，但缺少 `nav2_msgs`，配置在 `find_package(nav2_msgs)` 处停止。历史构建产物未用于 T6 判定。
