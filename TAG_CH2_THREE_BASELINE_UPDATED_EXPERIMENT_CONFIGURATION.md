# Updated Three-Baseline Experiment Configuration

本轮后冻结建议：

| 项目 | Original | Heuristic | Ours |
|---|---|---|---|
| 选择器 | 原生 MRTSP DP | Heuristic DP | 风险-敏感性两阶段 DP |
| Planner 精化 Bq | N/A | 0 | 3 |
| DP / M / K / alpha | 原生 | 32 / 12 / 8 / 0.4 | 32 / 12 / 8 / 0.4 |
| Lightweight | N/A | ON | ON |
| Endgame | N/A | off | off |
| 起点 | S0 | S0 | S0 |
| ROI | 同一固定 ROI | 同一固定 ROI | 同一固定 ROI |

历史 Heuristic Lightweight OFF 运行与本配置不是同一实验条件，不得直接混入新的正式对照样本。98302 仅是工程 Pilot，不是正式统计样本。
