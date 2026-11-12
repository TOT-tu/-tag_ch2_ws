# TAG_CH2-D-Fix-3.2-C-CURRENCY-DIAG-2-CLOSEOUT-2 报告

本次源码收尾修复：审计 JSON 输出 `currency_diagnostics_truncated` 和整数 `dropped_currency_observation_count`；满 32 条后首次真实 hard-invalid 观察替换一条非关键观察以保留证据；身份失配使用 `full_currency_observed=false` 与 `full_currency_status=null`，不伪造地图观察或版本字段。

原有决策、currency、Admission、DP、预算和 Action 生命周期未改。完整 T1--T6、D1--D3、E1--E2 测试矩阵尚未实际完成，故本报告不宣称 DIAG-2 完整验收或真实 LEVEL-1/2/3；真实 Nav2、Admission、C_work 和最终在线 DP 仍为 `NOT_VERIFIED`。
