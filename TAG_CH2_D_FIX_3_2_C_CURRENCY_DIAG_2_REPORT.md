# TAG_CH2-D-Fix-3.2-C-CURRENCY-DIAG-2 报告

本阶段新增只读、有界（32 条）currency diagnostics。`acquire_initial_freeze()`、`observe_currency()`及 executor `before_submit` 在同一次 `observe_full_currency_locked()` 结果上记录 INITIAL_FREEZE、DECISION 与 PRE_SUBMIT；身份不匹配另记 CURRENCY_IDENTITY_MISMATCH。记录不做 I/O，不参与决策。

`DecisionResult` 增加只读 `terminal_stage`，在初始冻结、冻结构建、决策 currency、查询选择、查询后 currency 和最终输出 currency 分支赋值；原终止判断未改变。审计 JSON 增加终止阶段、原始 reason 和 currency diagnostics（状态、hard-invalid、关键变化字段与 steady offset）。

本次未启动 bookstore、未调用真实 Nav2。真实冻结输入已在 R3 验证；真实 Nav2 Action、Admission、C_work 更新及最终在线 DP 仍为 `NOT_VERIFIED`。本报告交付前的完整 Jazzy Debug/CTest 尚需验收环境执行；不得将本次源码诊断实现视为真实 LEVEL-1/2/3 证据。
