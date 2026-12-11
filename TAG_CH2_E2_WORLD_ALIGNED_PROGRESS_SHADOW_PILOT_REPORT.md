# TAG_CH2-E2 世界坐标进展：S1 Shadow 实测报告

## 运行身份和门禁

最终状态：`ENDGAME_WORLD_PROGRESS_RECOVERED`；策略机会分类：`ENDGAME_PROGRESS_VALID_NO_STOP_OPPORTUNITY`。这表示进展窗口已恢复，并不表示早停建议或距离节省。

- 唯一真实 Bookstore：`OURS_ENDGAME_BOOKSTORE_78002`，S1、Shadow、`TWO_STAGE_OURS_ONLINE`。证据 `/home/robot/TAG_CH2_E2_WORLD_PROGRESS_SHADOW_78002/episode/`。
- Algorithm 源码 `e2df99342c441cccd83447fdaa145c56776c05e1`，Explorer 源码/部署 `11bf6c2a542d05c924d1902e1e72588f9932ece2`。Jazzy 镜像 `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`；部署 Manifest 位于 `/home/robot/TAG_CH2_WORLD_PROGRESS_VALIDATION_20261212/deployment_manifest.json`。
- 78001 是**无 Gazebo、无 Start**的 Preflight 失败：初版 Manifest 错把不含 revision 字符串的 Core `.so` 当作 revision 载体。按实际二进制身份修正清单后，78003 无 Gazebo Preflight `PASS`。78002 才是唯一正式 Bookstore/Start/探索 Episode。没有补跑。
- 78002 采用 Capture→E2→E1，G0–G8 门禁，图形预检、Persistent Nav2 生命周期、Stable Readiness、Action Server、正式参数回读与 Start 前审计均通过。`prestart_parameter_readback.json` 91 项匹配；Start 前审计 `PASS`；Explorer Start 送达一次且被接受。实际 RMW 直接查询为 `rmw_fastrtps_cpp`。
- 参数冻结：M=12、K=8、Bq=3、Bdp=32、alpha=0.4、max_refreezes=0、Lightweight Raw Cost Currency 开启；Shadow 进展窗口 30 s、最小运动 5 m、最大新已知 0.25 m²。正式回读原件与部署参数清单在证据目录。

## 地图进展与 A—E

- 472 次相邻地图比较被接受。其中 2 次非整格 Origin 平移被接受：generation 28（y = −0.058707 格）、30（y = −0.028367 格）；其保守单步进展分别为 12.9446、8.6426 m²。另有 23 次保守重置：20 次完整旧已知格丢失、3 次地图时间戳非单调；不存在 `MAP_ORIGIN_NON_CELL_SHIFT` 直接重置。
- 19 次末期评价，3 次具有 ≥30 s 可信窗口：30.05、30.00、30.05 s；对应运动 17.96、17.80、17.61 m，窗口保守新增已知面积 57.15、50.58、46.53 m²。最长可信评价窗口 30.05 s。比较耗时最大 52.593 ms、P95 29.787 ms，最大被比较地图 145,122 格。
- 条件为真的评价次数：A=3、B=1、C=0、D=0、E=3。三次有效窗口的 D 都因进展远高于 0.25 m² 而为 false；A/B/C 也不同时满足。大未知区域保护 E 在多数早期评价中未进入估计（候选过多），三次有效窗口记录为 `BOUNDED` 且 E=true；不能将早期的 `NOT_EVALUATED_MANY_CANDIDATES` 解读为地图无大未知区域。
- Shadow 早停建议 0 次。机器人当时持续取得明显已知区域增量，继续探索符合冻结策略。Shadow 未改变任何目标派发，实测距离节省为 `NOT_VERIFIED`。

## Ours、导航和自然闭环

- Ours 正式决策 19 次；Planner 实际提交 27 次，其中 Phase 1 为 19、Phase 2 为 8。Admission：`B3_CURRENT` 15、`LIGHTWEIGHT_NONCERTIFIED_ESTIMATE` 8、`NO_RESULT` 8、`DIAGNOSTIC_ONLY` 1；Lightweight 输出 4 次。Phase 2 风险与敏感性参与证据由查询/优先级追踪核实为 `OBSERVED`。不能用查询总数单独证明方法参与。
- NavigateToPose 共有 9 个终态（8 个 CANCELED、1 个 SUCCEEDED），全部有终态；返航目标成功。频繁取消是 Ours 滚动重决策/抢占的记录，不等同于导航失败。`decision_navigation_closure_summary.json`、导航诊断 JSONL 和统一事件时间线保留完整事实。
- 自然探索 `FRONTIER_EXHAUSTED → RETURN_SUCCEEDED → STOP → CLEANUP`。探索 62.79 s、30.9346 m；返航 17.10 s、9.6737 m；总计 79.89 s、40.6082 m。测量状态 `PASS`。运行器 `run_exit=0`，容器 `remove_exit=0 absent_exit=1`，Oracle 空闲和进程清理确认。
- `runtime_stop_trigger.json` 的 `validation_target_met=false` 沿用旧多起点 Runner 对“早停触发”的目标字段。本轮合同明确不要求 Shadow 早停；本轮恢复状态依据真实 30 s 窗口、保守门禁和正常闭环独立判定，不能把该旧字段改写为 true。

## 判断与下一步

真实 SLAM 下已获得完整 30 s 可信进展窗口，故条件 D 具备在线评价能力；其本次不通过是**实际进展高**，不是窗口再次因非整格平移而失效。世界区域比较可替代整数格强对齐，但真实完整已知区域丢失和非单调时间仍须拒绝。本轮不需要继续扩建对齐框架。**下一阶段唯一推荐行动是冻结当前末期模块，转回第二章核心实验，并先交 GPT 独立审查。**S1 未出现早停机会，因此当前不建议直接做 Active；若论文以后确需证实提前终止收益，须另行设计有机会出现的有界 Active 合同。

机器可读结果：`TAG_CH2_E2_WORLD_ALIGNED_PROGRESS_SHADOW_PILOT_RESULT.json`。原始与派生证据索引见交付索引；大型文件仅在仓库外归档。
