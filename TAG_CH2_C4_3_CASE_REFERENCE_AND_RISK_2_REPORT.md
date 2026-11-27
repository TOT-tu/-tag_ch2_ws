# TAG_CH2-C4-3-CASE-REFERENCE-AND-RISK-2 报告

状态：`COMPLETE（正式交付，等待GPT审查）`

本轮在不启动Explorer、不新增C1采集且不重新查询EP03的前提下，完成EP03证据勘误、三个冻结Problem的真实参考计算、L3独立复验及A/B风险验证。

## 结果

| 案例 | M/K | ComputePath提交 | 关系终态 | L3 | 风险A | 风险B |
|---|---:|---:|---|---|---|---|
| EP03（既有结果，未重查） | 2/2 | 4（历史） | 4/4 SUCCESS | `REFERENCE_DATA_VALID` | `C4_RISK_READY_A` | `C4_RISK_READY_B` |
| EP05 | 2/2 | 4 | 4/4 SUCCESS | `REFERENCE_DATA_VALID` | `C4_RISK_READY_A` | `C4_RISK_READY_B` |
| EP06 | 2/2 | 4 | 4/4 SUCCESS | `REFERENCE_DATA_VALID` | `C4_RISK_READY_A` | `C4_RISK_READY_B` |
| EP01 | 5/4 | 25 | 25/25 SUCCESS | `REFERENCE_DATA_VALID` | `C4_RISK_READY_A` | `C4_RISK_READY_B` |

本轮新增真实提交总数为33，未提交NavigateToPose，Explorer启动请求为0。每个案例均使用固定Jazzy镜像、network none、ROS domain 198及冻结Controlled Context；运行时算法源码为`18155c8b1ff7b42140dead503821574c285c5ca5`，冻结Explorer revision为`37db975e0ec26cba504a194b0d5dad2a22d6d012`。原始运行证据保留在仓库外目录，仓库只保存小型派生证据包。

## EP03勘误

独立按`source_node_id,target_node_id`关联C1 `directed_relations.csv`、候选坐标和既有`edge_reference_costs.csv`复算。原报告中的四个启发式数字属于`REPORT_EXTRACTION_ERROR`；C1原始`heuristic_cost`与独立欧氏下界一致，且全部满足 `lower_cost <= reference_cost + 1e-9`。原始Problem、参考矩阵和历史Action证据未修改，EP03新查询数为0。复算明细见 `TAG_CH2_C4_3_CASE_REFERENCE_AND_RISK_2_ARTIFACTS/ep03_reconciliation/`。

## 验收测试

- CR2-T1：三个冻结授权清单及M=5规模预检查通过；错误Manifest和`execution_authorized=false`负例均由正式入口拒绝；未执行模式不启动真实查询。
- CR2-T2：EP03程序化坐标/代价复算与来源摘要检查通过，分类为`REPORT_EXTRACTION_ERROR`。
- CR2-T3：EP05/EP06/EP01分别实际执行4/4/25条生产参考查询，所有Action均取得SUCCESS终态并完成安全清理。
- CR2-T4：三组新数据均通过`qualify_c3_l3.py`及`validate_c3_l3_qualification.py --mode full`，并通过容器内C4-2 A/B导出及独立风险审计验证。

## 资格边界

`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`、`DATASET_ADMISSION=NOT_GRANTED`继续保留；本轮不关闭DE-OPEN-1至DE-OPEN-5，也不宣称原始在线地图严格同源或论文统计结论。

## 证据与Git覆盖

小型证据位于`TAG_CH2_C4_3_CASE_REFERENCE_AND_RISK_2_ARTIFACTS/`，三案例原始证据路径及SHA记录在各自`SHA256SUMS.txt`。正式运行入口、授权JSON、库存修复脚本、容器风险包装器及测试结果均纳入本次Git提交；大型ROS日志、地图、容器和编译产物保留在仓库外。
