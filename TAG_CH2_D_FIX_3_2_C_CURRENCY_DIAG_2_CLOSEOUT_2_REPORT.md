# TAG_CH2-D-Fix-3.2-C-CURRENCY-DIAG-2-CLOSEOUT-2 报告

本次源码收尾修复：审计 JSON 输出 `currency_diagnostics_truncated` 和整数 `dropped_currency_observation_count`；满 32 条后首次真实 hard-invalid 观察替换一条非关键观察以保留证据；身份失配使用 `full_currency_observed=false` 与 `full_currency_status=null`，不伪造地图观察或版本字段。

原有决策、currency、Admission、DP、预算和 Action 生命周期未改。专项矩阵已完成：T1--T6、D1--D3、E1--E2 全部 PASS。

| 项目 | 实际测试 | 结果 |
|---|---|---|
| T1/T2/T3/T5/D3 | `test_tag_ch2_real_decision_oracle` | PASS |
| T4/D1/D2 | `test_tag_ch2_decision_cycle` | PASS |
| T6/E1/E2 | `test_tag_ch2_real_decision_oracle`（共享生产序列化函数） | PASS |

Jazzy Debug 三包构建成功；ROS adapter CTest 9/9、decision cycle CTest 1/1 通过；compile_commands 中 `-DNDEBUG` 均为 0。实际 probe launch JSON 已用 Python `json.load` 验证数组、布尔、整数及 canonical 字段。

真实冻结输入：R3 已验证；真实 Nav2 Action、Admission、C_work 更新和最终在线 DP 仍为 `NOT_VERIFIED`。本轮未启动 bookstore。
