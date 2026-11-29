# TAG_CH2-E2-B-PILOT-EXPERIMENTS

状态：`PARTIAL_PENDING_GPT_REVIEW`

本轮完成了实验入口的最小接入、D1描述性分析、D2离线七策略评价和Bookstore资源/中等规模问题规划。三个正式Bookstore Episode尚未启动，因此本报告不宣称E2-B全部完成，也不授予任何数据集或论文统计资格。

## B0 入口接入

- `scripts/e2/run_e2_experiment.sh` 现在将三算法配置传入E1生产入口；Original使用独立 `original_mrtsp_explorer.yaml` 且不启动TAG_CH2节点，另外两组使用 `tag_ch2_online_explorer.yaml`。
- E1实验模式使用150次决策、450次Planner提交和100次导航提交上限，并将时间终止原因写为 `TIME_LIMIT_REACHED`。
- 新增ROS侧 `scripts/e2/collect_episode_metrics.py`，只记录实际收到的 `/clock`、`/map`、`/odom`；缺失值写为 `NOT_MEASURED`，覆盖率因共同参考尚未验证而不计算。
- 生产入口和脚本静态/单元测试通过；本轮没有发送Explorer Start或Nav2 Action。

## B1 离线预实验

D1 使用 `TAG_CH2_DATASET_V1_1/d1/finite_relations_core.csv` 与 `finite_relations_extended.csv`，仅纳入 `d1_eligibility=PASS` 且 `final_status=SUCCESS` 的实际记录。Core为24条有向关系、3个Episode、3个Problem；Extended为204条有向关系、4个Episode、6个Problem。输出标记为 `PILOT_DESCRIPTIVE_ANALYSIS`，`FORMAL_THESIS_STATISTICS=NOT_AUTHORIZED`。固定风险区间中的空组被原样保留；相关性不作显著性推断。

D2 使用生产 `tag_ch2_offline_strategy_evaluator` 和 `scripts/d_eval/d_eval_run.py`。EP05_M2及EP06_M2各实际执行42次技术运行，覆盖HEURISTIC_DP、RANDOM、RISK_ONLY、SENSITIVITY_ONLY、ONE_STAGE_ADAPTIVE、TWO_STAGE_OURS、FULL_QUERY_REFERENCE及A/B输入口径。两案例的 `evaluation_summary.status=PASS`，预算/重复查询/零预算隔离/可复现性检查通过；`dataset_admission=NOT_GRANTED`，真实ROS计数均为0。EP03_M2既有42次结果未在本轮重新执行，当前仓库只保留本轮EP05/EP06小型汇总。

## B2 资源与补充计划

发现Bookstore world文件和历史固定地图文件，但未证明固定自由区域与SLAM坐标同源对齐，因此 `COVERAGE_REFERENCE=NOT_VERIFIED`，不得用覆盖率提前终止。中等规模库存筛出EP01_M5、EP05_M6、EP01_M7三个来源可复核候选和EP04_M7一个未验证来源候选；参考数量/不可达数量在未补做参考查询前均保留 `NOT_VERIFIED`。

## B3/B4 未完成项

本轮对第一个 Original Episode 进行了正式入口尝试，但在部署身份门禁处阻断：新构建的 `tag_ch2_online_decision_node` 未包含要求的完整算法 revision，`runtime_guards.py` 报告 `embedded revision mismatch`。因此未启动 Benchmark/Explorer，未发送 Explorer Start、ComputePathToPose 或 NavigateToPose；该尝试不计为正式 Episode。Heuristic 与 Ours 未发送正式启动。三组独立Episode、运行时参数回读、原始时间序列和在线结果图表仍为 `NOT_RUN`。不放宽身份门禁、不自动重试，最终状态保持 `PARTIAL_PENDING_GPT_REVIEW`。

本轮运行计数：`FORMAL_CONTAINER_START_ATTEMPT_COUNT=1`，`BENCHMARK_START_COUNT=0`，`EXPLORER_START_REQUEST_COUNT=0`，`FORMAL_EXPLORATION_EPISODE_COUNT=0`，`REFERENCE_QUERY_SUBMISSION_COUNT=0`。当前明确阻断为“生产二进制缺少可核验的完整算法 revision；需要后续专门修复部署身份嵌入/清单流程后才能继续”，不是算法结果失败。

## 证据

小型证据位于 `TAG_CH2_E2_B_PILOT_ARTIFACTS/`。完整D2原始输出保留在仓库外临时目录 `/tmp/e2_d2_runs2/out2/`，不作为长期证据；正式交付前需将需要审查的原始结果复制到独立外部证据目录并记录SHA-256。D1图表和表格在 `d1/`，D2表格在 `d2/`。

## 测试矩阵

| 项目 | 结果 |
|---|---|
| D1分析脚本 | PASS，实际读取并生成CSV/JSON/PNG/SVG |
| D2 EP05_M2 | PASS，42次生产评价运行 |
| D2 EP06_M2 | PASS，42次生产评价运行 |
| B0 Python/Shell回归 | PASS |
| B3 ORIGINAL_MRTSP | NOT_RUN |
| B3 HEURISTIC_DP_ONLINE | NOT_RUN |
| B3 TWO_STAGE_OURS_ONLINE | NOT_RUN |
| B4在线汇总 | NOT_RUN |

未执行项目没有被报告为PASS。真实ROS/Nav2状态：`NOT_VERIFIED`。
