# TAG_CH2-E2 Ours Bookstore Currency Continuity and Full Exploration Pilot

状态：`INCOMPLETE_DIAGNOSTIC_PILOT_FAILED`；研究资格：`DIAGNOSTIC_PILOT_ONLY`。

## 身份与门禁

- Algorithm：`8c1f57eff046accefe2321fe0d74b020f8158887`，`main`。
- Explorer：`ec26b870c93dc75aa5c8e33da1f51a1a8bfa81e5`，`tag-ch2-dev`。
- Image：`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。
- Start 前身份登记：74003（正式 Pilot）、74004/74005（独立 Preflight 身份）；确认 Explorer Start 仅 1 次。
- G0/G1/G2、无 Gazebo Preflight、Persistent readiness、参数回读和 Start gate 均 PASS。
- 完整原始证据：仓库内 [`TAG_CH2_E2_OURS_BOOKSTORE_CURRENCY_CONTINUITY_74003_EVIDENCE/attempt_01`](TAG_CH2_E2_OURS_BOOKSTORE_CURRENCY_CONTINUITY_74003_EVIDENCE/attempt_01)；原始采集副本仍保留于 `/home/robot/TAG_CH2_E2_OURS_BOOKSTORE_CURRENCY_CONTINUITY_74003_EVIDENCE/attempt_01`。

## 真实结果

Explorer 真实进入 `running`，记录 `EXPLORATION_STARTED`，并产生 Ours `ONLINE_SELECTED`。最终未达到 `FRONTIER_EXHAUSTED → RETURN_SUCCEEDED`；Explorer 以 `EXPLORATION_RECOVERY_EXHAUSTED:INPUT_REFRESH_COUNT_LIMIT` 停止。随后 Stop response 为 accepted，Oracle 为 `ORACLE_IDLE_CONFIRMED`，进程清理完成。因此工程探索验收为 FAIL，而不是成功探索。

首个异常是 Decision 2 的 `INITIAL_FREEZE_ACQUIRE:INPUT_REFRESH_REQUIRED:FORMAL_MAP_OR_COST_CHANGE`。后续 Decision 3、5—9 持续出现 Currency stale/input refresh 或 raw-cost change，最终 Decision 10 的 `ACTION_FAILURE:COMPLETED:RECOVERABLE_RAW_COST_CHANGE` 后达到 refresh failure count 6。原始证据同时表明这不是单纯“Currency 失败”标签：导航目标曾被接受并进入 EXECUTING，随后发生受记录的 CANCELING/CANCELED；Planner 查询和 Admission 也实际发生。

## 方法参与证据

- 10 个 decision 文件，9 条 planner query trace；Phase 1 查询记录 8，Phase 2 查询记录 1。
- Decision 4 真实出现 `basis=RISK_SENSITIVITY`、风险有效、敏感性已评估及非零 priority score；因此 Risk×Sensitivity 确实参与了查询优先级。
- 观察到 7 次 `B3_CURRENT` Admission、1 次 `DIAGNOSTIC_ONLY` Admission，拒绝计数为 0。
- 工作矩阵 revision 发生更新；Decision 1 和 Decision 4 的最终 DP 记录采用 `WORKING` matrix revision 2。
- 未观察到 baseline fallback。
- 这证明本轮 Ours 方法实际参与，但单次失败 Pilot 不能证明性能优越性，也不能作为正式论文实验结论。

## Currency、Planner、Navigation 证据

Raw Costmap Pair 产生 6 个 JSON 与 6 个 BIN，均为 `COMPLETE`；记录了 frozen/current hash、map epoch、currency stage 和 planner elapsed。Navigate observer 记录 9 条状态、66 条 feedback；2 个 accepted goals 均最终 CANCELED，未出现 SUCCEEDED 或 ABORTED。完整逐项索引见：

- [TAG_CH2_OURS_DECISION_TIMELINE.csv](TAG_CH2_OURS_DECISION_TIMELINE.csv)
- [TAG_CH2_OURS_CURRENCY_SPATIAL_LINKAGE.csv](TAG_CH2_OURS_CURRENCY_SPATIAL_LINKAGE.csv)
- [TAG_CH2_OURS_PLANNER_NAVIGATION_EVIDENCE.csv](TAG_CH2_OURS_PLANNER_NAVIGATION_EVIDENCE.csv)
- [TAG_CH2_OURS_UNIFIED_EVENT_TIMELINE.csv](TAG_CH2_OURS_UNIFIED_EVENT_TIMELINE.csv)
- [TAG_CH2_E2_OURS_BOOKSTORE_CURRENCY_CONTINUITY_AND_FULL_EXPLORATION_PILOT_RESULT.json](TAG_CH2_E2_OURS_BOOKSTORE_CURRENCY_CONTINUITY_AND_FULL_EXPLORATION_PILOT_RESULT.json)

本轮已停止；不得据此自动启动下一轮 Bookstore 或正式论文实验。

## 交付自审

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`。正式入口、E1/E2 脚本、observer 配置、测试和本报告均在本仓库；ROS/Jazzy 镜像、Nav2/Gazebo 系统依赖及大型原始日志留在仓库外，并以镜像 digest、双仓 SHA 和证据路径记录。

`CORE_READINESS_EVIDENCE_COMPLETE: PASS`；`FULL_DIAGNOSTIC_EVIDENCE_COMPLETE: PASS`（原始文件均可读，Raw Costmap pair 逐项 JSON/BIN 已核对；本次额外提交 1.6 MB、102 个原始证据文件）。

`ACCEPTANCE_EVIDENCE_INTEGRITY: FAIL`：真实探索未完成，`FRONTIER_EXHAUSTED → RETURN_SUCCEEDED` 未满足；方法参与和诊断证据为真实 PASS/PARTIAL，但不能扩大为全任务 COMPLETE。

测试矩阵：Stage A Python 入口/捕获/门禁组合测试 45/45 PASS；Shell `bash -n` PASS；`git diff --check` PASS；Jazzy Debug 三包构建 PASS；Raw Costmap Pair C++ 专项测试 PASS。完整 CTest 未宣称 PASS：部分历史集成测试需要外部旧 fixture，部分 JSON 检查需要其生成前置文件，详见开发日志；真实 ROS Pilot 为 `REAL_ROS_VERIFIED` 但工程验收 FAIL。

交付 Skill：`SKILL_SOURCE_PATH=/home/robot/.agents/skills/tag-ch2-delivery/SKILL.md`；SHA-256=`1f5869bfe21f08498673e081fb62416ffa93b826e05d0a3b28a773772c2007f2`；策略标记已核对，运行时激活机制不另行推断。
