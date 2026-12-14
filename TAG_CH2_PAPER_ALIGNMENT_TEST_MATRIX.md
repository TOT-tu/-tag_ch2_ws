# TAG_CH2 Paper Alignment V1 — Test Matrix and Change Plan

状态：Stage A 建立；后续项按阶段提交。`PASS` 只表示对应行为已经实际执行并断言，不由源码存在、编译或文件摘要替代。

| Stage | 强制内容 | 生产入口/实现位置 | 测试输入与断言 | 当前状态 |
|---|---|---|---|---|
| A | 论文、代码、参数、历史数据追溯 | docx + `cost_model.cpp`, `query_selection.cpp`, candidate contract, risk CSV | 公式/行号核对；26 Problem/910 relation/2080 records 不改 | PASS |
| B1 | 统一 cost profile identity/validation；历史 profile 不变 | `UnifiedCostConfig` 生产入口、offline strategy config | profile 序列化/必需身份验证、非负参数和候选池保留身份；历史 800 回归 | PASS — `test_tag_ch2_cost_model`, `test_tag_ch2_candidate_contract` |
| B2 | 新论文分层查询策略 | `select_next_query` 正式入口；legacy 默认保持 | L1 风险×敏感性；L2/L3 风险差异改变选择；缺失风险不冒充零；预算/稳定排序 | PASS — `test_tag_ch2_query_selection` |
| B3 | Legacy 与 `PAPER_LAYERED_OURS_V2` 分离 | offline evaluator strategy dispatch/独立输出目录 | Legacy 身份不变；Paper 新 ID；26 Problem 新输出 312 条 | PASS — `test_tag_ch2_offline_evaluator` + D outputs |
| B4 | planner result typed admission | `run_decision_cycle`, typed Oracle response | trusted explicit unreachable→infinity；未认证 NO_VALID_PATH/TIMEOUT/STALE 不排除；query budget consumed | PASS — `test_tag_ch2_decision_cycle`, `test_tag_ch2_offline_evaluator` |
| C1 | sensitivity formula and negative/boundary tests | `compute_edge_sensitivity` | strict flip、tie、no competitor、no finite critical 和 exhaustive reference 对照 | PASS — `test_tag_ch2_competition` |
| C2 | strict certification safety | refinement certificate gate | lower-bound 违反和缺失 premise 均不能 `CERTIFIED` | PASS — `test_tag_ch2_refinement` |
| C3 | endpoint diagnostics | candidate identity and ROS bridge evidence | Algorithm frozen endpoint/path identity 与 endpoint mismatch rejection 已测；Explorer 实际跨仓派发未运行 | PARTIAL — static/synthetic PASS; cross-repo runtime UNVERIFIED |
| D | offline counterfactual metrics | current evaluator + new output directory | 首目标绝对/归一化损失、tau=.01/.05/.1、完整序列损失、退化、queries/admissions/DP/time，按 Problem/Episode/scene 输出 | PASS — 312 records; no ROS/new sample |

## Stage boundary

每一阶段完成后运行对应测试、`git diff --check`、范围核对，提交并推送本分支，记录 parent SHA→commit SHA。任何真实 ROS/Explorer 运行均不在本合同授权内。历史目录和旧策略结果不覆盖。

