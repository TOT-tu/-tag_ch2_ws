# Heuristic/Ours Lightweight Parity Contract

| 项目 | Heuristic DP | Ours Two-Stage |
|---|---:|---:|
| selection strategy | `heuristic_dp` | `two_stage_ours` |
| M / K | 12 / 8 | 12 / 8 |
| Bq | 0 | 3 |
| Bdp / alpha | 32 / 0.4 | 32 / 0.4 |
| Lightweight Raw Cost Currency | ON | ON |
| Endgame | off | off |

正式入口 `run_ch2_formal_bookstore.sh`、E2 校验、E1 参数传递和 prestart readback 已统一。Original 不创建 TAG_CH2 online node，也不启用该策略。

安全语义没有改变：Raw-only 变化只能进入既有非认证估计路径；Occupancy、几何、候选身份、epoch、fence、endpoint、参数、source 或 cleanup 失效仍拒绝。Heuristic 不提交 Planner 精化查询，也不执行 Ours Phase 1/2。

证据：`98301` preflight PASS；`98302` `prestart_parameter_readback.json` PASS；真实运行 `decision_navigation_closure_summary.json` 显示 `planner_submission_count=0`。
