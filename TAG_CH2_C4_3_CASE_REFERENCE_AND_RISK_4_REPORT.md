# TAG_CH2-C4-3-CASE-REFERENCE-AND-RISK-4

状态：`INCOMPLETE（真实查询完成，但 L3 与风险资格被真实不可达关系阻断）`

本轮仅使用 EP05 M6 指定 Problem；未启动 Explorer、Benchmark/Gazebo 或
`NavigateToPose`。受控参考容器启动一次，正式 `ComputePathToPose` 最多授权36次，实际
执行36次，未重试、未重复提交、未更换Problem。

## 1. 案例与运行身份

| 项目 | 实际值 |
|---|---|
| Problem ID | `5c89279c049f489df323e11f6dfe368da81993a2ba608c37ce936598c38e37ac` |
| Manifest SHA-256 | `9b43e066d97b1b7c3e06c8d799a0de9eafc334d87cb1fe7ee5d777b663825f51` |
| M / K | 6 / 4 |
| 合法关系数 | 36 |
| 原始采集 | EP05 / run 43005 / capture batch 3 / sequence 3 |
| Explorer revision | `37db975e0ec26cba504a194b0d5dad2a22d6d012` |
| Docker image | `autonomous-exploration-benchmark:jazzy-harmonic` |
| Image ID | `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59` |
| 运行源码 SHA | `105051b888bf509fb69ecbd10dcc35ff44399fd8` |

Problem、采集事件、M/K、来源 revision、关系集合及36次预算均由实际文件核验；授权
登记位于仓库外 `/home/robot/TAG_CH2_REFERENCE_AUTHORIZATION_REGISTRY.json`，与输出
目录无关。

## 2. 实际查询结果

| 指标 | 结果 |
|---|---:|
| Runner 调用 | 36 |
| 已确认 Action 提交 | 36 |
| `SUCCESS` | 31 |
| 可信 `NO_VALID_PATH` | 5 |
| 其他失败 | 0 |
| `NOT_RUN` | 0 |
| 重复提交 | 0 |
| H0 恢复失败 | 0 |
| 查询耗时 | 115.07995375600149 s |
| 受控环境内清理 | PASS |
| 外层 Docker 清理 | 首次 wrapper 因 Docker `inspect` 空数组语义被误判为 UNKNOWN；随后确认 `docker ps -a` 无目标容器，并以提交 `5da2fd9` 修正该判定 |

5条 `NO_VALID_PATH` 均具有真实 Action 终态、`L2_BASELINE_VERIFIED`、H0 恢复 PASS、
且 map source 与 planner 在查询前后仍存活。它们不是被改写为 SUCCESS，也没有被删除或
重跑。完整逐关系诊断和 relation CSV 见
`TAG_CH2_C4_3_CASE_REFERENCE_AND_RISK_4_ARTIFACTS/EP05_M6/raw_summary/`；原始运行根
目录为 `/home/robot/TAG_CH2_C4_3_CASE_REFERENCE_AND_RISK_4_20261128_EP05_M6_RUN1`。

## 3. L3 与风险资格

生产正式数据构建实际拒绝了 `REFERENCE_COSTS_INCOMPLETE`，因为5条关系没有有限参考
代价。依据当前合同：

- `relation_accounting_complete`：已登记36/36；
- `query_coverage_complete`：已执行36/36；
- `all_reference_costs_valid`：FAIL（31/36）；
- `REFERENCE_DATA_VALID`：未授予；
- `FULL_EVIDENCE_VERIFIED`：未授予；
- Policy A/B Worker、独立 C++ Audit 与风险资格：`NOT_RUN_L3_BLOCKED`。

没有生成伪造的完整 Reference Dataset、L3 Qualification、风险 CSV 或 READY 证书。
该结果是研究数据结果，不是工程执行失败。

## 4. CR4 验收追溯

| requirement_id | production_entrypoint | test/command | actual_observation | status | evidence |
|---|---|---|---|---|---|
| CR4-T1 | `run_c4_3_single_case_reference.sh` | M6 preflight | Problem/Manifest、M/K、36预算及身份 PASS | PASS | `authorization.json`, `pre_query_case_authorization.json` |
| CR4-T2 | authorization ledger、Coordinator、risk wrapper | `test_c4_3_case_reference_fix.py` | 跨目录重复登记拒绝；期限门禁在下一 Runner 前停止；无 Action | PASS | 测试输出、提交 `105051b` |
| CR4-T3 | C3 real runner + Coordinator | CR4正式入口 `--execute` | 36提交，31 SUCCESS、5 NO_VALID_PATH，0重复、0 NOT_RUN | PASS（结果不完整但证据真实） | `run_result.json`, `c3_full_m2_query_diagnostic.json` |
| CR4-T4 | formal candidate/L3 validator | `build_c3_formal_candidate.py` | 被5条无有限代价关系正确阻断 | INCOMPLETE | `REFERENCE_COSTS_INCOMPLETE` |
| CR4-T5 | C4-2 Worker/Audit | L3前置门禁 | 未执行，避免对无完整参考矩阵授予READY | NOT_RUN（前置阻断） | 本报告 |
| CR4-T6 | evidence archive + Git | 状态/依赖覆盖检查 | EP05失败样本已归档；EP04 M7稳定归档已保留；本轮尚缺最终资格包 | INCOMPLETE | artifact summary |

## 5. EP04 M7 归档

CR3-FIX-1 的 EP04 M7 合格派生数据已复制至仓库外稳定目录：
`/home/robot/TAG_CH2_C4_3_CASE_REFERENCE_AND_RISK_4_ARCHIVE_EP04_M7/`，包含完整
Reference Dataset、L3 包、A/B风险导出与独立 Audit，SHA-256 清单在该目录
`SHA256SUMS`。原始 EP04 M7 证据未修改。

## 6. 边界与剩余问题

本轮没有达到阶段 COMPLETE，不能进入其他 M6/M7、数据集组装、D1 或 D2。保留真实
失败关系及其证据，后续是否另行选择案例或获得新的研究授权由 GPT/用户决定；本授权不
允许对同一EP05 M6重跑。

持续保持：

`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`
`DATASET_ADMISSION=NOT_GRANTED`
`FORMAL_THESIS_STATISTICS=NOT_AUTHORIZED`

`RUNTIME_DEPENDENCY_GIT_COVERAGE=PASS`（运行入口、门禁脚本和测试已纳入 Git；原始
地图、ROS日志、容器镜像和原始路径证据保留仓库外）。

`ACCEPTANCE_EVIDENCE_INTEGRITY=INCOMPLETE`：T1—T3证据已实际完成，T4因真实
`NO_VALID_PATH`阻断，T5未执行，T6保持未完成。

外层容器首次收尾返回 `DOCKER_CONTAINER_STATE_UNKNOWN` 是 wrapper 对 Docker CLI
“不存在对象时返回空数组且退出码为0”的判断缺陷；不是容器仍在运行的证据。随后在
Docker 服务正常时直接核查 `docker ps -a`，目标容器不存在；该离线清理判断修复未用于
重新执行本轮 Action，也没有触发任何重试。
