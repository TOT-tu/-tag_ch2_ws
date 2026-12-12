# TAG_CH2 Experiment 1：历史 21 个 Problem 资格审查

状态：`HISTORICAL_AUDIT_COMPLETE_FORMAL_ADMISSION_NOT_GRANTED`

审计入口：`scripts/experiment1/audit_historical_problems.py`。机器表：`TAG_CH2_EXPERIMENT1_HISTORICAL_PROBLEM_AUDIT.csv`。脚本只读 V1.1 inventory 和外部 Problem manifest，不启动 ROS/Gazebo，不发送 Action，不查询 Planner。

## 1. 总结

| 项目 | 结果 |
|---|---:|
| 唯一历史 Problem | 21 |
| Episode | 6 |
| M=1/2/5/6/7 | 2/5/5/3/6 |
| 新主范围 M=4..7 | 14 |
| K=8 | 0；历史仅 K=1/2/4 |
| 风险关系 | 549 = 482 VALID + 67 TRUNCATED |
| 风险完整 Problem | 14/21；主范围内 7/14 |
| V1.1 reference inventory | 175；其中 4 条属于不在 21 个 capture rows 中的 `HISTORICAL_UNRESOLVED` |
| 21 个 Problem 关联 reference rows | 171 |
| 21 个 Problem 完整参考状态 | 6；主范围内 3 |
| 同时具备风险完整和参考状态的历史诊断候选 | 5（含 3 个 M=2 诊断）；其中主范围 M=4..7 为 2（EP01-M7、EP05-M6，原始 K=4） |
| 正式论文样本 | 0 |

“完整参考状态”在本报告中要求完整 (M^2) relation state，允许并保留可信 `NO_VALID_PATH`，且关系来源状态通过；它不等于 V1.1 dataset admission。全局 `source_map_association=NOT_VERIFIED`、`dataset_admission=NOT_GRANTED`，故不授予论文统计资格。

## 2. Episode→Problem 清单

下表逐个列出 21 个 Problem；完整路径、capture sequence、C1/source 字段和排除原因见 CSV。`risk a/b` 为 VALID/合法关系数。

| Episode | Problem ID | M/K | Risk | Reference（finite+no-path） | 风险资格 | 敏感性资格 |
|---|---|---:|---:|---:|---|---|
| EP01 | `5f6662bb52393982601746a4a0971c6ba2e132fff00e892fc0518edfc636cd2c` | 1/1 | 1/1 | 0 (0+0) | COMPLETE-DIAGNOSTIC | 不可：无参考矩阵 |
| EP01 | `d270e4a7ab8b75b34b6df384f9ee81f529fc394b6fbcba15834684ef5ca3d0c6` | 5/4 | 16/25 | 25 (25+0) | PARTIAL | 历史诊断：不在 M=4..7 |
| EP01 | `73424c9c765d2b6b791379f40a003f0ebd801f8b90c9b038141feff235867432` | 7/4 | 49/49 | 49 (43+6) | COMPLETE-DIAGNOSTIC | 历史诊断：K≠8 |
| EP02 | `480712aff4fab6eb4d143375fd464f932d26c2274ddcffe2c0b8d9b8141bc75d` | 2/2 | 4/4 | 0 (0+0) | COMPLETE-DIAGNOSTIC | 不可：无参考矩阵 |
| EP02 | `1f907671fdecc403c6a925cd0e424942c2c22d30e09635d452979370116fe332` | 5/4 | 16/25 | 0 (0+0) | PARTIAL | 不可：无参考矩阵 |
| EP02 | `0db9ef2eac6c025763920f6f6641439c0070b169d97dfe80c001ff6dc5d48168` | 7/4 | 49/49 | 0 (0+0) | COMPLETE-DIAGNOSTIC | 不可：无参考矩阵 |
| EP02 | `953adcdeb742154d6fa5ad861cbffa400247560cd2cca26b9778c91b3cbd9f7a` | 2/2 | 4/4 | 0 (0+0) | COMPLETE-DIAGNOSTIC | 不可：无参考矩阵 |
| EP02 | `9f1b556a61a38fb164837f38d36cd98427095de1fe79fb3ac4b780ce1b9402ef` | 6/4 | 25/36 | 0 (0+0) | PARTIAL | 不可：无参考矩阵 |
| EP02 | `cf6492ffe6e068c44c7d85f57048e84aa1546a342a7001d8130b0191f01d9269` | 7/4 | 49/49 | 0 (0+0) | COMPLETE-DIAGNOSTIC | 不可：无参考矩阵 |
| EP03 | `0b7702fcf09a7f4edeb4d9043cc3e0df23f7f231f84fc4e8d604024215cfdaf6` | 2/2 | 4/4 | 4 (4+0) | COMPLETE-DIAGNOSTIC | 历史诊断：M<4 |
| EP03 | `963ca9e3e69e21cdb88f82e84986ed31123b1ed0936905fa4985d090c2e03e09` | 5/4 | 16/25 | 0 (0+0) | PARTIAL | 不可：无参考矩阵 |
| EP03 | `7b66cbee59b39f104d51b062b5be10b21ac967d3fdb9f947abf642d88491a802` | 7/4 | 49/49 | 0 (0+0) | COMPLETE-DIAGNOSTIC | 不可：无参考矩阵 |
| EP04 | `9a6961769720122ad9123f9f9106b9e4aaf93d781e35c0d9b9afca59cdc90665` | 1/1 | 1/1 | 0 (0+0) | COMPLETE-DIAGNOSTIC | 不可：无参考矩阵 |
| EP04 | `ea4cea4f425cf11ddfa02e75d8d1e2fa5b62ce67f288122fab4b13d7f31ceaab` | 6/4 | 25/36 | 0 (0+0) | PARTIAL | 不可：无参考矩阵 |
| EP04 | `023056a195b6fde5504d4c44e82db764676506de676e19fb70e5870dfd94722f` | 7/4 | 49/49 | 49 (0+0) | COMPLETE-DIAGNOSTIC | 不可：source/reference 未验证 |
| EP05 | `c024e065f6c9d8e379854446cae78a682976d1828895457d3b698c006212f366` | 2/2 | 4/4 | 4 (4+0) | COMPLETE-DIAGNOSTIC | 历史诊断：M<4 |
| EP05 | `8213672e0b7b793151e33886c71e32f61221454cb166a1d4815973735141b442` | 5/4 | 16/25 | 0 (0+0) | PARTIAL | 不可：无参考矩阵 |
| EP05 | `5c89279c049f489df323e11f6dfe368da81993a2ba608c37ce936598c38e37ac` | 6/4 | 36/36 | 36 (31+5) | COMPLETE-DIAGNOSTIC | 历史诊断：K≠8 |
| EP06 | `d23bdd3c84aed1f19adc3a404d1516b4122cb8844387430c8a03cb409e1f51c2` | 2/2 | 4/4 | 4 (4+0) | COMPLETE-DIAGNOSTIC | 历史诊断：M<4 |
| EP06 | `2ef3aabc538d29cdf91d24bc581424efccc2d2dde46c8ec624a65f01c82c61c4` | 5/4 | 16/25 | 0 (0+0) | PARTIAL | 不可：无参考矩阵 |
| EP06 | `fb168cdb054d8658231c466bb1c81a8077e8cfd5c4268f36b4c2b0216dcb6cc2` | 7/4 | 49/49 | 0 (0+0) | COMPLETE-DIAGNOSTIC | 不可：无参考矩阵 |

## 3. 资格边界

- `FIXED_PROBLEM_VALID`：21 个 Problem 的 C1 manifest、合法 (M^2) 结构和风险诊断行均可复核；这不等于来源、参考或论文资格通过。
- `RISK_EVALUATION_ELIGIBLE`：当前只能作为风险工程/历史诊断口径使用。完整风险为 14 个，但全局 source-map association 未验证，故不授予正式风险样本资格。
- `SENSITIVITY_EVALUATION_ELIGIBLE`：EP01-M7 与 EP05-M6 可作原始 K=4 条件下的历史方法诊断；M2 案例不在主要 M 范围；其余缺参考矩阵或来源不完整。
- `THESIS_SAMPLE_CANDIDATE`：0。没有任何记录同时满足新协议 M/K、完整参考、风险、来源链和 `DATASET_ADMISSION`。

TRUNCATED 的 67 条关系全部保留为截断，不作为有效零风险；`NO_VALID_PATH` 保留为不可达状态，不填充有限代价。

## 4. Q1–Q8 结论

Q1：21 个 Problem 来自 EP01–EP06，逐项映射见上表；PASS。

Q2：M=4..7 共 14 个（M=5:5、M=6:3、M=7:6）；PASS。

Q3：完整有效风险关系的 Problem 共 14 个；主范围内 7 个；PASS（诊断口径）。

Q4：完整可信 Planner 状态 6 个，主范围内 3 个；PARTIAL（可信状态仍不等于新 K=8 资格）。

Q5：全历史口径 5 个；按新主范围 M=4..7 为 2 个（EP01-M7、EP05-M6），PARTIAL，均为原始 K=4。

Q6：正式论文样本 0 个；PASS（正确拒绝）。

Q7：其余历史记录只能作结构、风险覆盖或失败机制诊断；PASS。

Q8：21 个 Problem ID 无重复误计，且 Episode 层级保留；状态相似度/几何重复尚没有完整可审计比较，故 `PARTIAL`，不能宣称状态多样性充分。

证据：`TAG_CH2_DATASET_V1_1/inventory/capture_inventory.csv`、`TAG_CH2_DATASET_V1_1/inventory/relation_inventory.csv`、`TAG_CH2_DATASET_V1_1/diagnostics/risk_coverage/risk_coverage_relation_details.csv`、`TAG_CH2_DATASET_V1_1/dataset_manifest.json`。
