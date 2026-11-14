# C 阶段数据合同 V1

本合同定义 C 阶段的输入、身份、参考规划代价和有效性规则；它不是数据生成器，也不声称现有真实运行已经满足严格 Nav2 地图同源。

## 目标与固定决策问题

一个 `problem_id` 是一个不可变组合：`map_identity`（frame、geometry、map epoch、occupancy/raw-cost content versions 与内容摘要）、`candidate_pool_id`（候选顺序、坐标、视距和信息收益）、`planner_configuration`、`unified_cost_configuration`、`risk_configuration` 与 `effective_horizon`。仅 `joint_snapshot_id` 相同不足以判定为同一问题。现有 `FrozenSourceIdentity`、`CandidatePoolSnapshot`、`PlannerIdentity`、`QueryConfigurationValues` 已提供多数身份；内容摘要、稳定 `problem_id`、完整 planner 配置快照和文件级指纹为 C 阶段新增接口。

目标是在受控条件下得到 **Planning Path Reference Cost（规划路径参考代价）** `C^ref_ij`。它是固定规划器与固定输入下的可复核参考，不是理论真实最优代价。

## 矩阵与边合同

`C^lower` 是当前统一访问代价模型的快速估计；`C^ref` 由该边实际返回的规划路径长度代入同一统一代价定义。节点 0 表示冻结机器人起点，候选为 `1..M`；因此必须分别记录 `0→j` 与 `i→j`。默认不假设对称性：只有经配置、端点策略和规划器行为验证后，某个明确记录的边才可复用反向结果。

每条有向边必须有 `source`、`target`、source/target pose（frame、x/y/yaw）、heuristic cost、planner status、path length（m）、reference cost、query identity、duration 和有效性。`unreachable=true` 仅表示在该受控 planner/config/query 下没有有效路径；超时、Action/配置错误、地图资格失效和未查询均使用不同 `failure_reason`。缺失 `C^ref` 不能用 `C^lower` 填充后冒充完整参考矩阵。

## 一致性等级

1. `CONFIGURATION_AND_SNAPSHOT_RECORDED`：两张输入快照、候选、端点和 planner/config 已记录；不证明 Nav2 内部地图。
2. `PLANNER_MAP_CONSISTENCY_VERIFIED`：另有可审计证据表明每条 Nav2 查询使用同一受控地图/Costmap 状态和相同 planner 配置，可跨边比较。
3. `REFERENCE_DATA_INVALID`：身份、端点、配置或一致性证据失败；不得进入参考矩阵。

冻结 OccupancyGrid/raw Costmap 本身不满足第 2 级。C 阶段必须选择可执行的受控方案，例如独立固定地图/Costmap 的 planner 环境并在采集期间隔离更新，或能导出并验证 Nav2 内部地图版本的机制；在实现与证据到位前，严格地图同源仍为 `NOT_VERIFIED`。

## 文件合同

所有 64 位身份在 JSON 中编码为十进制字符串；不得使用 JSON `Infinity`/`NaN`。CSV 中缺失用空字段并配合状态列解释。

| 文件 | 必填核心字段 / 类型与单位 | 来源、缺失与关联 |
|---|---|---|
| `problem_manifest.json` | problem_id(string), schema_version(int), created_at, validity_level, file hashes | 生成器；全部文件以 problem_id+hash 关联 |
| `map_identity.json` | map/frame/geometry, epoch/version（u64 string）, content hashes | snapshot store；任一身份缺失即 INVALID |
| `candidate_pool.json` | candidate id(int), pose(m/rad), gain, visibility, order | frozen pool；策略间必须字节等价 |
| `planner_configuration.json` | action, planner id, use_start(bool), config source/version, parameter snapshot | launch/Nav2；无实值则不进入可比参考集 |
| `edge_reference_costs.csv` | source,target, poses, planner_status, path_length_m, reference_cost, unreachable, failure_reason | 每边 planner query；失败不填代价 |
| `reference_matrix.csv` | source,target, reference_cost/status | 从 edge 表导出；任何 required edge 缺失即矩阵不完整 |
| `risk_features.csv` | edge, feature values, version/identity, valid(bool) | risk extractor；无风险不是零风险 |
| `validation_report.json` | checks, validity level, failures, hashes | validator；严格 JSON 与可复核结果 |

## 候选、策略与完整性

同一问题下所有 Random、Risk-only、Sensitivity-only 和联合策略使用完全相同的候选数、编号、坐标、信息收益、视距、`C^lower`、`C^ref`、风险特征和有效 horizon。策略只可改变选择规则，不能重采样候选。默认需要所有 DP 可能访问的有向非对角边；对不可达或失败边保留状态而非静默替代。任何结果仅在相同 `problem_id` 内比较。

## C 阶段最小接口与预实验

已有能力：冻结身份、候选池、统一代价、单边 planner Action、currency/Action 审计。需新增最小能力：受控问题 manifest、固定 planner-map 运行/一致性证明、路径长度与状态采集、边表/矩阵 validator、风险特征导出和文件指纹。不得把这些接口与在线导航目标派发耦合。

预实验采用 5--10 个受控固定问题（仅流程验证，非论文样本量）：为每题生成 manifest，验证重复身份、固定 planner 配置、必要有向边覆盖、可复核路径/参考代价、风险特征与同问题策略复用，并记录 Action 数量/耗时。任一题出现地图一致性、矩阵完整性或身份失败时标记 invalid，不纳入策略比较。本轮不执行该预实验，也不生成参考矩阵。
