# 第二章正式对照实验配置合同 V1（冻结设计，尚未准入运行）

## 算法身份与 Endgame 冻结

生产基线以实际 78002 部署为准：Algorithm `e2df99342c441cccd83447fdaa145c56776c05e1`，Explorer `11bf6c2a542d05c924d1902e1e72588f9932ece2`，镜像 `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。本轮仅增文档及只读分析工具，不重建生产二进制。Algorithm 当前文档 HEAD 与代码部署 SHA 必须分开记录；未来正式运行应按部署 Manifest 与嵌入身份逐一核实，不能只报仓库 HEAD。

Endgame 冻结为 `OPTIONAL_EXPERIMENTAL_MODULE`，**正式核心对照两组均为 `ours_endgame_policy_mode=off`**。保留现有 Off/Shadow/Active 代码及测试，阈值不变；不把 Endgame 列为第二章核心创新，不使用 Shadow 的探索时间/距离估算早停收益。生产 Explorer 声明默认 `off`，E2 Runner 默认 `off`；正式运行仍须回读该参数。历史 76002、77002、78002 是工程/诊断证据，不是 Endgame 性能收益证明。

## 两组实际参数与来源

|参数/实际 ROS 字段|Heuristic|Ours|来源及当前证据|
|---|---|---|---|
|E2 算法 ID|`HEURISTIC_DP_ONLINE`|`TWO_STAGE_OURS_ONLINE`|`scripts/e2/e2_pilot_configuration.json`；E2 Runner 校验|
|Explorer `/frontier_explorer.tag_ch2_selection_strategy`|`heuristic_dp`|`two_stage_ours`|对应 `config/tag_ch2_online_explorer_{heuristic,ours}.yaml`；78002 Ours 回读通过，当前 Heuristic 尚无相同部署回读|
|`tag_ch2_decision_mode` / E2 `mode`|`tag_ch2_refinement`|同左|两份 Explorer YAML、E2 配置|
|`/frontier_explorer.dp_planning_horizon`|8|8|两份 YAML；78002 回读 8|
|`/tag_ch2_online_decision_node.max_candidates` (M)|12|12|E2 配置→Runner `--max-candidates`；78002 回读 12|
|`planning_horizon` (K)|8|8|E2 配置→Runner；78002 回读 8|
|`query_budget` (Bq)|0|3|E2 配置→Runner；78002 Ours 回读 3；Heuristic 本轮为静态审查|
|`dp_budget` (Bdp)|32|32|E2 配置→Runner；78002 回读 32|
|`phase1_alpha`|0.4（无 Planner 查询时不产生 Phase 1 查询）|0.4|E2 配置→Runner；78002 回读 0.4|
|`episode_query_budget`|450（Bq=0，不应提交查询）|450|Runner；78002 回读 450|
|`lightweight_raw_cost_currency_enabled`|false／不适用|true|E2 Runner 默认 false；仅允许 Ours 显式 `--enable-lightweight-raw-cost-currency`，78002 回读 true|
|`ours_endgame_policy_mode`|off|off|Runner 与 Explorer 默认 off；78002 是特殊 Shadow，不能当成正式 off 回读|
|`max_refreezes`|按冻结生产默认并回读|78002 为 0；正式运行须锁定 0 并回读|78002 Ours 回读；Heuristic 当前同部署实际值 `NOT_VERIFIED`|

两份 Explorer 基准 YAML 各 40 个参数，逐项解析后**只有 `tag_ch2_selection_strategy` 不同**。78002 使用的 `ours_endgame` YAML 另增加 11 个末期阈值，因此不能把 78002 的完整 YAML 与未来 off 模式配置视作完全相同。E2 Runner 的算法分支、Bq 和 Lightweight 是额外差异；这正是被比较的选择性规划精化及结果资格机制。风险感知、敏感性及两阶段查询保留于 Ours；Heuristic 保留原有 DP 目标选择与正常探索完成逻辑。

## 公平控制和不能混用的旧 Episode

两组须使用同一 Bookstore 世界文件及 SHA、同一镜像/机器人/激光雷达/SLAM/Nav2、同一 S1 起点 `(−4.956198621824216,5.530404044356381,0.11,−2.653717756491)`、同一候选生成过滤、M/K/DP/返航/前沿耗尽定义、同一参数门禁与事件记录器。冻结世界 SHA `ff40af6491f64be438fbf6d40298d981ef7a5f5ffb7f4489aeee00d885121498`；实际安装资源、Launch SHA 及运行回读仍须每次验证。采用独立 Episode，不能把 78002 当作 Ours 正式样本：其请求明确为 `DIAGNOSTIC_ONLY`、`formal_episode_admission=NOT_ADMITTED`，Endgame=Shadow 且诊断导航上限 100。

当前多起点主机封装 `run_endgame_multistart_bookstore.sh` **只接受 Shadow/Active**；虽然内层 E2 Runner 支持 off，本阶段还没有对两组都适用、同一 S1 Spawn 的正式 off 模式主机入口。因此公平正式对照的运行流程准入为 `NOT_VERIFIED`。下一阶段须在独立任务中提供/验证成对的 off 模式入口、唯一身份及清理门禁，再进行 Heuristic 和 Ours 分别的正式参数回读。不能为了得到结论用历史 Heuristic Episode 与 78002 Shadow 拼接比较。

本合同不修改任何 YAML、Runner、生产算法、Nav2、SLAM 或 Spawn。当前只冻结设计与待核查项。
