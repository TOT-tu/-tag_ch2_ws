# TAG_CH2-D-Fix-3.2-C-CURRENCY-DIAG-1 报告

## D1：R3 证据分析

读取的实际证据为 R3 的四份审计 JSON、四份 probe 日志、`runtime/explorer.log`、环境 build/identity/stop 日志。未启动 bookstore，未修改探索器。

run_01（3302）可确认的序列为：probe 在 ROS 时间 `1794475556.773131022` ready；收到 5 occupancy、3 raw Costmap、1 candidate；建立冻结（session `frontier-explorer-1794475506336802593-1`、batch 13、epoch 0、occupancy content 4、cost content 2、7 candidates、`K_eff=3`）；`run_decision_cycle()` 随即以 `HARD_INVALIDATION` 返回，`submitted_q=0`。probe 于 `1794475559.098399694` finalized，决策总耗时 `15355248 ns`。

该 15.36ms 是决策总时长，并非首次失效观测时间；历史证据没有 observation sequence、steady offset、`FullCurrencyObservation::reasons`、before/after receive/content versions 或字段布尔值。因此 `Δt_invalid=NOT_RECONSTRUCTABLE_FROM_R3_EVIDENCE`，具体硬失效原因结论为 `NOT_IDENTIFIABLE`，不能把 occupancy 更新或 fence 改变臆断为根因。

源码合同确认：`observe_full_currency()` 分别比较 occupancy、raw cost、epoch、几何、candidate、端点、参数、planner 与 source；`fence_changed` 产生 `INDETERMINATE`。bridge 将 `INDETERMINATE/fence_changed` 保守映射为 `source_missing`，而 D-Fix-2 `hard_invalid()` 在首次 `observe_currency()` 时终止；`max_refreezes=0` 使其返回 `HARD_INVALIDATION`，查询前终止。occupancy 单独变化不等同于硬失效，必须结合该映射和实际字段判断。

## D2：候选缺失

run_02/03 的审计均为 candidate=0、candidate rejected=0、joint/freeze rejected=0；probe 已在各自窗口开始时 ready。explorer 日志显示持续发送并接受 frontier goals，但没有候选 batch 发布日志或 ROS topic recorder。因此分类为 `INSUFFICIENT_EVIDENCE`：不能证明未发布、发布早于订阅或发布未接收；唯一可确认的是节点未接收到新批次，不能称为“候选过期”。候选 export 是选择/重选事件驱动而非周期发布。

## D3 与 D4

本轮未修改源码：D1 已证明历史证据不足，下一步应先实施指令规定的最小只读 bounded currency diagnostics（INITIAL_FREEZE、首次 DECISION_CURRENCY_OBSERVATION、PRE_SUBMIT），并以 D3-T1--T4 验证，不能改变 currency、Admission、DP 或生命周期。

唯一优先建议：完成该诊断后，在新探索 episode 中先启动验证节点并确认订阅，再 Start 探索器；下一次验收的关键证据是首次 decision currency 观察的所有字段、版本 fence 与 steady offset。此为实验组织与可观测性补充，不是对 run_01 的算法根因判定，也不建议放宽严格性或自动 refreeze。
