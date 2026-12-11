# TAG_CH2-E2 Currency Continuity Root Cause and Recovery Design

状态：`ROOT_CAUSE_PARTIALLY_CONFIRMED`。本轮仅执行离线复核和设计，不启动 Docker/Gazebo，不发送 Explorer Start、NavigateToPose 或 ComputePathToPose，不修改 74003 原始证据，也未实施任何恢复方案。

## 身份与证据

- Algorithm 当前仓库 HEAD：`b9ecb59efbc4293a6b4e1ceccac0b918a952c1a0`；74003 实际运行 Algorithm SHA：`8c1f57eff046accefe2321fe0d74b020f8158887`。
- Explorer HEAD：`ec26b870c93dc75aa5c8e33da1f51a1a8bfa81e5`。
- 核心证据：[`TAG_CH2_E2_OURS_BOOKSTORE_CURRENCY_CONTINUITY_74003_EVIDENCE/attempt_01`](TAG_CH2_E2_OURS_BOOKSTORE_CURRENCY_CONTINUITY_74003_EVIDENCE/attempt_01)。
- 分析脚本：[analyze_74003_currency.py](scripts/analysis/analyze_74003_currency.py)；输出由原始 BIN/JSON 和 Decision Trace 生成。

## 结论分级

`ROOT_CAUSE_CONFIRMED`：六组 Raw Costmap Pair 的栅格内容确实变化；严格 content-version Currency 将其判为 STALE；D5—D9 均在 Planner 提交前失败。

`ROOT_CAUSE_PROBABLE`：动态地图更新与 refresh 重入之间形成活性风险，导致新输入尚未形成可用稳定窗口就再次失效，最终耗尽 6 次 refresh 预算。

`ROOT_CAUSE_UNDETERMINED`：无法从 74003 证明具体 costmap callback 与 Currency 检查的指令级交错、200 ms timer 与地图周期的固定相位锁定，也没有证据证明复用旧快照是软件 Bug。

## A 阶段：独立复核

分析器按生产 `TAG_CH2_RAW_COST_V1_CONCATENATED` 小端格式解析每个 BIN 的两份地图，检查魔数、边界、`width×height==cell_count`、几何、总长度，并用生产序列化片段重新计算 frozen/current SHA，与 JSON 逐项核对。6/6 Pair 解析和 SHA 交叉核查 PASS。

| Pair | Frozen→Current content version | 变化栅格 | 变化比例 | 4 邻域最大簇 |
|---|---:|---:|---:|---:|
| D5 | 50→51 | 2372 | 4.6686% | 308 |
| D6 | 51→52 | 1238 | 2.4366% | 216 |
| D7 | 52→53 | 262 | 0.5157% | 144 |
| D8 | 53→54 | 530 | 1.0431% | 152 |
| D9 | 54→55 | 424 | 0.8345% | 152 |
| D10 | 56→57 | 481 | 0.9467% | 152 |

D5→D6、D6→D7、D7→D8、D8→D9 的 `Current == next Frozen` 内容关系均可验证；D9→D10 不相等，存在未捕获中间版本，不能强行视为连续地图。相邻变化中的反向栅格分别为 583、161、84、297、160，反向比例按共同变化集合分别为 89.97%、89.44%、75.00%、88.66%、65.31%。这证明大量反向变化存在，但不证明变化对规划首目标无关。

## B 阶段：Decision 与时间链

D1—D10 Trace 与汇总一致。D5—D9 的 `submitted_q=0`，且 query trace 为空，不是 Planner 提交失败，而是 Currency 在 Planner 前阻断。D10 有 1 个真实提交；第二个 Phase 1 候选在提交前因 `full currency is not CURRENT before planner submission` 被拒绝。

从 frozen 到失效的 steady offset 差值：D5 为 1.954371 ms，D6 为 0.719297 ms，D8 为 2.492197 ms，D9 为 2.387527 ms。D7 是初始 Freeze 直接 STALE，offset 为 16.684752 ms。D10 在前一次 CURRENT Decision 观察后约 100.179251 ms 的 pre-submit 检查才变为 STALE。Currency 观察总数为 36，D5—D9 的 Raw 变化均在真实检查记录中出现。

### 源码实际链

1. `MapSnapshotStore::receive_cost()` 先递增 receive version；`same_content()` 为真时复用 content version，否则递增 content version（`src/tag_ch2_ros_adapter/src/tag_ch2_map_snapshot.cpp:145-172`）。因此“收到消息”不等于“内容变化”。
2. `MapSnapshotStore::currency()` 比较 frozen/current content version 和 epoch（同文件 `:235-250`）。
3. `observe_full_currency()` 进一步比较 occupancy/raw cost、geometry、candidate identity、参数、planner identity 和 fence（`src/tag_ch2_ros_adapter/src/tag_ch2_online_admission.cpp:112-185`）。任一硬条件成立即 STALE。
4. `acquire_initial_freeze()` 将可重入的 map/cost 变化分类为 Input Refresh，否则拒绝（`src/tag_ch2_ros_adapter/src/tag_ch2_real_decision_oracle.cpp:138-178`）。
5. `acquire_refreeze()` 等待新正式 Candidate batch，读取最新 simulation time，重新 capture Map、build Joint Snapshot，并在发布 pending bundle 前要求 CURRENT（同文件 `:210-340`）。这支持“确实重新获取输入”，不支持“复用旧快照 Bug 已证实”。
6. Explorer 只在 typed `recoverable_raw_cost_change` 且状态/原因匹配时进入 refresh；收到结果后累计失败、取消当前 Decision，启动 200 ms wall timer（`frontier_explorer_node.cpp:1653-1685`）。
7. refresh count 达到 6 或 wall time 达到 8 s 后，以 `EXPLORATION_RECOVERY_EXHAUSTED` 停止（`frontier_explorer_core_dispatch.cpp:90-116,337-350`）。74003 的直接停止原因是 count limit。

### 时序判定

`observer_clock_anchors.jsonl` 提供 ROS sim clock 到 steady monotonic 的锚点；Raw BIN 提供地图 header stamp，分析结果已保留两类字段。但 Pair JSON 没有 costmap callback 的 receive monotonic timestamp，且中间 D9→D10 地图未被捕获。因此只能确认“更新发生在两次 Currency 检查之间”，不能确认具体 callback 指令交错，也不能证明 200 ms wall timer 与约 0.66—0.67 s sim-time 地图更新形成固定相位锁定。增加等待时间目前只能作为待验证时序假设，不能作为保证活性的修复。

## C 阶段：方案结论

正式比较与最小修改合同见 [`TAG_CH2_E2_CURRENCY_RECOVERY_DESIGN_CONTRACT_V1.md`](TAG_CH2_E2_CURRENCY_RECOVERY_DESIGN_CONTRACT_V1.md)。唯一推荐路线是 A 的“稳定正式输入获取屏障”，不是盲调 200 ms：保持严格 Currency、预算和算法语义，在 `acquire_refreeze()` 内补足可核查代际屏障；失败仍安全拒绝。

方案 B 在配置上允许 capability，但 74003 没有发生 Fallback，因为 Ours refresh 不会自动设置 baseline pending；Baseline request 是显式模式且 query budget 为 0。自动 Fallback 会改变研究口径，当前不推荐。

方案 C 需要变化区域与真实 Planner path、候选竞争关系及首目标翻转充分条件；74003 不具备这些证据，结论为 `DECISION_RELEVANCE_NOT_PROVABLE_FROM_74003`，不得使用变化比例或空间距离放行。

## D 阶段：离线可证伪验证

新增测试覆盖 T1—T5：相同内容/不同 receive version、单栅格真实变化、连续反向变化、稳定 refresh model、refresh 后再次变化。结果 `5/5 PASS`，但 T4/T5 是 `MODEL_LEVEL_DEMONSTRATION`，不是 `PRODUCTION_BEHAVIOR_VERIFIED`。本轮没有新真实 ROS 证据。

交付文件：

- [TAG_CH2_74003_RAW_COSTMAP_OFFLINE_ANALYSIS.csv](TAG_CH2_74003_RAW_COSTMAP_OFFLINE_ANALYSIS.csv)
- [TAG_CH2_74003_CURRENCY_REFRESH_TIMELINE.csv](TAG_CH2_74003_CURRENCY_REFRESH_TIMELINE.csv)
- [TAG_CH2_E2_CURRENCY_CONTINUITY_ROOT_CAUSE_RESULT.json](TAG_CH2_E2_CURRENCY_CONTINUITY_ROOT_CAUSE_RESULT.json)
- [TAG_CH2_E2_CURRENCY_RECOVERY_DESIGN_CONTRACT_V1.md](TAG_CH2_E2_CURRENCY_RECOVERY_DESIGN_CONTRACT_V1.md)

本任务到此停止，等待独立审查；不自动进入开发或下一次 Bookstore 实验。

交付审计标记：

- `STATUS: INCOMPLETE`（根因仅部分确认；本任务的离线分析、报告和设计合同已完成，未声称生产修复或真实 ROS 验证完成）。
- `RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`（本轮新增分析脚本、专项测试、CSV、JSON、报告和设计合同均纳入本仓库；原始大型证据作为既有输入，不在本轮复制或改写）。
- `ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`（未知项、未记录项和未验证项均保留原状态；未以分析器通过替代真实 ROS 证据）。
- `DELIVERY_SKILL_SOURCE_PATH: /home/robot/.agents/skills/tag-ch2-delivery/SKILL.md`
- `DELIVERY_SKILL_SOURCE_SHA256: 1f5869bfe21f08498673e081fb62416ffa93b826e05d0a3b28a773772c2007f2`
