# TAG_CH2-C4-DATASET-ASSEMBLY

状态：`COMPLETE_PENDING_GPT_REVIEW`

本轮完成离线数据组装、来源复验、关系级风险诊断、D0技术集成与小型证据归档；没有启动真实ROS环境、Explorer或任何新的Action。

## 冻结与库存

- `SHA_da_run`: `04427b0697e38bad4bf1b53c3befe36e38ebb4e2`
- Dataset ID: `01785b4ac1a8270fbde61332be6d7bc8d17e0955a4f57c8b967deeacc4c260dd`
- Dataset Manifest SHA-256: `7e09c6fdca7800c500969f71d0941e507f62e8a5f17e8509f87801103d4e3a25`
- 8个参考案例、175条关系、164条有限参考、11条可信 `NO_VALID_PATH`、21个固定Problem、549条风险覆盖记录。
- D1核心实际为122条 relation-policy 记录（A/B各61）；扩展为302条（A/B各151）。EP04 M7因历史完整部署身份文件不可访问，保留在技术归档但不纳入D2核心，未伪造完整证据。

## 关键验证

- EP05 M6：36条关系，31 `SUCCESS`、5可信 `NO_VALID_PATH`；A/B各36条，Worker与独立Audit均 `PASS`。
- EP01 M7：49条关系，43 `SUCCESS`、6可信 `NO_VALID_PATH`；A/B各49条，Worker与独立Audit均 `PASS`。
- `scripts/dataset/test_dataset_assembly.py`：关系重放篡改、风险口径篡改、可信失败不进入有限表、核心输入准备及参考/风险篡改拒绝均通过。
- 固定Jazzy Debug构建及既有离线评价器回归：此前已通过；本轮在同一镜像内完成EP03 M2 A/B技术评价，7策略、42次运行分别通过。
- 独立 exact-K 枚举：EP04 M7 为 `840/840`，EP03 M2 为 `2/2`；结果见 `TAG_CH2_C4_DATASET_ASSEMBLY_ARTIFACTS/`。

## 数据边界

`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`
`DATASET_ADMISSION=NOT_GRANTED`
`FORMAL_THESIS_STATISTICS=NOT_AUTHORIZED`
`REAL_NAV2_QUERY_TIME=NOT_MEASURED`

EP01 M5 保留为部分风险诊断；EP05 M6与EP01 M7仅作为关系级诊断，不授予完整L3矩阵。历史549条关系的完整独立Audit、严格在线地图同源和正式统计仍未完成。DE-OPEN-1至DE-OPEN-4 保持 `NEEDS_ONLINE_VALIDATION`，DE-OPEN-5 为 `PARTIAL`，详见 `TAG_CH2_OPEN_ISSUES.md`。

## 验收矩阵与证据

完整机器可读矩阵见 `TAG_CH2_C4_DATASET_ASSEMBLY_ARTIFACTS/acceptance_matrix.json`；源码、二进制、镜像及远程身份见 `source_and_run_identity.json`。本报告中的 `PASS` 仅指相应离线技术验收，不能替代GPT审查或数据准入。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`（正式组装脚本、配置、验证器、测试及小型数据证据纳入本次提交；大型原始ROS证据、地图、日志、Docker及构建产物留在仓库外并记录身份）。

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`（DA-T1至DA-T5有生产入口和实际断言；DA-T6明确保留EP04证据缺口及GPT待审状态）。

本轮新增真实ROS环境启动数：0；新增 `ComputePathToPose`：0；新增 `NavigateToPose`：0。

等待GPT进行源码、数据结构与证据复算；不自动进入正式D1/D2实验或后续阶段。
