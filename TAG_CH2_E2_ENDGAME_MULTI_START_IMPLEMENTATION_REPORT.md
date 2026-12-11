# TAG_CH2-E2-ENDGAME-MULTI-START-BOOKSTORE-VALIDATION 实施与条件停止报告

## 状态与范围

`INCOMPLETE`：已完成限域修复、离线验证、S1/S2 起点冻结、一次 S1-A Shadow 真实 Bookstore 工程 Episode、自然返航及清理。S1-A 发现末期进展窗口仍被系统性重置，因此按任务合同停止 S1-B、S2-A、S2-B；多起点及 Active 对照验收均为 `NOT_RUN`。`MULTISTART_VALIDATION_STOPPED_AFTER_S1_A`，不得解释成末期策略通过或失败的性能结论。未进入正式论文实验。

运行冻结身份：Algorithm `e2c0ffb6e56c5f1f625ecea60a6e0967664c8e37` (`main`)，Explorer `cc4e803e45d73313b1ed7f9df74d8c1efa0d5f02` (`tag-ch2-dev`)；Debug 构建二进制 SHA 见外部 `deployment_manifest.json`。本次后续分析代码和报告 Git HEAD 与运行 SHA 应分开。Bookstore 镜像 `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。冻结 M=12、K=8、Bq=3、Bdp=32、alpha=0.4，`two_stage_ours`、Lightweight=true；末期窗口30 s，模式 S1-A=`shadow`。Nav2/SLAM 参数、研究算法、Currency 和阈值未改。

## 实施与 76002 根因边界

Explorer 的 `observe_endgame_progress()` 对每次重置保存原因、地图代际和 stamp、前次窗口、时间差、几何及位姿量；Node 将事件写入 `ours_endgame_progress_resets.jsonl`，并将该次新地图完整快照写为 `ours_endgame_reset_map_<generation>.json`。生产 `try_send_next_goal()` 确实调用该评价路径，S1-A 产生17次评价和25次重置。连续且几何一致的输入可在合成测试中积累超过30 s；非法 stamp、间隔、TF、几何、已知回退及运动反例继续拒绝。未放宽非整栅格地图原点移动的拒绝条件。

76002 原始末期 D17/D18/D20 候选导航目标在当次 Raw Occupancy 与 Global Costmap 均为 `-1`。当时只保存20个评价快照，没有每次重置前后两张完整地图，故其历史逐次重置原因 `NOT_DETERMINABLE_PER_UPDATE_FROM_HISTORICAL_EVIDENCE`，不能伪称已精确回放。新 S1-A 中25/25次原因均为 `MAP_ORIGIN_NON_CELL_SHIFT`，25张新地图与事件的代际、stamp、frame、尺寸、分辨率和原点绑定通过。最大评价窗口18.65 s，最大重置前窗口24.35 s，均达不到冻结的30 s。存在正常 SLAM 更新被当前几何规则打断窗口的生产现象，但本次没有每次重置的前一张全图，不能证明所有平移均无语义影响；直接放宽会损害已知面积差分的资格。因此进展连续性仍是核心实现问题，停止后续真实运行。

收益路径现在分离**原导航目标**与**评价观测位置**：原目标与 Nav2 派发不变；在原始 Occupancy 已知自由、Global Costmap 已知非阻挡且与候选足够近的位置才计算可见收益，记录位置、来源和 `ALTERNATE_KNOWN_FREE_OBSERVATION_ESTIMATE`。不会将目标处 `-1` 转成0，也不将未知代价视为通行。候选来自优化 Decision Map；其通过前沿过滤不证明原始地图目标已知自由。S1-A 的 D17 唯一 A=true 评价有两个候选，目标 Raw/Global 均为 `-1`，替代观测点 Raw 均为0，得到0及0.45 m 两个估计，解决“完全无收益数据”的系统阻断；它们**不证明原导航目标可行或收益严格正确**。

## 起点冻结与真实入口

S0 原 Benchmark 世界位姿 `(1.23, 6.35, 0.11, -3.10)`。S1 `(-4.956198621824216, 5.530404044356381, 0.11, -2.653717756491)`，S2 `(1.3212591970558576, -6.202719720052776, 0.11, -0.05417250159000009)`，均从76002实际遍历位姿及冻结地图推导，再对 Bookstore world 的95个碰撞盒、机器人 footprint 核验。最近水平中心间隙 S1=0.47729449 m（DeskB），S2=0.68948918 m（BookshelfB），均大于0.35 m 保守准入。冻结配置 SHA-256 `1848f85e3da7e3254bd13d8a8d5648937b8366fe1bba2d9bf81ffb621bea594e`，含镜像、Benchmark launch、spawn launch、world 内容 SHA。S2 仅模型和无 Gazebo Spawn override 验证，**无真实 Spawn 或返航验证**。

`run_endgame_multistart_bookstore.sh` 经 Capture→E2→E1，`prepare_multistart_spawn.py` 只修改一次性运行容器内 `/opt/benchmark_ws/launch.sh` 的 Bookstore `SPAWN_X/Y/Z/YAW`，入口仍为 `spawn_robot.launch.py`，不是 RViz 或仿真后瞬移。77002 `benchmark.log` 中 Launch 参数与 S1 精确相符，Gazebo 报 `Entity creation successful.`，TF/odom、稳定 readiness 与返航均可用；**未另行取得 Gazebo world pose 直接查询**。Return-to-Start 的返回动作 UUID 和终态由指标、Explorer 日志交叉核对，且首次起点来自本次新容器。每个 attempt 有独立身份和地图。无 Gazebo 预检77001因过早创建 Capture 根目录失败，0 Gazebo/0 Start，修复为旁路 manifest；77006 预检成功，0 Gazebo/0 Start。失败证据保留，未复用 ID。

## S1-A 真实工程 Episode

RunID `77002`，1 次 Bookstore、1 次 Explorer Start，17次 Decision、29次 Planner 提交（Phase1=20、Phase2=9），10条 Phase2 风险×敏感性候选边有优先级记录；Lightweight 输出3次，Working Matrix 最终 DP 采用9次，矩阵更新26次（以 `decision_navigation_closure_summary.json` 汇总）。前沿目标9个，返回目标1个；Nav2 前沿终态9次 CANCELED、返回1次 SUCCEEDED，不得将取消称为前沿成功。正常 `FRONTIER_EXHAUSTED → RETURN_SUCCEEDED → STOP(IDLE) → CLEANUP`；episode metric admission=PASS，仿真时间探索77.70 s、返回25.21 s、总102.91 s；里程探索40.8471 m、返回15.4850 m、总56.3321 m。上述只描述一次工程运行，不构成方法优越性或统计推断。

末期17次评价，A/B各真1次，C/D/E均0，Shadow 建议0。唯一 A=true 为 D17：两候选距离6.09/9.63 m，估计收益0/0.45 m；第二候选超过8 m 且有大未知连通域，E保护未放行。该次窗口18.65 s，运动10.971 m、已知新面积26.16 m²，D不成立。故无可证明的低收益合格早停机会；也不能仅以窗口问题解释全部不触发原因。Active 触发、放弃候选、末期探索节省量均 `NOT_RUN/NOT_AVAILABLE`。本次地图内已知面积178.7825 m²、未知面积180.1125 m²，只是局部地图描述；跨起点统一参考区域未建立，`COVERAGE_NOT_VERIFIED`，不得算覆盖差。

## 门禁、证据与结论

G0身份和预检、G1图形/容器、G2 Benchmark/Spawn、G3 Persistent Nav2 GetState、G4初始及稳定Readiness、G5当前实际参数回读、G6唯一 Start、G7真实探索/Action、G8 Stop/Oracle/容器清理均有77002原件。实际 RMW 在运行现场直接查询为 `rmw_fastrtps_cpp`；配置值与实际值分开登记。Persistent 无 CLI 回退。最终 `run_exit=0 remove_exit=0 absent_exit=1`，Oracle idle、Action 终态闭合。`CORE_READINESS_EVIDENCE_COMPLETE=PASS`，`FULL_DIAGNOSTIC_EVIDENCE_COMPLETE=PARTIAL`：原始证据索引明确 `currency_trace.jsonl`、`selection_trace.jsonl`、`goal_dispatch_records.jsonl`、`navigate_feedback/status.jsonl` 等未由该生产入口产生；可用 Decision/Navigation closure、Planner CSV 和 Explorer/Metric 原始事件支撑本文所列结论，不能声称未产生项完备。

必要项目自有运行入口、配置、Spawn 校验器、分析器及测试均纳入 Algorithm/Explorer Git；外部只保留冻结镜像、世界模型、构建和真实证据，身份及获取/核验见配置、部署 Manifest、原始 Release。`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`（以本次显式暂存和提交验证为条件）。`ACCEPTANCE_EVIDENCE_INTEGRITY: FAIL` 对完整多起点验证：S1-B/S2-A/S2-B、Active/配对差值、统一覆盖及正式实验准入未执行或未证实；S1-A 条件停止闭环本身有真实证据。

交付 Skill 自检：`SKILL_SOURCE_PATH=/home/robot/.agents/skills/tag-ch2-delivery/SKILL.md`，`SKILL_ACTIVE_PATH=/home/robot/tag_ch2_ws/.agents/skills/tag-ch2-delivery/SKILL.md`，两者 realpath 相同、SHA-256 均为 `1f5869bfe21f08498673e081fb62416ffa93b826e05d0a3b28a773772c2007f2`；`SKILL_POLICY_MARKER_FOUND=PASS`，`SKILL_CONTENT_MATCH=PASS`，`SKILL_RUNTIME_ACTIVATION=UNVERIFIED`（无运行时加载状态查询）。本次按已完整读取的文件执行，未假定自动激活。

十项交付判断：① S1真实 Spawn/返航有运行证据，S2仅冻结模型安全；② 76002逐次原因未知，77002确证25次非整栅格原点移动；③ `-1` 的替代观测收益可用，但为估计等级；④ S1无合格建议，S2未跑；⑤ Active未跑；⑥ 时间/距离节省未验证；⑦ 覆盖下降未验证；⑧ 是否保留终止模块仍需后续证据；⑨ 在获新授权前停止开发和运行，后续应先证明地图原点移动下进展差分可保真；⑩ 不准进入正式实验。

原始文件保留 `/home/robot/TAG_CH2_E2_ENDGAME_MULTI_START_S1_A_77002/attempt_01`、`...PREFLIGHT_77006/attempt_01`、`...PREFLIGHT_77001/attempt_01`；212文件压缩包 `/home/robot/TAG_CH2_E2_ENDGAME_MULTI_START_RAW_77002.tar.gz`，SHA-256 `a2cd277a72474a3863b5a94f4bb83a4448c27e0a8b0ddfca363cb3351826f532`，远端 [Release](https://github.com/TOT-tu/-tag_ch2_ws/releases/tag/endgame-multistart-s1-a-77002)。派生 CSV/JSON 及完整时间线由 `python3 -m scripts.e2.analyze_endgame_multistart` 在原件上重建。历史75001/76002原件未修改。
