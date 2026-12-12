# TAG_CH2 Experiment 1：采集就绪矩阵与 Q1–Q20 回答

最终状态：`EXPERIMENT1_DESIGN_FROZEN_WITH_ENGINEERING_BLOCKERS`

本轮为离线审计；计数保持：`Gazebo Starts=0`、`Explorer Starts=0`、`NavigateToPose=0`、`ComputePathToPose=0`、`New Formal Episodes=0`、`New Formal Problems=0`。

## 1. 就绪矩阵

| 验收项 | 状态 | 证据/原因 |
|---|---|---|
| 21 个 Problem 完整清单 | PASS | `TAG_CH2_EXPERIMENT1_HISTORICAL_PROBLEM_AUDIT.csv` |
| Problem ID、Episode 层级、M² | PASS | 审计脚本及离线测试 |
| 风险 VALID/TRUNCATED 区分 | PASS | V1.1 risk coverage；482/67 |
| Planner reference 与 Problem 匹配 | PARTIAL | 仅 171 条关联行，8 个案例分组，完整资格不足 |
| 新主范围 M=4..7 历史覆盖 | PARTIAL | 14 个，但风险/参考/来源不同时完整 |
| 历史 K=8 覆盖 | FAIL | 0 个，历史 K 仅 1/2/4 |
| 每 Episode 最多 3 个新选择 | PARTIAL | C1 可导出最多 3 个，但旧选择协议每 Episode 1 个 |
| Bookstore 90 秒取得 3 个目标 Problem | NOT_VERIFIED | 无完整事件时间线和 M=4..7 分布证据 |
| Corridor M=4..7 分布 | NOT_VERIFIED | `CORRIDOR_CANDIDATE_DISTRIBUTION_NOT_VERIFIED` |
| 5/10/15 秒间隔选择 | NOT_VERIFIED | `SAMPLING_INTERVAL_NOT_YET_JUSTIFIED` |
| 参考批量规模/耗时 | NOT_VERIFIED | 本轮禁止新查询，未测量 |
| 风险/敏感性协议 | PARTIAL | 定义完成，阈值/权重需预注册冻结 |
| 论文正式样本资格 | FAIL（正确拒绝） | dataset admission NOT_GRANTED |
| 下一阶段真实采集授权 | FAIL（当前不允许） | 最小工程阻断尚未关闭 |

## 2. Q1–Q20

| 问题 | 状态 | 回答 |
|---|---|---|
| Q1 Episode 来源 | PASS | 21 个 Problem 分布于 EP01–EP06，逐 ID 见历史资格报告/CSV |
| Q2 M=4..7 数量 | PASS | 14 个：M5=5、M6=3、M7=6 |
| Q3 完整有效风险关系 | PASS | 14 个 Problem、482/549 relation VALID；主范围完整 7 个 |
| Q4 完整可信 Planner 状态 | PARTIAL | 6 个全矩阵状态（主范围 3 个），但不满足新 K=8/正式数据集条件 |
| Q5 同时评价风险和敏感性 | PARTIAL | 全历史 5 个；新主范围 M=4..7 为 2 个（EP01-M7、EP05-M6），原 K=4 |
| Q6 正式论文样本 | FAIL | 0；V1.1 `DATASET_ADMISSION=NOT_GRANTED` |
| Q7 仅历史诊断 | PASS | M=1/2、K=4、风险部分有效、缺参考或来源不完整的记录均保留诊断边界 |
| Q8 重复/相似 | PARTIAL | ID 无重复且 Episode 聚类保留；几何/状态高度相似度未完成可审计计算 |
| Q9 C1 是否支持每 Episode 3 个 | PARTIAL | runner/export 上限为 3；旧选择器仍 `one_case_per_episode=True` |
| Q10 C1 是否支持 M4..7/K8 | PARTIAL | M² 结构和历史 M5/6/7 已有；K8 的冻结配置/运行证据没有 |
| Q11 90 秒 3 个目标 Problem | NOT_VERIFIED | 历史事件时间线不足，不能以旧窗口上限当成功率证据 |
| Q12 Corridor 是否能产 M4..7 | NOT_VERIFIED | 只有场景文件和通用入口，无 Candidate Batch 分布证据 |
| Q13 是否需第二起点 | NOT_VERIFIED | 先补固定起点多样性审计；当前不批准增加 |
| Q14 完整参考关系数 | PASS | 288–882；逐 Problem 为 16/25/36/49 |
| Q15 C2/C3 是否支持 | PARTIAL | 结构上支持逐边和 L3 检查；18 Problem 规模成功率/容量未验证 |
| Q16 参考矩阵缺陷 | PASS | 来源/地图错配、K不匹配、缺边、超时、不可达误编码、清理证据缺失等已列明 |
| Q17 指标是否完整定义 | PARTIAL | 风险/敏感性/统计/图表已定义，预注册数值参数仍待冻结 |
| Q18 避免相关性/结果选择 | PASS | Scene→Episode→Problem→Relation 层级，事前顺序/间隔/最多3个且不读结果 |
| Q19 是否可开始短时采集 | FAIL（当前不允许） | 选择器、K8、时间线和 Corridor 分布阻断未关闭 |
| Q20 最小阻断 | PASS | 新增独立多 Problem 选择入口；离线验证 M/K=8；补事件/重复审计；补 Corridor 分布证据 |

## 3. 最小下一步（不在本轮执行）

1. 在不启动 ROS 的条件下实现并测试 Experiment 1 独立选择/冻结入口，证明最多 3 个、顺序、Candidate Batch 和未命中原因。
2. 用固定配置离线证明 M=4..7、K=8 的 C1/export/manifest 语义，不修改风险、DP、Currency 或导航参数。
3. 从历史外部原始事件补齐 capture timestamp、状态差异和重复度，才可决定 5/10/15 秒间隔。
4. 对 Corridor 只做文件/配置/资格预检；没有 Candidate 分布证据前不得声称可采集。
5. 这些阻断关闭后，再提交独立真实短时采集合同；本报告不自动启动。

## 4. 交付自审

| requirement_id | production/analysis entrypoint | 实际断言 | evidence_scope | 状态 |
|---|---|---|---|---|
| AUDIT-21-PROBLEMS | `scripts/experiment1/audit_historical_problems.py` | 21 唯一 Problem、6 Episode、无 ID 重复 | `SYNTHETIC_TEST` + `STATIC_REVIEW` | PASS |
| AUDIT-M2 | 同上 | 每行 `legal_relation_count=M²`，风险 482/67，reference 逐 Problem 绑定 | `SYNTHETIC_TEST` + `STATIC_REVIEW` | PASS |
| AUDIT-QUALIFICATION | 同上 + V1.1 manifest | `NO_VALID_PATH`、TRUNCATED、source 未验证和 dataset admission 未被升级 | `STATIC_REVIEW` | PASS |
| DESIGN-CAPTURE-READINESS | 五份设计/可行性协议 | 历史事件、C1 选择器和 Corridor 证据不足保留为 PARTIAL/NOT_VERIFIED | `STATIC_REVIEW` | PASS |
| FORMAL-SAMPLE-ADMISSION | V1.1 manifest + 本报告 | 不把历史诊断提升为论文正式样本 | `STATIC_REVIEW` | PASS（正确拒绝） |

实际测试：

```text
python3 scripts/experiment1/audit_historical_problems.py
PYTHONPATH=scripts/experiment1 python3 -m unittest -v scripts/experiment1/test_audit_historical_problems.py
python3 -m py_compile scripts/experiment1/audit_historical_problems.py scripts/experiment1/test_audit_historical_problems.py
git diff --check
```

结果：审计输出 PASS，3 个 unittest PASS，Python 编译 PASS，差异空白检查 PASS。测试为离线 `SYNTHETIC_TEST`/`STATIC_REVIEW`，不是真实 ROS 证据。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：本轮新增脚本、测试、CSV 和报告均纳入本次提交；历史 Problem、地图、Docker/ROS 和大型原始日志继续保留在仓库外，并由 CSV/manifest 记录路径和 SHA。未新增仓库外自编写正式依赖。

`ACCEPTANCE_EVIDENCE_INTEGRITY: FAIL`：当前强制研究设计的工程就绪项仍为 PARTIAL/NOT_VERIFIED/FAIL（旧选择器、K=8、采样时间线、Corridor 分布、参考规模实证），因此本任务交付状态为 `INCOMPLETE`，不能标记 COMPLETE，也不自动进入真实采集。

`SKILL_SOURCE_PATH=/home/robot/.agents/skills/tag-ch2-delivery/SKILL.md`；本轮使用的 Skill 内容已读取，真实运行计数和外部原始证据边界按该 Skill 与当前任务合同执行。

证据索引：`TAG_CH2_EXPERIMENT1_FROZEN_SAMPLE_DESIGN_V1.md`、`TAG_CH2_EXPERIMENT1_HISTORICAL_21_PROBLEM_QUALIFICATION.md`、`TAG_CH2_EXPERIMENT1_NEW_CAPTURE_FEASIBILITY_REPORT.md`、`TAG_CH2_EXPERIMENT1_REFERENCE_COST_WORKLOAD.md`、`TAG_CH2_EXPERIMENT1_RISK_SENSITIVITY_EVALUATION_PROTOCOL.md`、`TAG_CH2_EXPERIMENT1_HISTORICAL_PROBLEM_AUDIT.csv`。
