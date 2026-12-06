# TAG_CH2-E2-CURRENCY-FAILURE-ROOT-CAUSE-DIAGNOSIS

## 状态与边界

`DIAGNOSIS_COMPLETED_PENDING_GPT_REVIEW`

本轮仅进行离线证据和源码诊断。未修改 C++、配置或测试，未启动 Docker/Gazebo/Bookstore，Explorer Start、NavigateToPose、ComputePathToPose 均为 0（本轮诊断阶段）。

运行证据目录：`/home/robot/TAG_CH2_E2_PERSISTENT_GATE_HEURISTIC_VERIFY_20261207/heuristic_run/`。运行时身份：Algorithm `0f4f4fe63e62415525bf78976c936906f12ca1ca`，Explorer `b22ad1a905b647eac65c2733e8b9d71b92f84c39`。诊断源码基线为 Algorithm HEAD `0d8d874a786756a9f171e7c97025f35ac3a74106`、Explorer HEAD `6226dc135035aee7a1193eff574fdc90b997c528`。

## A. Decision 2 的实际 Currency 证据

Decision 2 的 session=`frontier-explorer-1796580443388416398-1`，batch=`2`，freeze=`2`。初始冻结与第一次决策观察均为 `CURRENT`，并非一开始就身份失配：epoch=0；冻结/当前 occupancy content=8；冻结/当前 cost content=17；候选接收计数=4；`source_missing=false`；`fence_changed=false`。

第三次观察（`DECISION_CURRENCY_OBSERVATION`）才变为硬失效：

| 字段 | 实际值 |
|---|---|
| `occupancy_changed` | false |
| `raw_cost_changed` | true |
| `candidate_changed` | false |
| `epoch_changed` | false |
| `geometry_incompatible` | true |
| `endpoints_changed` | false |
| `explorer_params_changed` | false |
| `local_params_changed` | false |
| `planner_config_changed` | false |
| `source_missing` | false |
| `fence_changed` | false |
| `full_currency_status` | `STALE` |
| `decision_hard_invalid` | true |
| `reasons` | `["raw_cost_changed", "geometry_incompatible"]` |

版本证据为冻结 cost content=17、当前 cost content=18；occupancy 仍为 8，epoch 仍为 0。该次观察的 before/after cost content 均为 18，故没有证据表明观察窗口内部又发生了 Fence 变化；这是相对于冻结快照的 Costmap 内容/几何变化，不是 `fence_changed` 触发，也不是 `source_missing` 或候选身份失配。诊断 JSON 没有保存几何尺寸/原点差异，具体几何变化类型 `NOT_VERIFIED`。

源码链条为：`RealRosDecisionOracle::observe_full_currency_locked()` → `observe_full_currency(...)` 比较冻结地图/Costmap与当前数据；`convert_full_currency()` 将 `INDETERMINATE` 或 `fence_changed` 保守映射为 `source_missing`；本次 fence 和 source_missing 均为 false。`OracleCurrencyObservation::hard_invalid()` 明确把 `raw_cost_changed` 或 `geometry_incompatible` 判为硬失效。`run_decision_cycle()` 在循环中的 `hard_response()` 先发现该状态，最终输出检查也无法绕过该安全门禁，因此记录 `NONRECOVERABLE_CURRENCY_INVALIDATION`。

`source_missing` 并非本次根因；只有 `convert_full_currency()` 遇到 Fence/INDETERMINATE 时才会间接置位。此处 `full_currency_observed=true`，不存在数据源身份失配证据。

## B. Decision 1、Goal 与 Decision 2 时间线

1. Decision 1：batch=1，freeze=1，opportunity=1，attempt=1；零查询 DP 分支记录 `QUERY_BUDGET_EXHAUSTED`，采用缓存的 baseline DP 结果并输出 source_index=0。
2. Explorer 接受 TAG_CH2 goal，UUID=`89b65327da0ab80df4822c44e9e9990f`。
3. 运行日志随后出现新的 `TAG_CH2 decision requested`，紧接着记录该 Goal `terminal_status=5`（CANCELED）。证据没有保存 cancel response 的 reason/debug 行，因此“具体谁发起取消”只能标记 `NOT_VERIFIED`。
4. 配置文件显示该 Heuristic 派生配置启用了 `goal_preemption_enabled=true`、`goal_skip_on_blocked_goal=true`、`tag_ch2_baseline_fallback_enabled=true`。源码中 TAG_CH2 map-triggered preemption 会设置 `tag_ch2_preemption_pending_`，请求活动 Goal 取消，并在可信终态后重新进入统一 TAG_CH2 决策路径。因此该取消与 TAG_CH2 preemption 路径相容，但没有足够日志证明是 visible-gain、blocked-goal、近目标完成还是 Stop 触发；这些细分原因均为 `NOT_VERIFIED`。
5. 没有 Goal feedback/位姿轨迹可用于判断取消前是否接近目标，故“接近目标”=`NOT_VERIFIED`。Goal 终态不能直接解释为 Nav2 失败。
6. Decision 2：batch=2，freeze=2，初始两次观察为 CURRENT；第三次观察发现 raw cost 17→18 且 geometry incompatible，状态 STALE/hard invalid。`decision_2_traces.json` 显示 `final_dp_executed=false`、`final_dp_attempted=false`、`final_adopted_dp_source` 为空；因此没有证据表明 Decision 2 已完成可输出的 DP。虽然 trace 保留 `current_first_target=1` 和候选序列 `[1,3,4,2,5]`，它属于 query-selection 阶段缓存/输入信息，不是通过最终 Currency 门禁的有效首目标。

## C. 恢复次数耗尽

Explorer 源码在首次进入 TAG_CH2 opportunity 时将 attempt 计数置零，每次正式决策请求后递增。`tag_ch2_baseline_fallback_enabled=true` 时 `max_attempts=2`，否则为 4。故本次实际边界为同一 opportunity 最多两次 attempt：Decision 1 为 attempt 1，可信旧 Goal 终态后的下一次 TAG_CH2 决策为 attempt 2。Decision 2 的结构化摘要没有保存 opportunity/attempt 字段（`null`），但同一 session、连续 batch 以及源码保留计数规则支持该顺序；该字段缺失本身标记为 `PARTIAL_EVIDENCE`。

Decision 2 的非恢复性硬失效由 `receiveTagCh2DecisionResult()` 直接进入 `cancel_tag_ch2_decision()`，而不是请求 baseline fallback；只有明确的 recoverable reason（如纯 raw-cost change 或 preparation timeout）才会重新打开恢复计时器。随后调度器再次检查时 attempt 已达到 2，输出 `EXPLORATION_RECOVERY_EXHAUSTED` 并停止会话。没有证据表明本次实际请求过 `BASELINE_FALLBACK`；Decision JSON 的 `baseline_fallback=false`，且日志无 fallback 请求。该耗尽符合当前安全门禁代码，但对 Heuristic 来说属于“输入快照变化后没有重新获取新合法快照”的严格阻断，而不是 Nav2 目标失败本身。

## D. Heuristic 与 Ours 的 Currency 边界

### Heuristic（Bq=0）

- 初始冻结必须具有完整联合来源；非 baseline 路径要求初始 Currency 为 `CURRENT`。
- 决策循环每次选择前检查 `hard_response()`；raw cost、候选、epoch、几何、端点、参数、planner 配置或 source missing 任一项都会硬失效。
- 零查询 DP 可复用 baseline DP 缓存，但最终输出仍执行 Currency 检查；本次第二次决策在最终 DP 前就被硬失效阻断。
- 规划 Action 查询相关的 submit/complete/use Admission 对 Heuristic 没有实际作用，因为 `submitted_q=0`；但当前共享的输入快照有效性门禁仍然作用于 Heuristic。
- 因而当前机制确实可能把正常探索过程中的 Costmap 内容/几何更新当成不可恢复错误，即使 Heuristic 没有使用在线规划代价。

### Ours（两阶段查询）

- 查询前必须是冻结身份一致且 Currency CURRENT；Action submit 前再次检查。
- 查询完成后的 `at_complete`/`at_use` 必须保持身份、时间、Costmap、候选及 Planner 配置有效，Action cleanup 必须确认。
- 只有满足上述条件的结果才能进入 Cost Admission 并更新 `C_work`；不得放宽身份、时效或 cleanup 检查。
- 最终输出仍须通过 Currency 检查。输入快照变化与查询结果有效性在语义上可以分开：前者决定是否需要重新冻结，后者决定某条 Action 结果能否进入工作矩阵。

## E. 两个最小修改方向（仅建议，不执行）

**方案 A：Heuristic 采用与零查询 DP 相匹配的输入有效性检查。** 可能涉及 `run_decision_cycle()` 的 Heuristic/zero-query 分支及其 Oracle 门禁适配：保留联合快照存在、候选身份、epoch/geometry 基本一致性，但不把仅用于在线 Planner 结果 Admission 的 raw-Cost 变化直接当作 Heuristic 查询失败。该方向不改变 DP 数学模型、不消耗查询预算，但必须明确允许的 Costmap 变化边界，并由现有 decision-cycle 与真实入口测试验证。

**方案 B：Ours 保留严格 Action Admission，在明确可恢复的输入失效时重新获取快照或安全转入零查询 DP。** 可能涉及 `RealRosDecisionOracle::acquire_refreeze()`、`run_decision_cycle()` 的 recoverable 分类以及 Explorer 的 `receiveTagCh2DecisionResult()` 恢复分支。raw-cost-only、仍具备完整身份的新快照可进入受限恢复；geometry/candidate/epoch/source identity 变化仍必须阻断。该方向不改变查询预算数学定义；重新冻结不得重置 Episode 预算，转入 baseline 必须保留显式状态和审计。两方向均可用现有 SyntheticDecisionOracle/FakeTransport、Decision-cycle 和 ROS adapter 单元测试覆盖。

## 未能从现有证据确认的事项

- 具体 cancel response 发起者及 reason/debug 字符串：`NOT_VERIFIED`。
- Goal 取消前机器人是否已接近目标：`NOT_VERIFIED`。
- `geometry_incompatible` 的具体 frame、尺寸、分辨率或原点差异：`NOT_VERIFIED`。
- Decision 2 结构化 JSON 未保存 opportunity/attempt 字段；同一 opportunity 的 attempt=2 由日志顺序与源码计数规则支持，但字段本身为 `PARTIAL_EVIDENCE`。
- 无法仅凭该运行判断应否恢复原生 preemption 语义或改变 Heuristic Currency 门禁；需 GPT 审查后另行授权修复。

## 证据 SHA-256

| 原始文件 | SHA-256 |
|---|---|
| `decision_1.json` | `05058f9376e86a37dd58efefa7e8c8cb413e48ab2056a7a10475b8f84d630eb1` |
| `decision_1_traces.json` | `6331aebda1aa0008311661064299e3fe41f2460c248927e3d2c0282ca70ad4f0` |
| `decision_2.json` | `666c329d4e747091ab1957e3765128aa994002b62e9eac9098c342aa456e6de3` |
| `decision_2_traces.json` | `beb8f6faecbb9aa7c6f32b5d713325930b78da49948a811de691695d3c440ac0` |
| `tag_ch2_online.log` | `3b7f92c67a0339ecbba619376f32ee77592da884d74802a542a36c73cc7a3f0b` |
| `frontier_explorer.log` | `fb45488ae0a58c8030042ee01130d2182dba25767680a6258adc7d452477f129` |

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`（本轮仅新增诊断报告/结果；原始 ROS 证据保留在仓库外并以路径和 SHA 绑定）。
