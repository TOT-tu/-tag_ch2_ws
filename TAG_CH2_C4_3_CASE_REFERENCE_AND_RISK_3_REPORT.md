# TAG_CH2-C4-3-CASE-REFERENCE-AND-RISK-3

## 状态

`INCOMPLETE`：EP04 M7 的 49 条真实参考查询和 L3 资格已完成；Policy A/B 风险导出及独立 C++ Audit 被前置数值复验阻断，不能标记 COMPLETE。

## 案例与运行身份

- 案例：EP04 / EP04_ATTEMPT_01 / run `43004`，M=7，K=4，49 条合法有向关系。
- Problem ID：`023056a195b6fde5504d4c44e82db764676506de676e19fb70e5870dfd94722f`。
- Manifest SHA-256：`0f7afcdb2c177b656b2bbd8507a949d34c9cc388ec46be84b878dc4843ad6e1b`。
- 运行源码冻结 SHA_run：`65945c59daf72bd4745db6fc6547b68797339f27`。
- Explorer 冻结 revision：`37db975e0ec26cba504a194b0d5dad2a22d6d012`。
- Docker 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`，ID `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。

授权记录为 `EP04_M7_case_authorization.json`，通过正式入口校验了扩展案例类别、Problem/Manifest 身份、M/K、精确 `expected_legal_relations=49` 和 `max_action_submissions=49`。

## 真实参考查询

唯一正式批次证据目录：`/home/robot/TAG_CH2_C4_3_CASE_REFERENCE_AND_RISK_3_20261127_EP04_M7_RUN1`。

- 实际 Action 提交：49/49；Runner 调用：49；唯一关系：49；重复：0；未查询：0。
- 49 条结果均为 `SUCCESS`，每条 Action 终态已确认，H0 恢复状态为 PASS。
- Batch 完成状态：PASS；容器退出码：0；受控环境清理：PASS。
- `relation_summary.csv` 保留完整 49 行关系记录，诊断、逐 Attempt 证据和原始路径均在仓库外原始目录。

证据类型：`REAL_ROS_VERIFIED`。`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`。

## L3 资格

使用当前冻结源码对 49 条关系进行独立路径长度、端点偏差、统一访问代价和下界复验；`qualification_status=REFERENCE_DATA_VALID`，`verification_level=FULL_EVIDENCE_VERIFIED`。L3 证据位于 `ARTIFACTS/EP04_M7/l3/`。

## 风险导出阻断

Policy A/B 尚未授予资格。按既有 C4 入口在 Jazzy 容器内执行风险导出前置复验时，实际返回：

`independent numeric mismatch: path_polyline_length_m`

该错误来自生产风险入口调用的独立 L3 数值复验，尚未查明是证据绑定还是路径派生字段不一致。未修改原始查询证据、未放宽容差、未伪造风险结果；A/B 均标记 `NOT_RUN`，独立 Audit 标记 `BLOCKED`。原始错误摘录见 `EP04_M7/risk_export_blocker.txt`。

## 验收矩阵

| 项目 | 状态 | 证据 |
|---|---|---|
| CR3-T1 扩展授权与精确预算 | PASS | 正式入口预检查、授权记录、49 次批次门禁 |
| CR3-T2 运行身份/只读输入/清理 | PASS | `runtime/`、容器状态、退出码及清理记录 |
| CR3-T3 49 条真实参考查询 | PASS | `diagnostics/c3_full_m2_query_diagnostic.json`、`relation_summary.csv` |
| CR3-T4 L3 资格与代价复验 | PASS | `l3/qualification/`、`reference_dataset/` |
| CR3-T5 Policy A/B 风险及独立 Audit | BLOCKED | `risk_export_blocker.txt` |

## 资格边界与未完成项

- `C4_RISK_READY_A=NOT_RUN`，`C4_RISK_READY_B=NOT_RUN`。
- `DATASET_ADMISSION=NOT_GRANTED`，`FORMAL_THESIS_STATISTICS=NOT_AUTHORIZED`。
- `SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`。
- 下一步仅应针对 `path_polyline_length_m` 独立数值复验阻断进行审查；不得重跑已完成的49条Action批次，不得更换Problem或修改风险公式。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`（本轮新增正式入口、授权记录、修复脚本和测试均已纳入 SHA_run；Docker、ROS、固定部署及原始大证据作为已记录外部依赖保留在仓库外）。

`ACCEPTANCE_EVIDENCE_INTEGRITY: FAIL`（CR3-T5 未完成）。
