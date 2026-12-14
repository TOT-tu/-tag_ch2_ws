# TAG_CH2 Paper Alignment V1 — Test Matrix and Change Plan

状态：Stage A 建立；后续项按阶段提交。`PASS` 只表示对应行为已经实际执行并断言，不由源码存在、编译或文件摘要替代。

| Stage | 强制内容 | 生产入口/实现位置 | 测试输入与断言 | 当前状态 |
|---|---|---|---|---|
| A | 论文、代码、参数、历史数据追溯 | docx + `cost_model.cpp`, `query_selection.cpp`, candidate contract, risk CSV | 公式/行号核对；26 Problem/910 relation/2080 records 不改 | PASS |
| B1 | 统一 cost profile identity/validation；历史 profile 不变 | `UnifiedCostConfig` 生产入口、offline strategy config | gamma/range/alpha 组合；alpha=0 与 frontier size 独立；alpha>0 单调；profile/cache identity 不混用 | NOT_RUN |
| B2 | 新论文分层查询策略 | `select_next_query` 正式入口；legacy overload 保持默认 | L1 风险×敏感性；L2/L3 风险差异必须改变选择；缺失风险不得变成有效零；预算/稳定排序 | NOT_RUN |
| B3 | Legacy 与 `PAPER_LAYERED_OURS_V2` 分离 | offline evaluator strategy dispatch/output directory | legacy historical 800/2080 exact regression；new strategy has new identity and separate output | NOT_RUN |
| B4 | planner result typed admission | `run_decision_cycle`, `admit_cost`, offline oracle | trusted explicit unreachable→infinity；timeout/service/STALE preserve lower; wrong candidate/action/path/cleanup reject; query budget consumed | NOT_RUN |
| C1 | sensitivity formula and negative tests | `compute_edge_sensitivity` | strict flip, tie, no competitor, no finite critical, negative/nonfinite rejection | NOT_RUN |
| C2 | strict certification safety | final decision/certificate gate | missing source, stale matrix, unverified lower bound cannot yield strict certificate; output quality flag separate | NOT_RUN |
| C3 | endpoint diagnostics | candidate identity and ROS bridge evidence | requested start/goal, planner request and Explorer dispatch identity trace; no cross-repo evidence means UNVERIFIED | NOT_RUN |
| D | offline counterfactual metrics | existing Experiment 1/2 evaluator + new output directory | bias, rho, flip rate, first-target absolute/normalized loss, tau=.01/.05/.1, full sequence, queries/admissions/DP/time grouped by Problem/Episode/scene | NOT_RUN |

## Stage boundary

每一阶段完成后运行对应测试、`git diff --check`、范围核对，提交并推送本分支，记录 parent SHA→commit SHA。任何真实 ROS/Explorer 运行均不在本合同授权内。历史目录和旧策略结果不覆盖。

