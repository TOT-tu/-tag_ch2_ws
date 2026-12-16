# TAG_CH2-V5 FULL_PLANCOST rolling decision closeout

日期：2026-12-16

## 1. 结论与边界

本轮完成了 `TAG_CH2-V5-FAILURE-DIAGNOSIS-AND-FULL-PLANCOST-CURRENCY-DECOUPLING` 的源码实现、专项测试、离线证据复核和 Git 交付准备。没有启动 Gazebo、Explorer、Nav2 Planner 或新的真实科研 Episode，也没有修改 Word 正文、历史原始数据或 Explorer 源码。

V5 新入口把 `FULL_PLANCOST` 的滚动决策与旧的严格全局 Currency/refreeze 路径隔离：普通 Raw/occupancy 内容更新可以作为 `ONLINE_ESTIMATE` 继续参与普通 DP，但绝不提升为 `B3_CURRENT`；候选、epoch、几何、端点、参数、Planner/source/fence 和结果资格错误仍然硬拒绝。旧 `run_decision_cycle()` 和旧 Admission 默认语义保持不变。

状态：`INCOMPLETE（V5专项功能已实现；3 个旧版 deterministic recovery 强制回归仍为 FAIL，虽与基线一致，不能据此标记全任务 COMPLETE）`。

## 2. 86206 根因诊断

原始证据目录：`/home/robot/TAG_CH2_V4_BOOKSTORE_JSON_MONITOR_FALLBACK_20261216/attempt_04`。

| 阶段 | 原始行为 | 直接结果 |
| --- | --- | --- |
| D1 | batch 1 / navigation opportunity 1，`B3_CURRENT`，1 次查询 | 首目标派发并完成 |
| D2 | batch 3，4 个可信查询，1 个提交前拒绝，矩阵 `PARTIAL` | Action failure，原因 `ACTION_FAILURE:COMPLETED:RECOVERABLE_RAW_COST_CHANGE` |
| D3 | batch 4 / navigation opportunity 2，16 次查询 | 首目标派发并完成 |
| D4 | batch 8，首个查询以 `ONLINE_ESTIMATE` 接纳；occupancy 更新后下一个查询被旧严格提交前门禁拒绝 | 没有派发目标，`ACTION_FAILURE:COMPLETED` |
| D5 | 继承 stale batch，0 次查询；旧严格门禁在 Planner 提交前拒绝 | 没有派发目标 |

首个异常不是 Planner Action 本身失败，而是 D4 查询后普通 occupancy/raw 内容变化仍被旧入口提升为“必须 CURRENT”的全局资格门禁。后续 D5 继续使用 stale batch，Explorer 将两次非 refresh 失败累计到 `NONREFRESH_FAILURE_LIMIT`，最终停止。原始停止链为：

`EXPLORATION_RECOVERY_EXHAUSTED:NONREFRESH_FAILURE_LIMIT`

这一区分了：内容变化、旧 Currency 预提交拒绝、Explorer 恢复耗尽和最终停止；没有把所有问题笼统归因于 Currency。

## 3. V5 实现

### Algorithm 仓库

基线：`194aa2028a306f223c17ce8fb87a85ab03cd43ed`

分支：`feature/ch2-v5-full-plancost-rolling-decision`

实现内容：

- `tag_ch2_decision_cycle.hpp/.cpp`
  - 新增 `DecisionCycleConfig::full_plancost_rolling_decision`。
  - 新增生产入口 `run_full_plancost_rolling_decision()`。
  - 对 FULL_PLANCOST 仅保留结构性身份、几何、参数、Planner/source/fence、结果资格硬拒绝；内容更新不触发旧式全局 refreeze。
  - 旧 `run_decision_cycle()` 仍走旧语义。
- `tag_ch2_online_admission.hpp/.cpp`
  - 新增 `full_plancost_rolling_content_eligible()`。
  - Raw/occupancy 内容变化只可得到 `ONLINE_ESTIMATE`，并带原因 `FULL_PLANCOST_ROLLING_ESTIMATE:content_changed_without_strict_current_map_certification`。
  - 候选身份、epoch、几何、端点、参数、Planner/source/fence、年龄、结果有效性等不放宽。
- `tag_ch2_decision_ros_bridge.hpp/.cpp`、`tag_ch2_real_decision_oracle.hpp/.cpp`、`tag_ch2_online_decision_node.cpp`
  - 将 V5 模式从 ROS 参数、初始冻结、提交前 Admission、最终决策入口贯通到实际生产调用。
- `src/tag_ch2_path_refinement/test/test_tag_ch2_decision_cycle.cpp`
  - 覆盖内容变化继续滚动、完整 M² 关系和结构性候选身份拒绝。
- `src/tag_ch2_ros_adapter/test/test_tag_ch2_online_admission.cpp`
  - 覆盖内容更新接纳与候选/几何更新拒绝。
- `src/tag_ch2_ros_adapter/test/test_tag_ch2_real_decision_oracle.cpp`
  - 覆盖正式 Oracle 入口在 occupancy 更新后仍以 `ONLINE_ESTIMATE` 完成完整矩阵查询。
- `scripts/v5/replay_full_plancost_rolling_evidence.py`
  - 只读解析 86204/86206 JSON，不启动 ROS/Planner，不修改原始证据。

Explorer 仓库没有源代码修改，仍为基线 `79c63e292b2ed5022b680c7233f7b2c705d1d4d4`；因此本轮不创建 Explorer 空提交。

## 4. 资格边界

| 情况 | V5处理 | 证据等级 |
| --- | --- | --- |
| 结构身份、epoch、几何、端点、参数或 Planner/source/fence 错误 | 拒绝，不查询或停止当前决策 | `HARD_INVALIDATION` |
| 查询失败、超时、结果无效、Action 清理不可信 | 拒绝/失败分类，不能伪造完整矩阵 | `NO_RESULT` 或对应失败状态 |
| Raw/occupancy 内容变化，结构身份仍一致，查询结果可信 | 允许普通滚动 DP | `ONLINE_ESTIMATE` |
| 所有严格冻结地图条件满足 | 按原系统语义处理 | 才可能是 `B3_CURRENT` |

因此，V5 并没有证明旧 Planner/Working Matrix 在最新地图下仍严格最优；它只验证了在结构身份正确且规划结果可信时，普通滚动决策可以继续输出估计性代价。`DECISION_OUTPUT_AVAILABLE` 不等于 `DECISION_QUALITY_VERIFIED`。

## 5. 测试与回归

| 测试 | 结果 | 说明 |
| --- | --- | --- |
| Host C++ core build + CTest | `PASS`，18/18 | Debug 构建；检查未发现 `-DNDEBUG` |
| V5 core 专项测试 | `PASS` | 完整矩阵内容更新、结构身份拒绝 |
| Jazzy/Harmonic 三仓构建 | `PASS` | `autonomous-exploration-benchmark:jazzy-harmonic`；无依赖安装 |
| ROS V5/受影响定向测试 | `PASS`，8/8 | Admission、Oracle、bridge、Planner lifecycle、evidence、JSON traces |
| ROS adapter 全量 CTest | 25/28 `PASS` | 3 个 deterministic recovery 测试失败 |
| 3 个 deterministic recovery 测试在 V5 前基线 | 同样 0/3 | 与本轮结果一致，失败发生在旧测试入口的 initial freeze/strict currency 链，不是 V5 改动引入 |
| 86204/86206 只读证据回放 | `PASS` | JSON 可解析、无 parse error；没有重新查询 Planner |
| 真实 Gazebo/Explorer/Nav2 | `NOT_RUN` | 本轮明确禁止 |

3 个基线失败保持真实记录：

`test_tag_ch2_deterministic_ros_chain`、`test_tag_ch2_two_consecutive_currency_recovery`、`test_tag_ch2_six_consecutive_currency_recovery`。

它们的首次异常为旧链 `INPUT_REFRESH_REQUIRED:FORMAL_MAP_OR_COST_CHANGE`，基线提交在相同容器、相同 Explorer SHA 和相同测试条件下复现同样失败；V5 定向生产入口并未失败。该事实不应被改写成“全量 ROS CTest 通过”。

## 6. 原始证据索引

- 86206 closure：`/home/robot/TAG_CH2_V4_BOOKSTORE_JSON_MONITOR_FALLBACK_20261216/attempt_04/episode/decision_navigation_closure_summary.json`
  - SHA-256 `1d4560ab73f02344e148b51653c4af76fb96115c07a33e63e0994b2d7733b75a`
- 86206 stop trigger：`.../attempt_04/episode/runtime_stop_trigger.json`
  - SHA-256 `feff71129caaaf6719d92b719eec8a825fc45491d07d65d32a0722e0045640de`
- 86206 Explorer log：`.../attempt_04/explorer/frontier_explorer.log`
  - SHA-256 `a87b0846bad7b90000b3ace5f59a5c5ba965f84fdff5a963b4d408219e1b85ee`
- 86206 cleanup：`.../attempt_04/cleanup/cleanup_manifest.json`
  - SHA-256 `ddc0816aeb5139ee6a8530ff0c04a5023df069de2edfec8121722a6b9bb7ae01b`
- 86204/86206 replay output：`TAG_CH2_V5_FULL_PLANCOST_ROLLING_EVIDENCE_REPLAY.json`

## 7. 交付与后续边界

本轮没有产生新的科研数据，也没有覆盖任何历史 C1/C2/C3、实验一或实验二原始数据。旧算法路径、Legacy/Paper Layered 代码和回退提交均保留。

下一步如需在 Bookstore 验收 V5，必须另行授权真实运行；本报告不把离线回放或单元测试当作真实机器人证据，也不自动启动下一轮探索。

## 8. 交付自审

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`。V5 正式入口、源码、专项测试、只读证据回放脚本和本阶段报告均纳入本次 Algorithm 提交；大型原始 ROS 证据、Docker 镜像和系统 ROS 依赖留在仓库外并已记录路径/身份。既有五份用户未授权的未跟踪文档没有纳入本次提交。

`ACCEPTANCE_EVIDENCE_INTEGRITY: FAIL`。V5 入口专项断言和证据链完整，但全量 ROS adapter 中 3 个旧 deterministic recovery 强制回归仍失败；它们已由基线对照证明不是本轮引入，却仍不能被改写为 PASS。

`SKILL_SOURCE_PATH: /home/robot/.agents/skills/tag-ch2-delivery/SKILL.md`

`SKILL_SOURCE_SHA256: 1f5869bfe21f08498673e081fb62416ffa93b826e05d0a3b28a773772c2007f2`

`SKILL_ACTIVE_PATH: /home/robot/.agents/skills/tag-ch2-delivery/SKILL.md`

`SKILL_ACTIVE_SHA256: 1f5869bfe21f08498673e081fb62416ffa93b826e05d0a3b28a773772c2007f2`

`SKILL_POLICY_MARKER_FOUND: TAG_CH2_ACCEPTANCE_INTEGRITY_POLICY_V1`

`SKILL_CONTENT_MATCH: PASS`

`SKILL_RUNTIME_ACTIVATION: READ_AND_APPLIED`
