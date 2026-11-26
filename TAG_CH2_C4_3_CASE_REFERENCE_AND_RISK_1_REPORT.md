# TAG_CH2-C4-3-CASE-REFERENCE-AND-RISK-1

## 状态

`COMPLETE（正式交付，等待 GPT 审查）`

本轮仅对 EP03 一个范围合格 Problem 执行受控参考查询和 A/B 风险导出。未启动 Explorer，未新增 C1 采集，未执行 NavigateToPose。

## 身份与选择

| 项目 | 实际值 |
|---|---|
| Algorithm runtime SHA | `38f7cf4c9aaf39cb809186910dfd62cead26e47a` |
| Frozen Explorer source | `37db975e0ec26cba504a194b0d5dad2a22d6d012` |
| Problem ID | `0b7702fcf09a7f4edeb4d9043cc3e0df23f7f231f84fc4e8d604024215cfdaf6` |
| Problem manifest SHA-256 | `1675d4f24b54159ca721d27f64f9257d3179f3ff9c01972bdd6791ddd8239b86` |
| Context ID | `fa6f28970615ed7218263f09bc94262cd682687665b4467893529b284488e1b2` |
| Batch ID | `621667f0-4425-49cd-8c95-fdf6aa0c20c9` |
| Reference matrix ID | `b1efac19c17af9fe76f1acd2d74ac404bb037a8a85abfc110adbe9271287a168` |

历史清单由 `scripts/c4/rebuild_simplified_pilot_inventory.py` 从七个原始采集目录程序化生成：21 条 Problem，M 分布为 M=1:2、M=2:5、M=5:5、M=6:3、M=7:6；计划槽位 6、实际探索执行 7、授权重试 1。EP03 预查询授权入口实际检查 Problem、Manifest、capture event、run/session/batch、M=2 及冻结 Explorer revision；错误 Manifest 的离线负例以 `MANIFEST_SHA_MISMATCH` 非零退出。

## 真实受控参考执行

真实运行目录：`/home/robot/TAG_CH2_C4_3_CASE_REFERENCE_AND_RISK_1_20261126_RUN1/real_batch_retry_02`。使用已验证 Jazzy 镜像 `autonomous-exploration-benchmark:jazzy-harmonic`（`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`），无网络、ROS domain 198，未启动 Explorer/Gazebo。

完整 preflight 通过，实际提交 4 次 `ComputePathToPose`，每条关系一次；四条关系均 `SUCCESS`、`L2_QUERY_VALID`、Action 终态确认、H0 恢复 `PASS`，Batch 清理 `PASS`。

| relation | heuristic cost | path points | path length (m) | reference cost |
|---|---:|---:|---:|---:|
| 0→1 | 2.2754220840742745 | 102 | 2.5386362151883497 | 2.5439543111703853 |
| 0→2 | 2.675422090064739 | 120 | 3.034900296539637 | 3.040218392521673 |
| 1→2 | 1.7293698787965543 | 67 | 1.7293698787965543 | 1.7647252183827173 |
| 2→1 | 2.675422090064739 | 104 | 2.627687767567311 | 2.6630431071534737 |

独立路径及统一访问代价复算与原始 Action 审计二进制一致。C3 正式候选文件、原始 attempt 证据、L3 资格包及风险输出的 SHA-256 见 `TAG_CH2_C4_3_CASE_REFERENCE_AND_RISK_1_ARTIFACTS/SHA256SUMS.txt`；完整 Batch、地图、路径、二进制和容器证据保留在仓库外运行目录。

## L3 与 A/B 风险

L3 独立源复验为 `REFERENCE_DATA_VALID`：`relation_accounting_complete=true`、`query_coverage_complete=true`、`all_reference_costs_valid=true`。四条关系均有成功且有限的参考代价，未使用启发式代价补全。

风险导出调用既有 C++ `tag_ch2_risk_export_worker`，独立验证调用既有 C++ `tag_ch2_risk_reference_audit`；因宿主机 `GLIBCXX_3.4.32` 与历史 ROS 二进制不匹配，二者均在已验证 Jazzy 容器中通过一次性 wrapper 调用，未改变生产算法或风险数学。

| policy | rows | VALID | qualification | costmap content ID |
|---|---:|---:|---|---|
| A `ORIGINAL_FROZEN_INPUT` | 4 | 4 | `C4_RISK_READY_A` | `3d406beb37e3b6b172479b3c85ddc13f63b639c449f9f7f29ec51d451240e12a` |
| B `CONTROLLED_INPUT_VARIANT` | 4 | 4 | `C4_RISK_READY_B` | `249ee3b3b46ca76e76745b5389cd679be080328cbb943fd43a05ceac18d97bd1` |

独立审计比较 8 条口径关系，occupied/unknown/coverage/exposure/risk 最大误差均为 0.0；A/B 风险 CSV 各 4 行且全部 `VALID`。

## 测试矩阵

| ID | 实际命令/入口 | 结果 | 证据 |
|---|---|---|---|
| CR-T1 | `python3 scripts/c4/rebuild_simplified_pilot_inventory.py`; `run_c4_3_single_case_reference.sh --preflight`; 错误 Manifest 负例 | PASS | Git 清单、授权 JSON、`/tmp/c4neg.out`（`MANIFEST_SHA_MISMATCH`） |
| CR-T2 | `run_c4_3_single_case_reference.sh --execute`；生产 `c3_c3_full_m2_action.py --execute-full-m2` | PASS | 外部 `run_result.json`、`relation_summary.csv`、四个 attempt 审计 |
| CR-T3 | `build_c3_formal_candidate.py`; `qualify_c3_l3.py`; `validate_c3_l3_qualification.py --mode full` | PASS | reference dataset、L3 package、`l3_qualification.json` |
| CR-T4 | `c4_2_risk_source_preflight.py`; `c4_2_export_risk_features.py`; `c4_2_validate_risk_export.py` | PASS | risk export/validation packages、A/B CSV、独立 audit |

## 边界、完整性与剩余问题

`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`，本案例 L3 仅证明指定 C1 Problem 与受控 Context 下的参考数据资格；不证明严格地图同源、不进行风险预测有效性统计，也不授予整体数据集资格。`DATASET_ADMISSION=NOT_GRANTED`，待 GPT 审查后才能进入后续案例组装。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`。本阶段正式入口、清单生成器、单案例入口、报告、结构化结果和小型 A/B/L3 证据均纳入本次 Git 提交；真实地图、原始 ROS/Action 日志、Docker 镜像、安装目录和一次性容器 wrapper 保留在仓库外，并在本报告记录其身份与复现条件。

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`。四项强制测试均实际调用生产入口并产生当前运行证据；未以空记录、手工资格字段或历史 CTest 替代真实查询和独立复验。

本案例具备 C4 案例组装条件，等待 GPT 审查；不自动进入下一阶段。
