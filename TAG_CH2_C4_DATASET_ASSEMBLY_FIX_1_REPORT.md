# TAG_CH2-C4-DATASET-ASSEMBLY-FIX-1 报告

## 状态

`COMPLETE_PENDING_GPT_REVIEW`（工程修复和可执行离线证据已完成；EP04 正确排除，EP01_M5 由已提交归档确定性重生成输入并完成部分风险回归，等待 GPT 审查）。本报告不授予数据集准入、D1/D2 资格或论文统计资格。

本轮授权边界内未启动 ROS、Gazebo 或 Explorer 环境，未提交 ComputePathToPose 或 NavigateToPose，未重新查询历史关系。仅使用固定 Jazzy Docker 镜像执行离线评价器进程。

## FIX-A：EP04 M7 来源复核

EP04 的 CR3 参考查询根目录为：

`/home/robot/TAG_CH2_C4_3_CASE_REFERENCE_AND_RISK_3_20261127_EP04_M7_RUN1`

归档中的参考数据和 L3 文件可做结构复核，但完整来源复验不能通过。使用生产验证器实际执行：

```text
python3 scripts/verification/validate_c3_l3_qualification.py --directory TAG_CH2_C4_3_CASE_REFERENCE_AND_RISK_5_ARTIFACTS/EP04_M7_ARCHIVE/l3 --dataset TAG_CH2_C4_3_CASE_REFERENCE_AND_RISK_5_ARTIFACTS/EP04_M7_ARCHIVE/formal --mode full --evidence-root /home/robot/TAG_CH2_C4_3_CASE_REFERENCE_AND_RISK_3_20261127_EP04_M7_RUN1 --batch-id 037f249c-4016-443e-b780-392198e103a3 --problem /home/robot/TAG_CH2_C4_3_SIMPLIFIED_PILOT_REMAINING_20261126/EP04/attempt_01/attempt/c1_export/problem_023056a195b6fde5504d4c44e82db764676506de676e19fb70e5870dfd94722f --context /home/robot/TAG_CH2_C4_3_CASE_REFERENCE_AND_RISK_3_20261127_EP04_M7_RUN1/run/environment/contexts/reference_context_569ec915584c587724cb2924af5d58d0198b29685c9d83d56ef60c261d56d1c0 --algorithm-repo /home/robot/tag_ch2_ws --probe /home/robot/TAG_CH2_C4_3_CASE_REFERENCE_AND_RISK_2_20261127_EP05_RUN1/formal_evidence/tag_ch2_controlled_query_probe
```

退出码为 `1`，实际错误为：

`UNSAFE_EVIDENCE: missing, symlink, or non-regular file: /home/robot/TAG_CH2_C4_3_CASE_REFERENCE_AND_RISK_3_20261127_EP04_M7_RUN1/container_cleanup_status.txt`

因此 EP04 保留为技术归档，不能恢复为 D1 或 D2 候选。没有补造部署身份、清理文件或风险资格。

## FIX-B：D1 关系与研究变量

生产组装入口 `scripts/dataset/dataset_assembly.py` 现在保留全部合法关系库存，并为关系级记录写入来源身份、attempt/batch、路径长度、端点偏差、统一代价、Costmap 覆盖度、风险特征、A/B 口径和资格字段。技术案例的 `source_verification_status=NOT_VERIFIED`、`d2_candidate=false`，不能仅因 `category=A` 或风险 CSV 有效进入 D1。

V1.1 重新组装结果：

| 项目 | 结果 |
|---|---:|
| fixed problems | 21 |
| reference relations | 175 |
| finite reference | 164 |
| trusted NO_VALID_PATH | 11 |
| trusted NO_VALID_PATH risk rows | 22 |
| D1 core relation-policy records | 24（A/B 各 12） |
| D1 extended relation-policy records | 204（A/B 各 102） |
| risk coverage relations | 549 |

`TAG_CH2_OPEN_ISSUES.md` 中 DE-OPEN-5 保持 `PARTIAL`，`DATASET_ADMISSION=NOT_GRANTED` 不变。

## FIX-C：两层 Manifest 与输入绑定

第一层 `TAG_CH2_DATASET_V1_1/dataset_manifest.json` 在 prepared inputs 生成前冻结，不包含 prepared manifest 或输入文件，SHA-256 为：

`e358df5c79fb7d777ddf158d6822101b5daf601cff10e65c45f7701ee12422b`

第二层 `TAG_CH2_DATASET_V1_1/prepared_input_manifest.json` 绑定第一层实际摘要、每个 validation 文件和 A/B 输入文件，SHA-256 为：

`36f2126682ce6ad3fb45e987aaa4607e7f3d32a1fc367d0dce2dcb7aa93f0620`

生产 `scripts/d_eval/d_eval_run.py` 在运行前校验两层摘要、validation 摘要及 A/B 输入摘要。`test_dataset_assembly_fix.py` 对篡改输入实际调用生产入口并得到 `PREPARED_INPUT_BINDING_INVALID` 拒绝。

## FIX-D：实际回归

测试证据类型为 `SYNTHETIC_TEST` 或 `STATIC_REVIEW`；不代表真实 ROS 验证。

| 验收项 | 实际命令/结果 | 状态 |
|---|---|---|
| FIX-T1 | `validate_c3_l3_qualification.py --mode full ...`，EP04 缺失清理证据，退出 1；技术归档门禁测试 PASS | PASS（正确排除） |
| FIX-T2 | `python3 scripts/dataset/test_dataset_assembly.py --config scripts/dataset/tag_ch2_dataset_v1_sources.json --dataset TAG_CH2_DATASET_V1`；DA-T2/DA-T3/DA-T5 PASS | PASS |
| FIX-T3 | `python3 scripts/dataset/test_dataset_assembly_fix.py --dataset TAG_CH2_DATASET_V1_1 --evaluator /home/robot/TAG_CH2_C4_DATASET_ASSEMBLY_EXTERNAL/frozen_build_00d9207/tag_ch2_offline_strategy_evaluator`；FIX-T1/T2/T3 PASS | PASS |
| EP03 M2 零/低预算 | Jazzy 镜像内 `d_eval_run.py`，`query_budgets=[0,2]`、`dp_budget=1`、A/B，20 runs/口径，summary/validation 均 PASS | PASS |
| EP04 最小策略运行 | 因完整来源证据缺失，未运行；不标记 PASS | NOT_RUN（正确拒绝） |
| EP01 M5 部分风险回归 | 从已提交 EP01_M5 归档的真实问题、参考和 A/B 风险 CSV 通过生产输入格式写入器确定性重生成；A/B 各 9 次，summary/validation PASS，风险输入保持 16/25 VALID，RISK_ONLY 被生产入口排除 | PASS（TECHNICAL_VERIFICATION，非真实 ROS） |
| Python 语法 | `python3 -m py_compile scripts/dataset/*.py scripts/d_eval/*.py` | PASS |

EP03 低预算结构化结果和 EP04 验证器输出位于：

`TAG_CH2_C4_DATASET_ASSEMBLY_FIX_1_ARTIFACTS/`

其中 `ep03_low_budget/` 保存 A/B 的实际 `evaluation_summary.json`、`evaluation_validation.json` 和配置；`ep04/` 保存实际失败输出及退出码。原始大型日志和 Docker 产物仍在仓库外。

EP03 低预算关键结果：A/B 均 `status=PASS`、`technical_evaluation_run_count=20`，包含零查询预算隔离、`dp_budget=1`、查询/DP 预算、无重复查询、结果重解析及生产可复现性检查。

## 冻结与身份

`SHA_da_fix_run`：`bac105dc949d479f849620c7a1a21db5833291eb`

该 SHA 是生成 V1.1 前的算法源码冻结点；V1.1 Dataset ID 为：

`f6954ab7396cd6f787cefc3a607829e3dabd819d40734b5cb8f1f44bdb9d1231`

固定离线评价器 SHA-256：`c26403857b7c3c6aedcc156a5ab571e70d6b821e1784bd02cf83e62640c92422`。

V1 历史目录未修改。新增真实 ROS 环境启动数、ComputePathToPose 提交数、NavigateToPose 提交数均为 `0`。

## 验收映射与边界

本报告与 `TAG_CH2_ACCEPTANCE_INTEGRITY_POLICY_V1` 的映射如下：生产入口为 `dataset_assembly.py`、`d_eval_prepare_input.py`、`d_eval_run.py`；实现位置和实际断言见上述命令及 `TAG_CH2_C4_DATASET_ASSEMBLY_FIX_1_ARTIFACTS/tests/`。所有 PASS 均对应当前源码和本轮实际输出；EP01 M5 明确标记为从归档确定性重生成的技术验证，不冒充原始输入或真实 ROS 运行。

```text
RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS（待本轮显式暂存并提交）
ACCEPTANCE_EVIDENCE_INTEGRITY: PASS
SOURCE_MAP_ASSOCIATION: NOT_VERIFIED
DATASET_ADMISSION: NOT_GRANTED
FORMAL_THESIS_STATISTICS: NOT_AUTHORIZED
```

剩余阻断：EP04 完整历史部署来源仍缺 `container_cleanup_status.txt`；EP01_M5 本轮使用归档确定性重生成输入，生成字节 SHA 与历史 validation 中记录的 SHA 一致，但该输入不等同于可追溯的原始运行文件。本轮停止于离线数据资格和拒绝逻辑，不进入正式 D1/D2 实验。
