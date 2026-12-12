# TAG_CH2 Experiment 1：固定 Problem 样本设计 V1

状态：`EXPERIMENT1_DESIGN_FROZEN_WITH_ENGINEERING_BLOCKERS`

本文件冻结研究单位、主要范围、事前选择规则和评价层级；它不把历史数据升级为正式样本，也不授权真实采集。

## 1. 研究问题

实验一只评价 Ours 的两个方法学对象：

1. 风险评分 (R_{ij}) 是否能识别启发式访问代价相对独立 Planner 参考代价的显著偏差；
2. 敏感性 (S_{ij}) 与临界扰动 (delta^*_{ij}) 是否能识别会影响 DP 首目标的关键有向关系。

启发式代价和参考代价必须独立产生。历史 risk 诊断关系与 reference 关系不得仅按数量合并。

## 2. 固定实验设计

| 项目 | 冻结定义 |
|---|---|
| 场景 | Bookstore、Corridor；本轮只做离线可行性审查 |
| 算法 | `TWO_STAGE_OURS_ONLINE`，仅用于生成冻结决策状态 |
| 目标采集 | 6 个短时 Episode：Bookstore 3、Corridor 3 |
| 目标 Problem | 18 个；每 Episode 最多 3 个，不足不补跑凑数 |
| 主要候选范围 | (4\le M\le7) |
| 规划视距 | (K=8)，(K_{eff}=\min(8,M)) |
| 合法关系 | 保留有向关系，数量 (M^2)，不合并反向边 |
| 起点 | 每场景暂定一个固定起点；第二起点不在本轮自动增加 |
| 统计层级 | Scene → Episode → Problem → Directed Relation |
| 真实运行 | 本轮 0 次，另由后续合同授权 |

每个 Problem 必须绑定位姿、OccupancyGrid、Raw Costmap、候选身份/顺序、启发式工作矩阵、信息增益、M/K、源码/部署身份及内容哈希。`NO_VALID_PATH` 是有语义的状态，不能替换为任意大有限代价。

## 3. 事前选择规则

在任何参考查询、风险结果、DP 首目标或翻转结果可见之前冻结并执行：

1. 按真实冻结事件的 capture sequence/事件时间排序；
2. 严格 C1 结构和内容复核通过；
3. `M=4..7`、`K=8` 配置身份匹配；
4. Candidate Batch、Episode、Problem ID 身份一致且 Problem ID 未重复；
5. 相对上一入选 Problem 必须是新的真实决策机会；
6. 每 Episode 最多 3 个入选 Problem；
7. 统一最小时间间隔；
8. 保留命中与未命中原因，不因结果删除记录。

当前间隔结论为 `SAMPLING_INTERVAL_NOT_YET_JUSTIFIED`。现有历史 C1 索引没有可审计的完整事件时间序列，不能在 5/10/15 秒中选择一个具有证据支持的最终值。下一阶段若要采集，必须先补齐时间线审计，再单独冻结一个间隔；不得用翻转率或风险 AUC 调节间隔。

## 4. 数据处理和统计

风险目标定义为

\[
\Delta_{ij}=C^{ref}_{ij}-C^{heur}_{ij},\qquad
Y_{ij}=\mathbb{I}(|\Delta_{ij}|>\varepsilon).
\]

\(\varepsilon\)、风险参数、敏感性阈值和 Tie-breaking 必须在看到最终评价结果前冻结。关系级散点只用于展示；主要汇总在 Problem 级，Episode 作为聚类层。6 个 Episode 不支持无条件使用普通独立样本置信区间，应按场景分别报告并明确小样本限制。

同一 Episode 的多个 Problem 不重新解释为多个 Episode；同一 Problem 的 (M^2) Relations 不作为 (M^2) 个独立实验。

## 5. 设计状态

研究设计和统计单位已冻结，但采集机制和参考计算仍有工程阻断：历史没有 K=8 样本，Corridor 候选分布未验证，历史 C1 选择器仍是每 Episode 只选一个，且当前事件材料不足以证明 90 秒内能稳定取得 3 个 M=4..7 Problem。因此本设计不是状态 A，也不授权下一阶段自动启动。

证据：`TAG_CH2_DATASET_V1_1/inventory/capture_inventory.csv`、`TAG_CH2_C4_3_B_REPORT.md`、`TAG_CH2_C4_3_C1_CLOSEOUT_1_REPORT.md`、`TAG_CH2_EXPERIMENT1_HISTORICAL_PROBLEM_AUDIT.csv`。
