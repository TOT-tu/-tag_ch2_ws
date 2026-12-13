# TAG_CH2-EXPERIMENT1-COHORT-CORRECTION-AND-BATCH-C2C3-REFERENCE

状态：`COMPLETE（正式交付，等待 GPT 审查）`

最终研究状态：`BATCH_CONTROLLED_REFERENCE_COMPLETE_PENDING_GPT_REVIEW`。
该状态表示 8 个新选中 Problem 的受控 C2/C3 M² 查询已经完成并通过保存证据复核；不表示正式 `reference_matrix` 已获资格，不表示 L3 已授予，也不表示论文方法质量或策略优越性已经证明。

## 1. 身份、范围与运行次数

- Algorithm：`339c65fa59b4d0c3b825cbd45dc08a77e90682fd`（任务开始基准）；实际执行源码：`8e5b3e43c9dad62b99bb9296fb63c128e6099b56`。
- Explorer：`11bf6c2a542d05c924d1902e1e72588f9932ece2`，未修改。
- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`，ID `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。
- 真实 C1：未重新采集；使用保存的 EP02--EP05 C1 Problem。历史 M3/M6 未重新查询。
- Gazebo：0 次；Explorer Start：0 次；NavigateToPose：0 次；正式 C2/C3 环境：8 次；成功正式 C3 批次：8 次。
- 额外技术身份尝试：首个命令在容器创建前因手写 Algorithm SHA 错误停止；第二个 C3 容器在被动探针 SHA 校验处停止，未进入 ROS/Planner/Action。两者均未产生正式关系查询，原始诊断目录保留在外部证据根。

## 2. Cohort correction

生产选择器现在在结构校验之后实际执行冻结配置 `min_candidate_count=2`。M=1 仍是结构有效的 C1 Problem，但选择结果为 `NOT_SELECTED / BELOW_MIN_CANDIDATE_COUNT`。选择不读取 Planner、risk、sensitivity、reference result 或 first-goal 字段。

校正结果：新批次 8 个，历史 Bookstore 85002 的 M3/M6 2 个，共 10 个。原 V1 manifest/index 未改写；V1_1 同时保留 old status/reason 与 corrected status/reason，并绑定配置 SHA、Algorithm/Explorer SHA、episode、batch 和 capture sequence。

选中的新 Problem 顺序为：

| 顺序 | Episode | M | Problem | Action 数 |
|---:|---|---:|---|---:|
| 1 | EP02 | 2 | `85c36f4d…1ec313d5` | 4 |
| 2 | EP05 | 2 | `3a62573a…0765beed` | 4 |
| 3 | EP02 | 4 | `93fff76b…a4704d71` | 16 |
| 4 | EP04 | 5 | `884ab964…d3559b` | 25 |
| 5 | EP04 | 5 | `87894a7e…b41579` | 25 |
| 6 | EP05 | 6 | `68234a02…3d51e6d` | 36 |
| 7 | EP03 | 6 | `481e8507…a2255c9` | 36 |
| 8 | EP03 | 7 | `60f86ab6…c809897` | 49 |

计划在任何 Action 前冻结，预算为 `4+4+16+25+25+36+36+49=195`。

## 3. C2/C3 结果

8/8 Problem 完成独立 C2 Context、零 Action 预检、固定地图/TF/Planner、完整 M² 有向关系批次、查询后 Costmap 恢复和清理。总提交 Action `195/195`，总关系 `195/195`，`SUCCESS=187`，`NO_VALID_PATH=8`，`TIMEOUT=0`，`UNKNOWN=0`。所有批次 cleanup PASS，独立路径和统一代价复算 PASS。

| 批次 | M | 提交/关系 | SUCCESS | NO_VALID_PATH | 查询墙钟(s) | 复核 |
|---|---:|---:|---:|---:|---:|---|
| EP02 M2 | 2 | 4/4 | 4 | 0 | 13.296 | PASS |
| EP05 M2 | 2 | 4/4 | 4 | 0 | 16.449 | PASS |
| EP02 M4 | 4 | 16/16 | 16 | 0 | 50.993 | PASS |
| EP04 M5-A | 5 | 25/25 | 24 | 1 | 144.391 | PASS |
| EP04 M5-B | 5 | 25/25 | 24 | 1 | 76.623 | PASS |
| EP05 M6 | 6 | 36/36 | 36 | 0 | 119.984 | PASS |
| EP03 M6 | 6 | 36/36 | 36 | 0 | 117.911 | PASS |
| EP03 M7 | 7 | 49/49 | 43 | 6 | 170.406 | PASS |

`NO_VALID_PATH` 是可信终态，不被转换为 SUCCESS，也不生成参考代价；不存在 timeout/unknown Action。所有真实批次均使用受控 `ComputePathToPose`，没有 NavigateToPose。

## 4. 资格边界

- C2 map 与 C1 raw Costmap 的严格 source association：`NOT_VERIFIED`。
- C2 Context 和 Planner implementation/configuration：每批实际绑定并通过。
- Action/Attempt/Proof/cleanup：每批完成并通过 `c3_formal_batch_cost` 保存证据独立复核。
- 正式 `formal_reference_matrix`：`false`。
- `l3_granted`：`false`。
- Decision quality：本轮仅提供受控规划代价/失败状态证据；没有运行 Ours 选择器、没有证明旧 Decision 在更新地图上严格最优、没有作方法优越性结论。

因此，`DECISION_OUTPUT_AVAILABLE` 与 `DECISION_QUALITY_VERIFIED` 不适用本轮；本轮结论是 `REFERENCE_COST_EVIDENCE_ONLY`。

## 5. 测试与验收矩阵

| requirement_id | production entrypoint / location | 实际命令或断言 | evidence scope | status |
|---|---|---|---|---|
| A1_SELECTION_MIN_M | `experiment1_capture_chain.select_problems` | M1 结构 PASS 但选择拒绝，原因精确为 `BELOW_MIN_CANDIDATE_COUNT` | SYNTHETIC_TEST | PASS |
| A2_SELECTION_ORDER_AND_BATCH | 同上 | M2/M12 接受、capture order、distinct batch、duplicate ID | SYNTHETIC_TEST | PASS |
| A3_SELECTION_INDEPENDENCE | 同上 | 注入 Planner/risk/sensitivity/reference 字段前后选择相同 | SYNTHETIC_TEST | PASS |
| A4_COHORT_RECOMPUTATION | `build_cohort_correction.py` | 14 条 raw C1 重载；10 selected；8 new + 2 historical；expected IDs exact match | STRUCTURED_TEST_RESULT | PASS |
| B1_FROZEN_PLAN | `build_batch_reference_plan.py` | 8 Problem、M² 合法关系、预算 195、历史重查禁止 | STRUCTURED_TEST_RESULT | PASS |
| B2_C2_PREPARATION | `c3_c3_full_m2_action.py` / `ControlledPlannerEnvironment` | 每批 Context、Planner ACTIVE、零 Action graph probe、H0 复核 | REAL_ROS_VERIFIED | PASS |
| B3_C3_FULL_M2 | `C3BatchCoordinator` / `C3RealControlledQueryRunner` | 8 批独立容器，195/195 Action，Attempt 完成，未重试未知 Action | REAL_ROS_VERIFIED | PASS |
| B4_COST_RECOMPUTATION | `c3_formal_batch_cost.verify_formal_batch` | 8/8 保存证据 source-bound，独立路径/统一代价复算 PASS | REAL_ROS_VERIFIED | PASS |
| B5_STATUS_SEPARATION | `reference_data` / formal result | SUCCESS、NO_VALID_PATH 分离；8 failures 无伪造 cost；TIMEOUT/UNKNOWN=0 | REAL_ROS_VERIFIED | PASS |
| B6_BOUNDARIES | Context/result manifest | source map NOT_VERIFIED，formal matrix=false，L3=false | REPORT_SUMMARY | PASS |

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：本轮新增选择器修复、校正器、计划冻结器、批量复核包装器及报告/JSON/CSV 均已纳入本次 Algorithm Git 交付；ROS 镜像、部署探针、C1 原始树和完整 C2/C3 原始证据保留在仓库外并以路径、镜像 ID、探针 SHA、Context/Batch/Attempt 身份关联。大型原始树不提交。

## 6. 证据路径

- 校正与小型交付：本目录下 `TAG_CH2_EXPERIMENT1_BATCH_C1_DATASET_MANIFEST_V1_1.json`、`TAG_CH2_EXPERIMENT1_BATCH_C1_PROBLEM_INDEX_V1_1.csv`、`TAG_CH2_EXPERIMENT1_COHORT_CORRECTION_RESULT.json`。
- 冻结计划：`TAG_CH2_EXPERIMENT1_BATCH_REFERENCE_PLAN_V1.json`。
- 统一数据集：`TAG_CH2_EXPERIMENT1_BATCH_REFERENCE_DATASET_V1.json`、`TAG_CH2_EXPERIMENT1_BATCH_REFERENCE_RELATIONS.csv`、`TAG_CH2_EXPERIMENT1_BATCH_REFERENCE_SUMMARY.csv`。
- 大型原始证据：`/home/robot/TAG_CH2_EXPERIMENT1_COHORT_C2C3_REFERENCE_EVIDENCE_20261213`。其中 `01_EP02_M2` 是两次启动前技术诊断目录；`01_EP02_M2_attempt_02` 是唯一成功 EP02/M2 记录。其余 7 个目录各有一次成功批次。
- 容器生成文件最初为 root:root；宿主无法无密码 chown，已通过同镜像 root 容器完成部署身份绑定和只读复核。原始内容未修改；该权限事实不影响 SHA/内容校验，但不把宿主写回能力误报为普通用户 PASS。

Skill 记录：`SKILL_SOURCE_PATH=/home/robot/.agents/skills/tag-ch2-delivery/SKILL.md`，`SKILL_ACTIVE_PATH=/home/robot/tag_ch2_ws/.agents/skills/tag-ch2-delivery/SKILL.md`，策略标记存在且内容已核对；`SKILL_RUNTIME_ACTIVATION=UNVERIFIED`。

本任务完成后停止，等待用户和 GPT 独立审查；不自动启动下一轮 C1、Bookstore、Corridor、Experiment 2 或正式论文实验。
