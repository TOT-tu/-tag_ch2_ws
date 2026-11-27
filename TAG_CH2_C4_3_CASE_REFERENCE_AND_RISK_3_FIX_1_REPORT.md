# TAG_CH2-C4-3-CASE-REFERENCE-AND-RISK-3-FIX-1

状态：`COMPLETE（离线修复与资格复验完成；等待 GPT 审查）`

本轮严格未启动 Docker/ROS benchmark、Explorer 或 Nav2，不重新提交任何
`ComputePathToPose`。EP04 M7 的 49 条原始 Attempt、路径点、Batch Ledger 和历史
资格证据均未修改。

## 1. 根因诊断与修复

上一轮阻断发生在完整 L3 复验的 `path_polyline_length_m` binary64 身份比较。
本轮对同一 EP04 M7 原始证据执行了 49 条逐关系诊断，记录了关系编号、Attempt、路径
身份、点数、发布长度、内置 `sum`、显式顺序累加、ULP 和绝对误差，结果见
`TAG_CH2_C4_3_CASE_REFERENCE_AND_RISK_3_FIX_1_ARTIFACTS/EP04_M7/numeric_diagnostic.json`。

诊断确认受影响字段是路径折线长度的跨运行时派生值；但在当前宿主 Python 3.10.12
与 Jazzy 容器 Python 3.12.3 上，针对保留的原始 49 条路径，内置 `sum` 与显式顺序
累加均为 49/49 二进制一致、最大绝对差 0、最大 ULP 0。因此“Python 版本差异”是
已排除的优先假设，而历史一次失败的更细触发条件无法从原始运行日志唯一重放，记录为
`ROOT_CAUSE_NOT_DETERMINED`，没有编造单一原因。

共享生产实现 `scripts/c3/reference_data.py` 已改为明确的左到右 binary64 累加；数学
定义、端点修正和统一访问代价未改变。该修复进入正式 L3 与 C4 风险调用链，而非仅在
C4 入口打补丁。

验证器现在区分：

- `execution_source_sha = 65945c59daf72bd4745db6fc6547b68797339f27`（真实查询时的不可变身份）；
- `verification_source_sha = 3275fb31cf87eb2156474f7a06c0cedc6ecaeb96`（本轮冻结验证器）。

因此没有伪造或重写历史 proof 的执行身份。

## 2. 实际结果

| 检查 | 实际结果 |
|---|---|
| EP04 M7 完整 L3 | `REFERENCE_DATA_VALID` / `FULL_EVIDENCE_VERIFIED` / PASS，49/49 |
| Policy A Worker | PASS，49 行 |
| Policy B Worker | PASS，49 行 |
| 独立 C++ Reference Audit | PASS |
| 风险资格 | `C4_RISK_READY_A`、`C4_RISK_READY_B` |
| 新真实 Action | 0 |
| 原始输入变更 | false |
| SOURCE_MAP_ASSOCIATION | `NOT_VERIFIED` |
| DATASET_ADMISSION | `NOT_GRANTED` |
| FORMAL_THESIS_STATISTICS | `NOT_AUTHORIZED` |

历史兼容性回归也在已验证 Jazzy 容器中完成：EP05 M2（4/4）和 EP01 M5（25/25）
的已有正式 L3 包均通过当前验证器的 `--mode full`，没有重新查询。

## 3. 工程修复

- `run_c4_3_single_case_reference.sh`：由经过 Problem/manifest 身份验证的 `M²`
  写出并读取授权 Action 预算，不再硬编码 49；EP05=4、EP01 M5=25 的实际 preflight
  通过。
- `run_c4_risk_tools_in_container.sh`：要求并核对固定 Jazzy 镜像 digest，使用只读根
  文件系统、无网络、只读输入和独立可写输出；错误镜像返回 `RISK_IMAGE_ID_MISMATCH`，
  输出覆盖输入返回 `RISK_OUTPUT_OVERLAPS_PROTECTED_INPUT`。
- `c3_c3_full_m2_action.py`：强制证据导出异常将最终状态置为 `FAIL` 并传播非零失败，
  同时保留已取得的执行证据。

## 4. 实际命令与证据

- `python3 scripts/verification/validate_c3_l3_qualification.py --mode full ...`（EP04）：PASS。
- Jazzy 容器同一命令（EP05 M2、EP01 M5）：均 PASS。
- Jazzy 容器 `c4_2_export_risk_features.py`：PASS。
- Jazzy 容器 `c4_2_validate_risk_export.py`：PASS，独立 Audit 与 A/B qualification 均生成。
- 两个 shell 脚本 `bash -n`、修改 Python `py_compile`：PASS。
- 动态预算 preflight：EP05=4、EP01 M5=25；不执行 Action。
- 容器身份/输出保护反例：两项均按预期非零拒绝。

小型派生证据、风险 CSV/manifest、独立 Audit、qualification、L3 元数据和逐关系数值
诊断位于：
`TAG_CH2_C4_3_CASE_REFERENCE_AND_RISK_3_FIX_1_ARTIFACTS/EP04_M7/`。

## 5. Git 与边界

源码冻结提交（`SHA_fix_run`）：`3275fb31cf87eb2156474f7a06c0cedc6ecaeb96`。
本报告及小型派生证据构成后续 `SHA_fix_evidence` 提交；不提交构建目录、原始 ROS
日志或原始 49 条查询证据。Explorer 仓库未修改。

本轮结果只证明指定 EP04 M7 Controlled Context 的离线风险输入资格；不授予严格地图
同源、数据集准入或论文统计资格。
