# TAG_CH2｜Ours 已验证 Bookstore 运行配置与复现档案

**版本：V1.0｜整理日期：2026-12-12｜性质：真实工程 Pilot 的来源可追溯配置档案，不构成正式论文实验准入或新的运行授权。**

## 0. 结论先行与读取规则

截至当前，Ours 在 **75001、76002、77002、78002** 四次独立 Bookstore 工程 Episode 中均形成了 `FRONTIER_EXHAUSTED → RETURN_SUCCEEDED → STOP/IDLE → CLEANUP` 的结束链；它们展示了 Ours 核心两阶段路径代价精化的在线可运行性，**不是四个同条件正式实验样本**。75001首次证明 Lightweight 生产路径可推动完整探索；76002/77002/78002重点是 Endgame/地图进展诊断，未证明提前结束收益。

**优先级：真实 Episode 的冻结部署 SHA、Prestart Readback 与原始 Manifest ＞ 事后报告中的配置说明 ＞ GitHub 最新 HEAD ＞ 历史设计参数。** 不得把报告 HEAD 当成运行二进制身份；不得把 `SHADOW`、`ACTIVE` 的工程里程差计算为 Endgame 收益。

**当前正式实验准入：`NOT_VERIFIED`。** 缺少世界坐标 `Ω_ref` 覆盖率固定分母与两算法共用 S1、Endgame-off 的正式运行入口/Preflight。此档案用于复现准备，不批准再启动 Bookstore。

## 1. Git、部署与软件环境

| 项目 | 已有证据 / 冻结记录 | 使用提醒 |
|---|---|---|
| Algorithm 仓库 | `TOT-tu/-tag_ch2_ws`，分支 `main` | 当前文档 HEAD `cdcc7853a7b1dc6296aaa5e5ff4d4ed3786d2a8c`；不是下表所有 Episode 的运行 SHA |
| Explorer 仓库 | `TOT-tu/frontier_exploration_ros2_tagch2`，分支 `tag-ch2-dev` | 当前 HEAD `11bf6c2a542d05c924d1902e1e72588f9932ece2` |
| 已验证运行镜像 | `autonomous-exploration-benchmark:jazzy-harmonic`；Image ID `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59` | 用镜像 ID 而不只是 tag 锁定身份 |
| 软件栈 | ROS 2 Jazzy；Gazebo Harmonic；SLAM + Nav2 + Explorer；Debug 构建 | 需要核验本次 Overlay、包前缀、编译 Revision 与嵌入 SHA |
| 已验证容器形态 | `runc`、`bridge`、`shm=1 GiB`；`ROS_LOCALHOST_ONLY=0` | Domain ID、DISPLAY/Xauthority 应按当次现场和运行隔离域回读，不机械照搬 |
| RMW | 75001、76002、78002 现场为 `rmw_fastrtps_cpp` | 区分环境变量未设置和实际 RMW 查询结果 |
| 界面/显卡 | X11图形预检通过，曾观察到 Mesa `llvmpipe` | 不宣称已获得硬件 GPU 加速 |
| 基础运行入口 | `Capture → E2 → E1`；Persistent GetState；G0—G8 | 禁止为启动快而跳过稳定 Readiness、Start 前参数回读、Stop/Cleanup |

源文件：`TAG_CH2_ROS_RUNTIME_GUIDE.md`、`scripts/e2/e2_pilot_configuration.json`、两仓 `AGENTS.md`、`$tag-ch2-delivery` Skill，以及每次 Episode 的 Manifest/Prestart Readback。

## 2. 已验证的 Ours 核心算法参数

以下为成功运行中反复使用的核心值；**其中部分参数来自对应Pilot实测回读，部分来自当前冻结配置，正式实验仍须独立全量回读。**

| 参数（实际字段或含义） | Ours 已验证/冻结值 | 证据边界 |
|---|---|---|
| E2算法身份 | `TWO_STAGE_OURS_ONLINE` | E2配置与多次Pilot记录 |
| Explorer `tag_ch2_decision_mode` | `tag_ch2_refinement` | Ours YAML |
| Explorer `tag_ch2_selection_strategy` | `two_stage_ours` | Ours YAML；正式环境需回读 |
| M / `max_candidates` | **12** | E2配置 → Runner → 在线节点回读（78002） |
| K / `planning_horizon` | **8** | E2配置；Explorer `dp_planning_horizon=8` |
| Bq / `query_budget` | **3 / Decision** | Pilot回读与逐Decision查询门禁 |
| Bdp / `dp_budget` | **32** | Pilot回读与合同 |
| `phase1_alpha` | **0.4** | 不等同“Phase1一定使用40%预算”的直接证明；以实际算法定义为准 |
| `episode_query_budget` | **450** | E2 Runner 配置/78002回读；与单Decision Bq区分 |
| `max_refreezes` | **0** | 75001、78002运行回读；保持原Input Refresh而非内层Refreeze |
| `lightweight_raw_cost_currency_enabled` | **true** | 仅Ours显式开启；Raw变化不可伪装为 `B3_CURRENT` |
| `ours_endgame_policy_mode` | 正式核心对照 **`off`** | 76002为active（未触发）；77002/78002为shadow；非正式off运行 |
| `tag_ch2_baseline_fallback_enabled` | **true** | 该配置存在，但75001/76002实际fallback采用为0；不要混为自动触发 |
| Input Refresh | `max_consecutive_failures=6`；`max_wall_time_s=8.0` | Explorer YAML 与75001原机制 |
| 新目标派发/决策上限 | Explorer YAML `tag_ch2_max_navigate_submissions=100`；`tag_ch2_max_decision_requests=150` | 当前YAML值，不应当作所有历史Episode现场回读值 |

**Lightweight含义：** Raw-only变化后的结果在额外资格检查下可作为 `LIGHTWEIGHT_NONCERTIFIED_ESTIMATE` 参与普通滚动DP；仍保留 Raw变化事实，不能标记为 `B3_CURRENT`，不能宣称旧路径对应最新地图的严格最优或始终可通行。Candidate/端点、Occupancy、Geometry/Epoch、配置、Action终态与清理等硬条件仍须按生产策略核查。75001成功并不证明动态环境下的全局路径最优性。

## 3. Explorer已验证的关键运行配置（Ours YAML）

来源：Algorithm仓库 `scripts/e2/config/tag_ch2_online_explorer_ours.yaml`；本节用于**保留实际键名和基准数值**，不是可独立启动ROS的完整配置。

```yaml
frontier_explorer:
  ros__parameters:
    use_sim_time: true
    autostart: false
    map_topic: /map
    costmap_topic: /global_costmap/costmap
    local_costmap_topic: /local_costmap/costmap
    navigate_to_pose_action_name: navigate_to_pose
    global_frame: map
    robot_base_frame: base_footprint
    dp_planning_horizon: 8
    tag_ch2_decision_mode: tag_ch2_refinement
    tag_ch2_selection_strategy: two_stage_ours
    tag_ch2_candidate_export_enabled: true
    tag_ch2_candidate_export_topic: /explore/tag_ch2/frontier_batch
    tag_ch2_baseline_fallback_enabled: true
    tag_ch2_input_refresh_max_consecutive_failures: 6
    tag_ch2_input_refresh_max_wall_time_s: 8.0
    goal_preemption_enabled: true
    goal_preemption_complete_if_within_m: 0.50
    goal_skip_on_blocked_goal: true
    escape_enabled: true
    return_to_start_on_complete: true
    frontier_map_optimization_enabled: true
    frontier_candidate_min_goal_distance_m: 0.8
    frontier_selection_min_distance: 0.8
    frontier_visit_tolerance: 0.40
    occ_threshold: 65
    frontier_suppression_enabled: false
    map_qos_durability: transient_local
    costmap_qos_reliability: reliable
```

注意 `CANCELED` 导航不必然失败：已有 Explorer 会在接近前沿0.50 m或重新选择/阻塞时主动取消。论文必须区分 `NavigateToPose SUCCEEDED`、Explorer前沿处理完成、`FRONTIER_EXHAUSTED`。完整YAML还包含Laser reveal、QoS和资源上限等参数；部署时必须以原文件及全量 readback 为准。

## 4. 四次成功 Bookstore Episode 的独立历史（不可直接拼成性能统计）

| Episode / 起点 | 运行Algorithm SHA（简写） | 运行Explorer SHA（简写） | Endgame | Decision / Planner (P1+P2) | 探索距 / 总距 | 真实结果与研究资格 |
|---|---|---|---|---|---|---|
| **75001 / S0** | `eef5fb82…` | `710f176b…` | 未引入 / N/A | 17 / 27 (15+12) | 47.04 / 60.09 m | 首次Lightweight完整工程闭环；非认证估计15条、最终Lightweight输出6次；工程Pilot，非正式样本 |
| **76002 / S0** | `b4bb9780…` | `488574f9…` | `active`，未触发 | 20 / 32 (20+12) | 35.63 / 43.91 m | 自然前沿耗尽；Endgame未节约距离；工程Pilot |
| **77002 / S1** | `e2c0ffb6…` | `cc4e803e…` | `shadow` | 17 / 29 (20+9) | 40.85 / 56.33 m | 地图进展25次 `MAP_ORIGIN_NON_CELL_SHIFT` 重置，多起点合同条件停止；无早停建议；工程Pilot |
| **78002 / S1** | `e2df9934…` | `11bf6c2a…` | `shadow` | 19 / 27 (19+8) | 30.93 / 40.61 m | 3次可信30 s进展窗口；无早停建议；自然完成；工程Pilot |

四次都观察到自然前沿耗尽、成功返航和清理，不代表四次地图覆盖率均已证明，更不能据单次距离差认定Endgame或Ours算法性能更优。75001的前沿导航曾出现9次CANCELED、1次ABORTED，返航SUCCEEDED；具体原因见独立导航语义审计。

**完整运行源码SHA：** 75001 Algorithm `eef5fb82be31e2970b41e5d54d00cec9ae3e2388`、Explorer `710f176b0d9be26884a2e92ab73b613b6922eb30`；76002 Algorithm `b4bb9780c6df3a9d380b1e9e58436967766bba6e`、Explorer `488574f9f83a063975fa33a60da83b674bb8f07b`；77002 Algorithm `e2c0ffb6e56c5f1f625ecea60a6e0967664c8e37`、Explorer `cc4e803e45d73313b1ed7f9df74d8c1efa0d5f02`；78002 Algorithm `e2df99342c441cccd83447fdaa145c56776c05e1`、Explorer `11bf6c2a542d05c924d1902e1e72588f9932ece2`。

## 5. 环境场景与起点身份

| 项目 | 已冻结数值 | 来源/限制 |
|---|---|---|
| Bookstore 世界资源SHA-256 | `ff40af6491f64be438fbf6d40298d981ef7a5f5ffb7f4489aeee00d885121498` | 配置文件冻结世界；未来部署仍须检查真实安装文件SHA |
| S0，世界(x,y,z,yaw) | `(1.23, 6.35, 0.11, -3.10)` | Benchmark原始起点，75001/76002 |
| S1，世界(x,y,z,yaw) | `(-4.956198621824216, 5.530404044356381, 0.11, -2.653717756491)` | 77002/78002实际日志Spawn并完成导航；Gazebo独立实体位姿数值回读未存档 |
| S2，世界(x,y,z,yaw) | `(1.3212591970558576, -6.202719720052776, 0.11, -0.05417250159000009)` | 已做碰撞空间静态评估；**没有真实Spawn验证** |
| 78002相对76002地图方向 | S1→S0配准 `+25.4054°`；起点Yaw预测 `+25.5701°`；差约`0.165°`；地图间P95残差约`0.040 m` | 支持局部map轴方向变化；不是世界→map TF直接实测，也不是绝对SLAM精度 |

注意RViz `Fixed Frame=map`。地图整体方向变化不等于Bookstore世界旋转，也不意味着Ours路径代价定义被旋转破坏。正式跨起点覆盖率不能直接比较各自OccupancyGrid下标或地图矩形面积。

## 6. 真实运行复现约束（只读检查表，不是执行授权）

1. 冻结 Algorithm/Explorer **运行源码**40位SHA、镜像ID、世界/Launch/机器人与安装YAML SHA及部署Manifest，核查源代码与二进制的Revision关联。
2. 使用Jazzy Debug镜像和隔离运行容器；用 `runc`、`bridge`、1 GiB shm及现场有效的X11认证。不能把宿主Humble冒充Jazzy生产环境。
3. `Capture → E2 → E1`，G0—G8；Persistent Lifecycle `GetState`，10 s稳定Readiness复核；单次ACTIVE不够。
4. `autostart=false`，唯一Explorer/Online Decision节点；Start前完成实际ROS参数服务回读，保存时间顺序 `readback_completed < start_attempted`。
5. `Lightweight=true`仅用于Ours；Strict诊断记录不等于生产实际拒绝。记录B3与非认证估计采用数、Phase1/Phase2、风险×敏感性priority和Working Matrix。
6. 记录 `START`、`FRONTIER_EXHAUSTED`/停止原因、`RETURN_DISPATCH`、`RETURN_SUCCEEDED`、`STOP/IDLE`、`CLEANUP`；Nav2每个UUID终态独立统计。
7. 每次独立 Episode 的地图/TF/odom/候选/Planner/导航/参数/容器/清理原件均需保留SHA；清理不确认不得进入下一Episode。
8. **不直接复用历史run命令或Run ID**，不把此文档视为真实ROS Start授权。

## 7. 第二章正式实验的拟定冻结配置（尚未准入）

| 公平比较条件 | Heuristic（拟正式） | Ours（拟正式） |
|---|---|---|
| E2算法 | `HEURISTIC_DP_ONLINE` | `TWO_STAGE_OURS_ONLINE` |
| Explorer策略 | `heuristic_dp` | `two_stage_ours` |
| M / K / Bdp | 12 / 8 / 32 | 12 / 8 / 32 |
| Bq | 0 | 3 |
| `phase1_alpha` | 0.4（无Phase1 Planner提交） | 0.4 |
| Lightweight | false | true |
| Endgame | off | **off** |
| 公共起点与世界 | S1；相同Bookstore世界与镜像 | 同左 |
| 数据采集/终止/返航 | 统一 | 统一 |

当前准入`NOT_VERIFIED`：①参考世界坐标可达区域 `Ω_ref`、掩膜SHA及统一覆盖率分母未冻结；② Heuristic/Ours双算法S1 + Endgame off正式入口、G0—G8和Prestart参数回读未完成。78002是Shadow诊断Episode，不得当正式Ours样本；历史Heuristic成功运行也不能代替同部署正式Episode。正式对照应当由新合同指定样本量、种子和交错顺序。

## 8. 原始证据与Git文件索引（以SHA复核）

| 证据 | 来源 | 关键限制 |
|---|---|---|
| 首次Lightweight Ours完成 | Algorithm `TAG_CH2_E2_LIGHTWEIGHT_BOOKSTORE_PILOT_REPORT.md`，Release `lightweight-bookstore-75001` | 运行SHA ≠ 本日HEAD；单次Pilot |
| Endgame Active未触发 | Algorithm `TAG_CH2_OURS_ENDGAME_BOOKSTORE_PILOT_REPORT.md`，Release `ours-endgame-bookstore-76002` | 非早停收益证明 |
| S1多起点条件停止 | Algorithm `TAG_CH2_E2_ENDGAME_MULTI_START_IMPLEMENTATION_REPORT.md`，Release `endgame-multistart-s1-a-77002` | 只运行S1-A；其他三组未运行 |
| 世界对齐进展恢复 | Algorithm `TAG_CH2_E2_WORLD_ALIGNED_PROGRESS_SHADOW_PILOT_REPORT.md`，Explorer Release `endgame-world-progress-shadow-78002` | 完成30s窗口，没有Shadow早停建议 |
| 地图旋转与配准 | Algorithm `TAG_CH2_78002_MAP_ORIENTATION_VERIFICATION_REPORT.md`、`...RESULT.json`、Overlay PNG | 地图间配准不等于世界真值TF |
| 核心正式实验合同 | Algorithm `TAG_CH2_CHAPTER2_EXPERIMENT_CONFIGURATION_CONTRACT_V1.md`、`...METRICS_CONTRACT_V1.md`、`...READINESS_MATRIX.md` | 当前正式准入NOT_VERIFIED |
| 当前Ours Explorer YAML | Algorithm `scripts/e2/config/tag_ch2_online_explorer_ours.yaml` | 全量值以文件和现场回读为准 |
| Heuristic Explorer YAML | Algorithm `scripts/e2/config/tag_ch2_online_explorer_heuristic.yaml` | 非Lightweight；需要同S1正式新Episode |

## 9. 项目决策与下一步唯一任务

- **已决定：** Ours两阶段精化和Lightweight保留；Endgame保留为 `OPTIONAL_EXPERIMENTAL_MODULE`，正式核心对照默认off；不再围绕地图旋转或Currency做大型重构。
- **论文口径：** 成功工程闭环 ≠ 全地图覆盖验证 ≠ 路径代价/首目标质量优越性；风险×敏感性参与Phase2是方法参与证据，不是性能结论。
- **下一项任务：** `CH2-FORMAL-COMPARISON-PREFLIGHT-AND-COVERAGE-REFERENCE`；离线冻结 `Ω_ref`，准备Heuristic/Ours共用S1、Endgame-off的正式入口、可追溯数据采集和无Gazebo Preflight。完成后另行授权正式运行。
- **本档案状态：** 可用作配置与历史运行索引；未修改Git仓库、生产参数或Robot/SLAM/Nav2，不授权新Episode。
