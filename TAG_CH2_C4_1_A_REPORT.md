# TAG_CH2-C4-1-A 阶段报告

## 1. 状态与边界

任务目标：`C4_1_A_MULTI_M_IMPLEMENTATION_READY`。

开发基准：算法仓库 `4a8505dc3205b8b607aaa57323869779d3fc2f0d`；探索器仓库 `37db975e0ec26cba504a194b0d5dad2a22d6d012`。本阶段仅进行 Python 源码开发、合成离线测试和历史证据只读回归，没有启动 ROS、Nav2 或 Gazebo，Nav2 Action 提交数为 0，没有生成新 Batch、参考矩阵或 L3 证书。

M=3/4 测试均标记为 `SYNTHETIC_OFFLINE_FIXTURE`，不得解释为 `M3_REAL_ROS_VERIFIED`、`M4_REAL_ROS_VERIFIED` 或新 L3 数据资格。

## 2. A1：M²执行入口

`scripts/c3/c3_c3_full_m2_action.py` 删除固定 Problem ID 和四关系白名单。正式入口继续通过严格 C1 loader 取得 Problem，候选数 `M` 来自 `problem.loaded["candidates"]["candidates"]`，合法有向边继续由现有 Batch 合同生成。

新增纯检查函数 `validate_formal_m2_plan()`，正式 `main()` 和离线测试共用。它验证：

- `node_count=M+1`、`legal_relation_count=M²`；
- 计划边严格等于规范有向边集合；
- `relation_index` 保留 C1 原始身份；
- `attempt_sequence` 等于 Batch `planned_sequence`；
- `query_id=planned_sequence+1` 且完整覆盖 `1..M²`。

完成判定中的 `committed_attempt_count` 和 `action_submission_count` 改为动态 `M²`。Coordinator、Runner、Execution Proof、单在途及清理实现均未修改。

## 3. A2：动态可信执行源码

`scripts/c3/c3_formal_batch_cost.py` 新增 `resolve_verified_execution_source()`。执行 SHA 由 `deployment_identity.json`、`run/source_identity.json`、可信算法 Git commit 对象及逐 Attempt Execution Proof 交叉确定，而非由调用者单独声明。

认证包含：40 位小写 commit SHA、部署与来源 HEAD 一致、来源工作区 clean、commit 对象存在、对应历史 commit 中 Coordinator/Runner 文件字节 SHA-256 重算、`proof_source_identity` 一致，以及每条 Proof 的算法 SHA、Coordinator SHA、Runner SHA、Probe、镜像、Planner、请求、审计和预查询资格绑定。

历史 Batch `d77dd6dc-a5e3-4039-9ef8-f6d40c31f076` 仍强制执行源码 `b5652490787fffc110811031a4e97b86069ad2e6`。新模型仅达到 `SOURCE_CONTENT_BOUND`，不等于数字签名或 `CRYPTOGRAPHICALLY_SIGNED`。

## 4. A3：矩阵与L3通用化

`edge_rows_from_verified()` 现在从严格 C1 取得 M，要求 verified 计数、唯一关系集合及 C1 关系集合都严格等于 M²合法有向边。失败关系仍保留空参考代价，未使用启发式补值。

候选结构验证器从 Manifest `node_count` 推导 M，检查 M²边表、Attempt 数、唯一边、Query ID `1..M²` 和 C1 relation-index 覆盖。它不再把 relation index 错当成规范排序索引。

L3 资格包结构验证器不再固定四个 Attempt：

- 有候选数据集时，先运行正式候选验证器，并交叉核对 Problem、Context、Batch、Matrix、关系身份、Attempt 身份、relation index 和 query ID；
- 无候选数据集时，只从资格包节点与有向关系集合检查结构性 M²覆盖，不声称候选来源绑定；
- full 模式继续调用完整 C1、Context、Batch、Attempt、Proof、路径和矩阵复算链。

原 schema 1、统一访问代价、`reference_matrix_identity_v1` 及 L3 资格公式未修改。`c3_l3_qualification.py` 已是动态实现，无需修改。

矩阵测试结果：M=3 的数据矩阵为 4×4（CSV 加行列标签后为 5×5单元格）；M=4 的数据矩阵为 5×5（CSV 为 6×6单元格）。节点0、`NOT_APPLICABLE` 和正反向独立代价均已检查。

## 5. T1—T11 验收矩阵

| 测试 | 结果 | 实际验证 |
|---|---|---|
| T1 | PASS | M=2，4条规范有向边及Query ID 1—4 |
| T2 | PASS | M=3，9条规范唯一有向边及Query ID 1—9 |
| T3 | PASS | M=4，16条规范唯一有向边及Query ID 1—16 |
| T4 | PASS | C1 relation index、planned sequence、query ID分离及错误绑定负例 |
| T5 | PASS | 动态部署/来源/Git对象正例 |
| T6 | PASS | 部署SHA、Proof SHA、Coordinator/Runner摘要、缺失commit负例 |
| T7 | PASS | 历史Batch执行SHA冻结保护 |
| T8 | PASS | M=2/3/4矩阵、生产候选验证器共用的M²纯结构函数及合成资格包结构 |
| T9 | PASS | 缺边、重复、非法节点、自环、目标0、不完整Attempt及失败代价门禁 |
| T10 | PASS | 历史M=2完整来源、Matrix ID、候选六文件及R3三文件SHA |
| T11 | PASS | 纯离线执行，ROS/Nav2 Action为0 |

主命令退出码 0，原始日志：`/home/robot/TAG_CH2_C4_1_A_VERIFY_20261122.AOWnQr/test_logs/t1_t11_final.log`，SHA-256 `5953e87f95b210236cf6fd8b267b945f0d65b6679a954dda0377cc1f3602803c`。

受影响回归：

- `test_c3_full_m2.py`：6/6 PASS；日志 SHA-256 `cb4a4ef439e9602362e922b83518d71ceb0de7269b8b13899f2a8c3e7edb4387`。
- `test_c4_0_l3_certificate_integrity.py`：7/7 PASS；日志 SHA-256 `d1a301b98a979e06ae9328092aea85d6a70b56bdc906afa0ba5c2392836b6e75`。
- Python `py_compile` 与 `git diff --check`：PASS。

结构化结果见 `TAG_CH2_C4_1_A_TEST_RESULT.json`。Python 正式数值环境为 3.10.12。

## 6. 历史身份与只读性

历史 Matrix ID 仍为 `cd5b9de54e422c4b65ba9c2a89636d93527cb17542e16cb3a55ebcd093ec43ae`，执行 SHA 仍为 `b5652490787fffc110811031a4e97b86069ad2e6`。

候选六文件 SHA-256 与历史 R3 证书记录逐项一致；R3 三文件仍为：

- `l3_qualification.json`: `ab86b9e378ed4f9fae05346fed4286aed7e8d735757259049c58ef9d9dfce2be`
- `evidence_index.json`: `7e4b73173bca3eb6cf5f546983b34276f366f50ab72ea8827d9804e688dda4e7`
- `verification_report.json`: `efd8e82d98dc3ff45b8f662d8c43ceb3c0d1fd991d9e01214a73bff83019d60e`

由于原始 Batch 目录权限限制，历史回归使用只读完整字节镜像 `/tmp/TAG_CH2_C3_3_B_INPUT.6R402O`。full 模式重新计算其完整来源 inventory，并与历史 R3 `evidence_index.json` 交叉一致，因此没有把未经核验的替代目录当作原始证据。历史候选、证书和来源文件均未修改。

## 7. Git运行依赖覆盖

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

正式入口和依赖为本轮修改的五个生产/验证脚本、现有 C1/Context/Batch 合同模块，以及新增 `scripts/c3/tests/test_c4_1_a_multi_m.py`。阶段报告和结构化结果同时纳入提交。仓库外仅保留不可提交的历史真实证据、Probe 二进制和测试日志；其路径、身份、SHA与复现命令已记录。不存在仅位于仓库外、但正式功能依赖的本项目自编写新脚本。

Skill source/active 均解析为 `/home/robot/tag_ch2_ws/.agents/skills/tag-ch2-delivery/SKILL.md`，SHA-256 `38d4aebeac4ee1e1fcc9053b96c0de72e3f4f7faa9316c76f7a2e38b4952f2d1`。

## 8. 后续入场条件与未验证项

C4-1-B 仍需在单独授权下对 M=3 新问题执行真实 ROS/Planner 验证，并形成当时实际部署源码的全套 Execution Proof。C4-1-C 才可验证 M=4。当前实现准备状态不能替代真实运行、不能创建新的 L3 资格，也不能证明多问题实验输入已就绪。

本报告、源码和测试由同一正式交付提交承载；完整提交 SHA 与 `origin/main` 在最终交付回复中记录。
