# TAG_CH2 Experiment 1：参考 Planner 代价工作量与资格

状态：`PARTIAL_FEASIBILITY_ONLY`。本轮没有提交任何新的 `ComputePathToPose`。

## 1. 关系规模

| M | 每 Problem 有向关系 |
|---:|---:|
| 4 | 16 |
| 5 | 25 |
| 6 | 36 |
| 7 | 49 |

18 个目标 Problem 的完整参考规模为 288（全部 M=4）到 882（全部 M=7）条查询。若按平均候选规模计算，实际总量必须从真实冻结 M 清单逐项求和，不能用平均数替代。

每条关系必须绑定 source/target 身份、请求起终点、Reference Context、Planner 配置、原始路径/终态、端点偏差、统一访问代价、地图/Costmap 内容身份和时间/清理证据。反向关系不能合并。

## 2. 现有能力

现有 `scripts/c2`、`scripts/c3` 和 `validate_c3_l3_qualification.py` 已支持受控逐边查询、关系身份、完整性和 L3 资格检查；V1.1 中已有 175 条 reference relation，其中 164 条 finite、11 条可信 `NO_VALID_PATH`。这证明机制可以工作，但只覆盖 8 个分组案例，且仅有 171 条与当前 21 个 capture Problem 直接关联。

它不能证明 18 个 M=4..7、K=8 Problem 的批处理容量、成功率、CPU、存储或完整资格概率。没有新查询，本轮也不能估计真实平均耗时。

## 3. 完整矩阵和不可达处理

参考矩阵必须覆盖每个 Problem 的全部 (M^2) 状态。`NO_VALID_PATH` 保留为可信不可达；查询失败、超时、来源错配、路径端点不合格和缺少清理证据则是缺失/拒绝，不得填充为大有限常数。只有在每条关系均有明确状态、来源和资格时，才可生成完整矩阵标记。

风险评价不得读取未认证的参考结果作为输入；风险评分完成后再以独立 Reference Context 产生参考代价，避免数据泄漏。

## 4. 当前阻断

1. 历史 K 全部为 1/2/4，没有 K=8 对应的参考矩阵。
2. EP04 M7 虽有 49 个结构行，但 source/L3 证据缺失，不能恢复资格。
3. EP05 M6、EP01 M7 的完整状态包含可信不可达，但部分 finite relation 不可用于 D1 core；必须在敏感性协议中保留状态语义。
4. 当前 V1.1 全局 `source_map_association=NOT_VERIFIED`、`dataset_admission=NOT_GRANTED`。
5. C2/C3 并行/批量资源、实际耗时、18 Problem 的完整成功率均未测量。

因此 Q14 的计划规模可计算，Q15 只能回答“工具链结构上支持逐边获取，规模级实证未验证”，Q16 的主要风险是来源/地图不一致、部分矩阵缺失、不可达误编码、查询失败/超时、清理证据缺失和 K 配置不匹配。

证据：`TAG_CH2_DATASET_V1_1/inventory/relation_inventory.csv`、`TAG_CH2_DATASET_V1_1/qualification/relation_eligibility_report.json`、`scripts/c2/`、`scripts/c3/`、`TAG_CH2_C4_DATASET_ASSEMBLY_FIX_1_REPORT.md`。
