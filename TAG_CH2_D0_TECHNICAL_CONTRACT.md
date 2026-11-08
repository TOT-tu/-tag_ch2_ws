# TAG_CH2 D0 技术契约：在线数据可用性、两阶段精化与决策集成

> **文档版本**：V1.1（2026-11-08；源码接口复核后的审定版，待文档落库；尚未执行 D-Fix）  
> **适用范围**：硕士论文第二章——有限计算预算下基于环境风险与决策敏感性的规划路径代价选择性精化  
> **算法仓库**：`TOT-tu/-tag_ch2_ws`，基准 `e7e40443abda8773f7c57d5746fa972b15a3c1e6`  
> **探索器参考**：`TOT-tu/frontier_exploration_ros2_tagch2`，`43c2d60b926190d615670d38f7d765124f42b037`  
> **性质**：后续 D-Fix 的设计依据，**不是**已经运行或通过验证的代码；本文件尚未提交 GitHub。  
> **路线**：`A → B（含B3-CLOSEOUT）→ D0方案冻结 → D-Fix-1/2/3 → C → D → E`；保留原 C、D、E 阶段编号。

## 0. 阅读与执行约定

**V1.1审定修订要点（相对V1.0）**：明确`attempted`按冻结快照隔离而`B_q/B_dp`按逻辑调用累计；定义B3结果门控后的诊断代价读取接口；补充结果取得后至DP使用前的再次资格检查；把准备期限与决策周期期限分开；明确冻结风险的源数据年龄；约束阶段1预算在重新冻结后不能重复领取。以上为契约澄清，**并非已经完成的代码修改或实证验证**。

- **MUST / 必须**：涉及结果身份、严格认证、预算或安全约束，违背即不通过验收。
- **SHOULD / 推荐**：第一版默认技术方案；确需修改时，应在阶段报告注明原因并重新评审。
- **TUNABLE / 联调参数**：可配置、可做敏感性分析的初值，**不得声称是已优化或论文正式参数**。
- **NOT VERIFIED / 未验证**：尚无真实源码或数据支持的结论，不能改写为 `VERIFIED`、`CERTIFIED`。
- 本契约优先固定**算法语义与验收条件**；示例接口/枚举是建议命名，并非强制让 Codex 重写现有模块。已验收的 B2/B3 底层状态含义不得被新名称覆盖。
- 与既有论文初稿存在不一致时，以“**拟修订**”标记并列出对照；**不要直接改论文原文**。论文修改需另行审定。

## 1. 研究目标、已有证据及问题边界

### 1.1 研究目标

在机器人滚动前沿探索中，对冻结候选集合的有向访问关系建立低成本启发式代价；在有限规划器查询预算与 DP 重算预算下，依次结合环境风险、单边非负扰动的首目标决策敏感性，选择性查询 Nav2 规划路径代价，最终决定**仅执行的首目标**。研究要评价的是预算受限条件下的首目标决策质量与计算开销，而不是重新提出地图时序一致性算法。

### 1.2 已验收实现和真实证据

- A 阶段：统一代价模型、走廊风险特征、有限视距 DP、首目标竞争与单边扰动敏感性已有离线代码；A4 旧查询决策入口与最新版论文两阶段策略**不一致**。
- B2：真实候选、OccupancyGrid 与 raw Costmap 联合快照可构建；严格候选—双地图内容来源绑定仍为 `NOT_VERIFIED`，见 OI-02；有效原始风险特征与 `decision_risk_score` 不是同一个字段。
- B3：有向关系冻结、真实 `ComputePathToPose`、统一代价适配、Action 生命周期、查询前后 `check_joint_snapshot_currency()`、`STALE` 隔离、`B_q` 均已实现。B3-CLOSEOUT-1 完成可追溯冻结配置、FNV-1a 参数指纹、非零代价参数查询。
- B3-CLOSEOUT-2：动态 bookstore 同一 session 内 3 个独立正式批次，每批仅提交 1 次查询，结果均为 `STALE`；3 个查询窗口均发生 occupancy 内容变化，1 个窗口同时发生 Costmap 内容变化；**当前可用精化数为 0**。这只是小样本运行诊断，不是一般性失效率估计。立即 Stop 后正式候选流失效，稳定条件对照不可用。
- B3-CLOSEOUT-2 证据中的批次 `success` 口径需与 Nav2 有效路径成功数区分；现有精简证据和空间重叠统计还有 P2 级待补正，不影响 D0 讨论。

### 1.3 不解决的事项

D0 **不**实现可信地图内容同源验证器，不把 `NOT_VERIFIED` 改成 `VERIFIED`，不实现局部地图变化即可证明路径仍最优的规则，不开发固定地图全矩阵数据集，不接管 `NavigateToPose`。这些分别列入后续可信性验证、C、E 阶段；低概率 Action 清理在线验证继续保留 OI-07，不阻塞受控只读集成。

## 2. 决策问题与数据身份

### 2.1 冻结问题

设一次冻结问题为

\[
\mathcal S_b=(\mathcal F_b,\,x_b,\,M_b^{occ},\,M_b^{cost},\,\theta_b,\,p_b,\,\mathrm{ID}_b),
\]

其中候选编号为 `1..M`，机器人起点为 `0`；`p_b` 为规划器身份和配置；`ID_b` 包含 `run_id`、正式候选 `session_id/batch_id`、joint/map/candidate-pool snapshot ID、地图 epoch、双地图 content version、来源 revision、探索器参数指纹以及本地配置指纹。冻结周期内候选编号、位置、访问关系端点和统一代价参数不可改变；地图订阅及实际环境允许继续更新。

同一 `joint_snapshot_id=1` 在不同程序运行中不构成相同快照。**跨候选批次、跨地图 epoch、跨端点身份的代价禁止拼接。**

### 2.2 有向关系与统一代价

关系 \(e_{ij}\) 是有向的：\(i\in\{0,\ldots,M\}\)、\(j\in\{1,\ldots,M\}\)、\(i\ne j\)。所有关系由冻结候选池生成；调用者不能使用替换的世界端点自行组成查询。

沿用现有 `UnifiedCostConfig` 与 `REQUEST_ENDPOINT_ADJUSTED`，**不包含起点运动时间项**：

\[
\widehat C_{ij}=\frac{w_d\max\{0,\lVert p_i-p_j\rVert-r_s\}}{\max(1,I_j)^\gamma},\quad
C^p_{ij}=\frac{w_d\max\{0,\widetilde L^p_{ij}-r_s\}}{\max(1,I_j)^\gamma}.
\]

其中 \(I_j\) 使用冻结目标前沿的 `frontier_size`，\(\widetilde L^p\) 为规划路径折线长度并包含既定端点补偿。所有参数非负、同一冻结配置且路径有效时，验证 \(\widehat C_{ij}\le C^p_{ij}\)；若违反容差，标为代价模型/数据不一致，不得裁剪数值后假装通过。在线动态情况下，该局部下界验证**不能自动转化为跨时间参考问题的全局下界证明**。

### 2.3 四类用途严格区分

1. **原始诊断结果**：真实 Nav2 Action、路径、代价与错误信息，可保留历史事实，不代表当前可用。
2. **B3 严格快照当前结果**：B3 原有前后 currency 均 `CURRENT` 的 `current_refined_cost`；只表示 B2 **可观察的版本未变**，不是严格地图同源认证。
3. **在线有界近似估计**：经 D-Fix 独立适配检查后允许参与短时在线 DP 的历史/查询代价；必须标明近似身份，**不得回写** B3 `current_refined_cost`。
4. **固定参考代价**：C 阶段在受控一致的固定规划问题上取得的参考数据，用于 D 阶段对照；不能把不同动态地图下的路径拼为同一参考矩阵。

## 3. D0-1：风险在线使用资格

### 3.1 保留既有严格状态

B2 `JointRelationRisk::decision_risk_score` 仍仅在既有严格 `VALID` 语义满足时出现；在当前 `MAP_ASSOCIATION_NOT_VERIFIED` 下可存在 `features.risk_score`，但**禁止**直接填充严格字段或把缺失风险当作 0。

新增独立 `RiskAdmission`（建议枚举名称）：

- `UNAVAILABLE`：缺失/无效或有硬冲突，**不得参加**风险排序；
- `ONLINE_ADMISSIBLE`：满足以下条件，可作为**启发式排序分数**，但仍 `NOT_VERIFIED`；
- `STRICT_VERIFIED`：将来获得可信来源验证后才可进入；当前在线 D-Fix 默认不产生。

**判定为 `ONLINE_ADMISSIBLE` 必须同时满足**：正式候选来源及 batch 有效；双地图与端点 frame、几何兼容；候选与地图消息时差在已有配置上限内；走廊特征 `RiskFeatureStatus::VALID` 且分数有限、落在允许范围；参数及候选身份匹配冻结周期；地图 epoch 和几何没有硬变化；风险依赖的占据图与raw Costmap均具有可追溯接收时间，且从**各自有效数据接收时刻**至风险被实际用于排序的年龄不超过`T_risk`；初始冻结时双地图还必须通过B2捕获与消息时间兼容检查。不能仅以风险计算或冻结发生的时间作为起点，给早已陈旧的原始地图重新计时。接收年龄用同一`steady_clock`计算；ROS消息戳仅按ROS时间语义验证，不能与steady时间直接相减。

**变化后的处理**：若仅 occupancy 内容变化、候选和几何未改变、外部 raw Costmap 内容未变、且风险年龄仍在上限内，可继续把冻结评分当作`ONLINE_ADMISSIBLE`的**短时近似风险**；必须记录“风险地图已更新”标记。若 Costmap 内容变化或其他硬失效，旧风险不可用，需重新冻结计算，不得暗中沿用。风险只用于查询优先级，不承担碰撞安全保证。

风险规则型得分是 \(R_{ij}^{score}\)（例如现有障碍/未知/Costmap 组合评分），**并非**已经校准的概率 \(P(|\Delta_{ij}|>\varepsilon\mid g_{ij})\)。未来 D 阶段可检验风险得分与误差是否相关、是否有排序效用；在没有概率校准证据前不得用“失真概率已经估计”作实证结论。

### 3.2 模式一致性

正常模式要求**当前准备排名的所有符合资格的待查询关系**具有在线可用风险；不满足则整轮（或本轮剩余操作）降为 `SENSITIVITY_ONLY`。不得把缺失风险置零与完整风险混排。模式在同一冻结周期内仅允许降级，不能自行升级；重新冻结后可重新评估。

## 4. D0-2、D0-7：规划代价资格与硬失效

### 4.1 结果分级（与 B3 原有 status 正交）

建议 `CostAdmission`：

| 类别 | B3 状态 / 必要依据 | 在线 DP | 严格认证 |
|---|---|---:|---:|
| `B3_CURRENT` | Nav2合法成功路径，B3前后currency均CURRENT | 是 | **仅凭此不允许** |
| `ONLINE_ESTIMATE` | B3可为STALE，但有完整诊断路径和代价，且通过下述**全部**在线使用条件 | 有条件允许 | 否 |
| `DIAGNOSTIC_ONLY` | 无法通过在线检查但有诊断结果 | 否 | 否 |
| `NO_RESULT` | 路径失败/超时/无合法代价 | 否 | 否 |

注意：`B3_CURRENT`是**查询完成时**通过B3前后currency检查的记录状态，不是永久有效的使用资格，更不是`STRICT_MAP_PROVENANCE_VERIFIED`。其真正参与DP或最终输出前，仍须对当前多维身份、地图变化和年龄重新检查；若仅occupancy更新且满足4.2，可降为`ONLINE_ESTIMATE`；若Costmap或硬约束变化，转为`DIAGNOSTIC_ONLY`。在线模式中即使全部结果曾是`B3_CURRENT`，OI-02未关闭也**不得**输出严格`CERTIFIED`。

### 4.2 `ONLINE_ESTIMATE` 全部必要条件

1. Action `SUCCEEDED` 且 Nav2 错误码 0；路径存在、frame/端点/代价合法，既有统一代价下界检查通过；不能把 `NO_VALID_PATH`、超时、服务器失败等认定为真实不可达。
2. 原请求身份与本轮冻结候选的 session、batch、来源 revision/版本、代表位置及有向边一致，且决策时当前候选身份未改变；禁止凭相同局部节点编号跨 batch 复用。
3. epoch、frame、分辨率、尺寸、原点/方向等地图几何保持兼容；若不能可靠比对，判为不可用。
4. 本地代价参数指纹相同；planner ID、目标定义及影响规划结果的规划器配置未观察到不兼容变化，配置来源必须可追溯；无可靠配置一致性信息时不能静默假定“严格不变”。
5. 在**请求提交、结果到达和实际参与 DP 的时刻**，外部 raw Costmap **未观察到内容版本变化**。只有 occupancy 内容变化可以在本条规则下被容忍。外部 raw Costmap 版本未变仍不证明 Nav2 内部代价地图严格冻结，属于在线近似假设。
6. 从结果完成时刻到本次参与在线 DP 的时间不超过 `T_cost`，且不超过本轮逻辑决策期限。对更早查询结果不得重新置零计时。
7. 没有其他任何“硬失效”维度；只依赖 B2 首个 currency 失败原因不足以完成这项判断。

**读取契约（必须）**：B3的`gate_planner_result_by_currency()`在设置最终`STALE`时，会把其返回的`result.refined_cost`清空，同时将原始有效代价保存在`CurrencyGatedPlannerResult::diagnostic_refined_cost`。D-Fix不能仅从已门控的`PlannerQueryResult.refined_cost`读取`ONLINE_ESTIMATE`；必须从**同一Action、同一冻结身份**的独立诊断值与原始规划成功证据构造`PlannerObservation`，再由4.2全条件审查使用资格。B3的`current_refined_cost`仍不得被回填。

若发现 Costmap 在某条结果**产生后、当前 DP 之前**变化，该结果立即退出在线可用集合，之前输出过的在线 DP 结果需重新检查其输入资格。

### 4.3 硬失效清单

- epoch 重置或显著仿真时钟回跳；
- frame 不匹配，地图几何不兼容或来源缺失；
- 正式候选 session/batch、候选位置、目标身份/节点关系发生不兼容变化；
- 统一代价参数版本/配置或 planner 关键配置改变；
- 对旧结果而言，外部 raw Costmap 内容变化；
- 结果超过在线期限，或查询路径本身无效；
- Action 清理未确认：**禁止继续发送任何新查询**，进入安全终止分支。

**直线胶囊走廊仅用于风险特征；其内外地图变化统计不是 Nav2 路径最优性的充分判据。** D0 第一版不采用“走廊外变化即可复用”策略。

### 4.4 多维使用资格检查：必须新增

现有 `check_joint_snapshot_currency()` 返回**第一个**失效原因（例如先报告 `OCCUPANCY_CONTENT_CHANGED`），无法证明同时没有 Costmap、候选或参数变化。D-Fix 必须使用**完整多维比较**：

`occupancy_changed / raw_cost_changed / epoch_changed / geometry_incompatible / candidate_changed / endpoints_changed / explorer_params_changed / local_params_changed / planner_config_changed / age_expired / result_invalid / source_missing`。

一个或多个维度可以同时为真，保留所有原因。读取地图和候选并非天然原子操作，D-Fix须采用同一可追溯观察版本或前后版本复核（version fencing），证明此次多维结果来自兼容的状态；若观察过程中发生变化且无法获得自洽比较，返回“不确定/不可用”，不可乐观授予资格。不能声称已有B2接口提供了跨所有ROS话题的原子快照。

**保留 B2 原 `check_joint_snapshot_currency()` 行为及 B3 `gate_planner_result_by_currency()` 语义**。新增检查作为 D-Fix 决策适配层，不覆盖B3状态、不让B3独立诊断程序把`STALE`改为`SUCCESS`。

## 5. D0-3：逻辑决策周期、期限与重启

### 5.1 两级身份

- **逻辑决策调用 `decision_id`**：一次“为当前机器人选择下一首目标”的上层任务；其`B_q`、`B_dp`、两阶段已用额度、计算期限和重启次数是**累计**的。
- **冻结周期 `freeze_id`**：逻辑决策内某次固定候选/地图/参数的问题；变更冻结周期必须生成新身份，不能复用旧边代价。
- **关系尝试集合 `attempted_by_freeze`**：用`(freeze_id, source_id, target_id)`或等价完整冻结关系身份索引。重新冻结时新周期的关系尝试状态重新初始化，但**已消耗的全局查询预算和第一阶段额度不能重置**。不同batch里相同数值的`e01`不能被旧`attempted`阻止查询，也不能据此复用旧代价。

推荐流程：获取正式候选/地图 → 验证并冻结 → 初始DP → 两阶段查询 → 更新/降级 → 首目标输出。候选池冻结≠停止地图订阅。

### 5.2 时间与预算（仅联调初值）

| 参数 | 联调初值 | 说明 |
|---|---:|---|
| `B_q` | 5 | 每逻辑决策实际提交Action上限 |
| `B_dp` | 32 | 每逻辑决策额外DP求解工作量上限，需核查现有求解器计数方式 |
| `T_prepare_max` | 30 s | 首次合法联合快照准备的独立有界期限（沿用诊断阶段量级） |
| `T_cycle` | 1.0 s | 首次合法冻结**完成后**开始的决策计算期限，非硬性论文实时性能结论 |
| `T_cost` | 0.5 s | 在线近似代价最长使用年龄 |
| `T_risk` | 0.5 s | 在线风险最长使用年龄 |
| `max_refreezes` | 1 | 每逻辑决策最多额外重新冻结1次 |
| `alpha` | 0.4 | 第一阶段预算上限比例，非优化定值 |

上述时间参数使用 `std::chrono::steady_clock`。ROS/仿真时间只用于消息时间关系、epoch及回跳判定；**不同钟源时间戳不得直接相减**。配置必须可追溯，默认值不等于论文正式参数。

`T_prepare_max`只限制首次合法冻结的等待，超时即以明确准备失败状态退出；不应让1秒计算期限在ROS尚未获得正式候选时自然耗尽。`T_cycle`从**首个合法冻结完成**计时，后续重新冻结的准备时间也计入这同一个`T_cycle`，不重置。两者与清理阶段的墙钟时间分别记录，端到端延迟必须如实报告。`T_cycle`限制**新查询提交和决策计算**，不允许以其为由跳过在途Action取消清理。单次查询deadline必须受本轮剩余期限约束，清理期限可作为受控退出时间单独计算。不得因为决策超时，关闭ROS后留下未确认Action，紧接着新一轮又发送规划请求。

### 5.3 更新—状态转换

| 事件 | 当前冻结周期 | 是否复用旧结果 |
|---|---|---|
| 地图无变化 | 继续 | 依资格使用 |
| 仅 occupancy 内容变化、无其他不兼容 | 继续，标记近似；此前`B3_CURRENT`须重新检查并视条件降级 | 仅符合4.2的结果可进入在线DP |
| raw Costmap 内容变化 | 停止当前精化；可申请重新冻结 | 旧Costmap版本上的代价退出在线集合 |
| 候选/端点身份变化 | 结束冻结周期 | 禁止跨批次复用 |
| epoch/几何/关键参数变化 | 硬失效，重新检查来源 | 旧代价不可用 |
| 风险过期 | 降级 `SENSITIVITY_ONLY` | 不再用旧风险 |
| 近似代价过期 | 从在线混合矩阵撤销 | 回到同一冻结问题的启发式值；重新DP |
| 查询结果STALE但4.2可用 | B3仍记录STALE | D-Fix独立标记ONLINE_ESTIMATE |
| Action清理UNCONFIRMED | 安全停查 | 任何新查询禁止 |

重新冻结时**不得重置** `B_q`、`B_dp`、`T_cycle`或重启计数。最多额外1次；必须取得**新的合法正式候选快照**。未获得新的正式候选且旧候选已硬失效时不能强行发派发目标。

### 5.4 不跨批次缓存

D-Fix 第一版禁止将不同候选 batch 的规划代价合并到同一在线矩阵。若未来做稳定前沿身份追踪，必须另设严格匹配和验证任务；不属于 D0。

## 6. D0-4、D0-5：决策模式、终态与认证隔离

### 6.1 三种运行模式

- `RISK_SENSITIVITY`：当前排序集合风险可用，按风险×敏感性进行第二阶段选择。
- `SENSITIVITY_ONLY`：风险不足但可计算DP及规划查询；不以零代替缺失风险，按敏感性与确定性规则查询。
- `HEURISTIC_ONLY`：无法继续可靠精化但候选与启发式代价仍合法，**从当前冻结问题的`C_lower`重新计算或读取其有效缓存**选首目标，不能把残存`ONLINE_ESTIMATE`混入“仅启发式”结果。

同一冻结周期允许逐级降级，不自动升级；新冻结周期可恢复。若候选/地图已硬失效，**不能**用 `HEURISTIC_ONLY` 规避基本可行性检查。

### 6.2 终态必须分离三个维度

结果包含：

1. **选择状态**：`ONLINE_SELECTED / FALLBACK_SELECTED / STRICT_CERTIFIED / NO_VALID_DECISION / RESTART_REQUIRED / QUERY_CLEANUP_UNCONFIRMED`；
2. **停止原因**：`QUERY_BUDGET_EXHAUSTED / DP_BUDGET_EXHAUSTED / CYCLE_DEADLINE / NO_QUERY_CANDIDATE / HARD_INVALIDATION / ACTION_FAILURE / CERTIFICATION_REACHED / ...`；
3. **证据级别**：`ONLINE_HEURISTIC / B3_OBSERVABLE_CURRENT / FIXED_REFERENCE_VERIFIED` 等，不能混为同一枚举。

当成本矩阵包含`ONLINE_ESTIMATE`，只能输出`ONLINE_SELECTED`或`FALLBACK_SELECTED`，绝不返回严格`CERTIFIED`。`STRICT_CERTIFIED`在 OI-02 未关闭的真实在线环境**默认禁用**，不因B3 `CURRENT`而启用。

### 6.3 严格认证的数学条件

A4 `try_certificate()`可以保留作离线固定问题下的算法基础，但必须在严格前提满足时才允许调用认证分支：候选、端点、规划器配置与地图问题固定；未精化边具有该问题的有效下界；用于上界的关系代价与该问题一致且能够构造有效可行序列；首目标竞争的上下界比较正确。**在线估计不得混入 `verified_costs` 或用于证明上界。**

现有 `CERTIFIED_TIE` 也不得仅凭浮点近似相等或未经严格验证的并列关系触发。比较和 tie-breaking 要与有限视距DP的既定确定性规则一致；严格认证条件不足时标为在线/离线近似选择，不虚构证明。

## 7. D0-3.1：修订后的两阶段预算选择性查询

### 7.1 形式定义

令当前在线混合代价矩阵为 \(C^{work,k}\)，有限视距为 \(K\)，当前DP最优序列为 \(\pi^{(k)}\)，其有向边集合为 \(E(\pi^{(k)})\)。令`attempted_b`表示**当前`freeze_id`下**实际提交的关系集合；它按冻结身份隔离，不得只用跨批次局部节点编号索引。令`online_usable_b`表示**此时、经重新资格检查**具有合格在线代价的关系，不等同于历史上曾`SUCCESS`或B3原始`refined`。全局`N_q`及两阶段已用额度跨重新冻结累计。

待查询关系：

\[
\mathcal U_b^{(k)}=E(\pi_b^{(k)})\setminus(E_{online\_usable,b}^{(k)}\cup E_{attempted,b}).
\]

仅对合法、有限启发式代价、候选身份一致的关系继续查询；不得重复提交同一冻结周期内已attempted边来填补预算。

### 7.2 第一阶段：有限必要性覆盖

预算上限：

\[
B_q^{(1)}=\min\bigl(K,\lceil\alpha B_q\rceil\bigr),\quad 0\le\alpha\le1.
\]

以最初最优序列前部未获得在线可用代价的关系为候选，第一版推荐确定性**序列前部优先**；**同一逻辑决策调用中**第一阶段累计最多提交\(B_q^{(1)}\)次。重新冻结不会再次发放这一额度；若已经耗尽，新的冻结周期直接按剩余总预算进入第二阶段或备用决策。每次获得可用代价后更新在线矩阵并重新检查当前最优序列；如最优序列或首目标变化，可提前转入第二阶段，不必机械查询原序列余边。任何查询仍计入同一 `B_q`。

**重要：**这里“必要性”是**当前最优序列覆盖的启发式优先级**，不是数学意义上所有这些边都必须查询，更不是未查询就必然决策不可靠。

### 7.3 第二阶段：自适应选择性查询

预算剩余（第一阶段未用完的额度可结转）。对更新后的最优序列计算 `\mathcal U^{(k)}`，评估符合预算的单边非负涨价敏感性；正常模式按 \(P_{ij}=R_{ij}^{score} S_{ij}\)及可解释的敏感性状态分层排序，备用模式按敏感性与确定性边编号排序；不把无数据填成0。每次成功更新后重新计算首目标及后续候选；遇到DP/查询预算或期限限制则退出。

若全部敏感性为0或不可分辨，按确定性规则选择尚未attempted、合法的当前序列边，或在预算/收益不足时提前停止，**不能声称“0敏感性=无失真风险”**。

### 7.4 单边扰动性质的正确适用范围

已证明的性质是：固定其他边、仅对一条非当前最优序列边作**非负涨价**，不能削弱当前最优序列的优势。因此在这种**规定的扰动模型**下可把候选重点放在当前最优序列，但不等价于真实动态代价误差一定非负、各边误差独立或不存在替代路径影响。`ONLINE_ESTIMATE`可高估也可低估当下真实规划代价，因此 `S_ij` 是**给定在线矩阵的局部决策影响评分**，不是严格正确率/认证。

### 7.5 早停与两阶段存在性

- 在固定一致的严格参考问题上，如当前最优完整序列所有边拥有有效精化代价，其他关系拥有有效下界，且该序列仍是混合代价下最优，则可推导参考最优性；此时提前停止，**不必强行执行第二阶段**。
- 在在线近似模式，即使所有当前序列边均为`ONLINE_ESTIMATE`，也不触发上述严格认证。
- 第二阶段的独立贡献应由**剩余预算随新DP竞争关系自适应分配**来体现；不能保证其在每轮都触发。D阶段必须与单阶段自适应策略做消融。

### 7.6 预算示例（非正式最优配置）

若 \(K=8, B_q=5, \alpha=0.4\)，则第一阶段提交上限2次，后续最多3次，未用第一阶段额度可结转；不是保证5条边全部查询成功。

## 8. DP工作量、下界与矩阵隔离

### 8.1 三个矩阵不混淆

- `C_lower`：本冻结问题由统一几何公式生成的**不可变启发式矩阵**，只在证明条件齐备时作为严格参考问题的下界；
- `C_work`：当前可用在线代价覆盖 `C_lower` 后的**近似DP工作矩阵**；online估计失效时必须撤销并回退，不在旧矩阵中留下已过期值；
- `C_strict`（可用已严格验证关系矩阵）：仅为满足严格参考问题的认证输入；**不得**写入 `ONLINE_ESTIMATE`。C阶段参考矩阵 `C_ref` 另行建立。

\[
C_{ij}^{work}=\begin{cases}
C_{ij}^{admitted}, & \text{该边此刻具有B3_CURRENT或ONLINE_ESTIMATE资格},\\
\widehat C_{ij}, & \text{其他未确认或失效关系},\\
+\infty, & \text{仅当具备可证明的不可达证据（第一版通常不赋予）}.
\end{cases}
\]

必须维护当前冻结关系的`attempted_by_freeze`、`admitted`、`admission_kind`、`source_identity`、`age`；`NO_VALID_PATH` / timeout / server failure 不等于可证明不可达，不得无条件写 `+∞`。

### 8.2 DP预算口径

每逻辑决策的规划器提交数 \(N_q\le B_q\)。实际发出Action即计1次；`STALE`、失败、超时不退还；查询前拒绝未提交不计数。不同冻结周期共享计数。

首次基准DP求解**单独记录为基础开销**；后续所有实际发生的完整DP求解（查询后首目标重新优化、敏感性扰动重新优化、必要的重新冻结后求解）消耗 \(N_{dp}\le B_{dp}\)。对于可复用缓存的同一输入DP结果不重复计数。必须核查当前 `compute_edge_envelopes()` / `compute_edge_sensitivity()` 的实际计算路线，**不能把“一次排序”简单计成一次DP求解**；计算预算单位、DP调用与缓存命中需在报告中定义清楚，并与论文2.5.2保持一致。

预算不足时缩小敏感性评价范围或进入确定性备用选择，不伪造零敏感性；不同策略比较必须在相同预算口径下进行。

### 8.3 整体决策循环伪代码（契约级；非最终论文伪代码）

下述伪代码仅固定状态和计数语义；DP缓存、查询取消、风险过期降级及端点安全检查的内部实现须遵守前述条款，不得直接照搬为最终实现。

```text
function DecideNextTarget(decision_id, Bq, Bdp, Tprepare, Tcycle):
  nq=0; ndp=0; phase1_used=0; refreezes=0
  context = acquire first valid formal batch + maps within Tprepare
  if context unavailable: return NO_VALID_DECISION(PREPARATION_TIMEOUT)
  cycle_deadline = steady_now() + Tcycle  # starts after first successful acquisition
  while steady_now() < cycle_deadline and refreezes <= max_refreezes:
    freeze_id = freeze(context, candidate/endpoints/maps/params/planner identity)
    attempted_by_freeze[freeze_id] = empty; C_work = immutable C_lower(freeze_id)
    classify risk admission; choose mode (risk+sensitivity / sensitivity / heuristic)
    baseline DP; if no valid exact-K result: exit with explicit status / valid fallback policy
    for phase in [1, 2]:
      while budgets/time allow and a legal unattempted incumbent edge exists:
        if phase==1 and phase1_used >= min(K, ceil(alpha*Bq)): break to phase 2
        recheck full multidimensional current context and admitted costs before DP
        if hard invalidation: break both phases to refreeze branch
        if phase==2: compute/rank sensitivities within remaining Bdp
        choose edge according to phase/mode, submit once via shared B3 Action executor
        nq += 1; if phase==1: phase1_used += 1
        record original B3 status plus independent diagnostic cost
        # B3 STALE may clear gated refined_cost; never read that as diagnostic value
        evaluate online admission; update or revoke C_work; reoptimize within Bdp
        if hard invalidation: break both phases to refreeze branch
    recheck all admitted data age, identity, map/costmap and target before output
    if state valid: return ONLINE_SELECTED / FALLBACK_SELECTED + stop reason + trace
    if unconfirmed Nav2 Action cleanup: return QUERY_CLEANUP_UNCONFIRMED
    if no refreeze allowance or no remaining time: return NO_VALID_DECISION(reason)
    context = acquire a NEW valid formal context within remaining cycle_deadline
    if context unavailable: return NO_VALID_DECISION(reason)
    refreezes += 1  # nq/ndp/phase1_used and cycle_deadline are unchanged
  return NO_VALID_DECISION(CYCLE_DEADLINE)
```

**重要落地边界**：B3独立诊断入口现有“首个 `STALE` 即停止冻结批次”的行为**保留不变**。D-Fix-3 的在线决策管理器必须通过可复用的 B3 Action 执行能力获取完整原始结果，并由上层适配器判断 `ONLINE_ESTIMATE` 后是否继续；不能仅调用现有“必然在STALE结束并`rclcpp::shutdown()`”的独立程序，再假装已经实现在线连续查询。不得复制实现第二套Nav2客户端。

## 9. 推荐接口与模块变更边界

下表是**设计接口**，Codex实现时可保留等价语义并提交接口差异说明。

| 数据/接口 | 最小必要字段 | 责任模块 |
|---|---|---|
| `FrozenDecisionContext` | `decision_id, freeze_id, JointDecisionSnapshot, frozen endpoints, parameter/planner fingerprint, steady start` | D-Fix决策管理器 |
| `FullCurrencyObservation` | occupancy、Costmap、候选session/batch、端点、epoch、几何、参数、规划器、时间等逐项状态；允许多原因 | D-Fix适配层，复用B2版本事实 |
| `RiskAdmissionResult` | `UNAVAILABLE/ONLINE_ADMISSIBLE/STRICT_VERIFIED`, raw feature score, age, reasons | D-Fix适配层 |
| `PlannerObservation` | 原B3状态、Nav2 Action终态/错误码、路径、**独立于已门控`result.refined_cost`的诊断代价**、冻结身份、提交/结束时刻、查询前后版本证据 | B3可复用查询能力 |
| `CostAdmissionResult` | `B3_CURRENT/ONLINE_ESTIMATE/DIAGNOSTIC_ONLY/NO_RESULT`, usable cost optional, age, full reasons | D-Fix适配层 |
| `EdgeDecisionState` | `freeze_id`绑定的attempted、admitted、source/age/admission kind、当前有效代价 | D-Fix决策管理器 |
| `DecisionBudget` | 跨冻结累计的`submitted_q`, `phase1_used`, `dp_solver_count`, `baseline_dp_count`, `refreeze_count`, prepare/cycle deadline | D-Fix决策管理器 |
| `DecisionResult` | selected_first optional、mode、selection_status、stop_reason、evidence_level、cost trace、budgets、source snapshot IDs | D-Fix决策管理器 |

建议最小修改定位：

- **保持** `tag_ch2_cost_model`、现有环境风险特征、B2地图版本/联合快照严格状态、B3 `gate_planner_result_by_currency()` 语义。
- **主要修改** `src/tag_ch2_path_refinement/src/tag_ch2_refinement.cpp`及其对外接口，去除“缺失风险=0”的含义，改成显式资格/模式，使用当前最优序列而非遍历所有有限关系作为第一版查询集合。
- **新增** ROS侧独立适配层及在线只读决策管理节点，封装完整多维currency观察。
- **提取复用** B3已验收的Nav2 Action生命周期执行能力，避免复制异步Action代码。
- **保留** 探索器现有目标派发和立即Stop功能；D-Fix-3只输出建议首目标及审计数据，**绝不主动调用 `NavigateToPose`**。
- **严格认证独立守门**：旧 `try_certificate()` 在没有严格参考问题证据时不可输出认证标签。

## 10. D-Fix三阶段及最低验收

### D-Fix-1：资格与身份适配（先合成、后有限ROS只读）

1. 实现独立 `RiskAdmission`、`CostAdmission`，不改变B2/B3原状态。
2. 实现逐维比较：同时 occupancy+costmap变化不能因B2首先返回occupancy而误判“仅occupancy”；occupancy+candidate变化同理。
3. 验证“只更新occupancy、costmap稳定、同一端点/参数、源地图接收年龄及结果年龄未过期、Nav2路径成功”才能产生`ONLINE_ESTIMATE`；任一硬失效拒绝。
4. 验证风险缺失不等于0；`ONLINE_ESTIMATE`不能进入严格认证矩阵；B3门控后的`STALE`代价只可通过独立诊断字段取得；版本指纹与64位JSON证据保真。
5. 合成测试覆盖查询结束后到DP使用前发生occupancy/Costmap变化、occupancy+候选同时变化、过期、几何变化、候选batch变化、异常Action、无原始诊断代价等关键边界。

### D-Fix-2：两阶段DP决策（合成Oracle验证）

1. 阶段1按冻结最优序列前部覆盖；阶段2以更新后的最优序列自适应风险×敏感性排序；两阶段共享`B_q`。
2. `B_dp`计数与真实DP执行单元一致，次数和缓存可追溯；预算不足明确降级。
3. 测试首目标改变后查询集合更新；重新冻结时同编号边不能继承旧`attempted`，但`B_q/B_dp/phase1_used`必须累计；查询失败不重复试同一冻结关系；单边正向敏感性只在其假设范围内解释。
4. 在线估计年龄到期或Costmap后续变化时从矩阵撤销并重新DP；风险源数据过期则降级；`CERTIFIED`/`CERTIFIED_TIE`必须被非严格数据门控阻断。
5. 比较新实现与固定参考问题上可穷举的微型DP，验证同一候选池、horizon、tie-breaking的结果一致。

### D-Fix-3：真实ROS只读集成

1. 真实正式候选 + occupancy/raw Costmap + Nav2 `ComputePathToPose`，复用单在途/超时/取消清理规则。
2. 输出每次逻辑决策的冻结身份、模式、查询序列、风险/敏感性、各关系数据资格、有效代价、DP结果、预算、选定首目标和停止原因。
3. 同一组运行可观察到占据图变化时仍保持资格检查的正确性；若仍无法形成多个可用查询，应如实报告，不可降低硬门槛凑数。
4. **不发送** `NavigateToPose`；对候选身份、Nav2在途或目标有效性异常不得发新查询；正常Stop流程继续沿用。
5. B3-CLOSEOUT-2统计 P2：区分 `nav2_path_success` 与 `refined_current`；必要时附三条完整历史查询记录，并让地图几何变更时的走廊重叠明确标为 `N/A`；可随证据模块的正常修改补齐，不必重做B3全套实验。

每阶段按既定 GitHub 私有库协作模式：Codex 修改、专测、提交SHA；ChatGPT按GitHub源码审查，未通过不得自动进入下一阶段。证据报告中区分 `SYNTHETIC_TEST`、`REAL_ROS_VERIFIED`、`NOT_VERIFIED`。

## 11. C、D、E阶段验证契约

### 11.1 C：固定地图与完整参考代价

- 固定同一候选池、机器人起点、地图内容、统一代价参数、Nav2规划器配置和端点；验证实际Planner使用的地图是否受控，**不能只看外部map消息不变**。
- 对所有合法有向关系建立 `C_ref`，明示规划失败、不可达和重试规则；通过同一有限视距 DP 求 `a_ref` 和可能的并列参考集合。
- 优先采集5—10个试验固定状态检查数据一致性，再扩样；独立保存配置身份/地图hash/规划器版本、路径代价与时间。
- `C_ref`是**指定Planner/固定问题下的参考结果**，不代表动态环境的绝对真实最优路径，也不意味着完整规划器输出都等价于理论精确最短路。

### 11.2 D：离线决策、风险与预算消融

- 基线：`Heuristic-DP`、`Random`、`Risk-only`、`Sensitivity-only`、`One-stage adaptive`、`Two-stage Ours`，另给 `Full-query reference`（非同预算竞争基线）。
- 相同预算和算法输入；独立报告 `B_q`、`B_dp`、规划器查询时间及DP时间。主要结果：首目标与参考最优集合一致率、参考目标竞争代价差、节省查询比例、决策时间和模式/失效比例。
- 如果参考最优首目标并列，命中任一严格并列目标计为一致；固定tie-breaking并报告并列比例。
- 风险分析：`R_score`与真实代价偏差/超过阈值事件的关系；不可把未经校准得分当成概率。敏感性分析：扰动参数、第一阶段占比`alpha`、时间阈值、预算及候选数量。
- 必须单独比较“双阶段”与“单阶段自适应”，以检验两阶段结构的实际增量；缺乏收益时，应调整论文叙事而不是仅保留有利图表。
- 不得把不同动态地图窗口的路径代价直接合并充当静态参考答案。

### 11.3 E：在线探索对照

- 完成D-Fix只读验证后再讨论目标接管。查询目标与实际派发目标须同一规范化目标；若探索器目标调整，先确定派发端点，再生成对应查询关系，派发前复核身份（OI-06）。
- 比较完成时间、完成率、行驶距离、查询/DP开销、目标切换、STALE与在线估计比例、备用模式触发、决策期限超出比例；多次独立运行并记录失败样本。
- 不以B3里3个同session诊断批次代替在线统计实验；与C/D的固定问题参考指标分开解释。

## 12. 必须修订的论文位置（另行执行，不在D0落库时改稿）

| 章节 | 拟修订内容 | 边界 |
|---|---|---|
| 2.2.3 | 明确 `B_q` 是实际提交查询上限，`B_dp` 是额外DP实际求解预算，逻辑决策重冻不重置；工程墙钟期限另列 | 阈值只是联调初值 |
| 2.3 | 风险规则型分数不直接宣称已校准概率；说明短时在线风险的启发式地位 | 不新增地图一致性创新 |
| 2.4.1 | 区分B3当前规划代价、在线近似规划代价和仅诊断结果；给出来源、资格、撤销规则 | 不改统一代价公式 |
| 2.4.2 | 单边正向涨价敏感性适用范围，当前矩阵与真实动态误差的区别 | 不宣称组合误差均有保证 |
| **2.4.3** | 将“所有必要边优先查询完”改为“有限必要性覆盖 + 自适应二阶段”，明确`alpha`和早停 | **结构性修订**，须随后正式审阅 |
| 2.5.1 | 算法2-1流程、状态/预算更新、正常与备用模式 | 与真正D-Fix接口一致 |
| 2.5.2 | DP实际求解次数、查询与清理耗时、缓存/复用计数一致 | 与实际源码统计核对 |

## 13. 开放项、失败模式与验收决定

### 13.1 仍开放的问题

- `OI-02`：严格地图内容同源与Nav2内部实际Costmap冻结未证明；**第一版在线严认证禁用**，不得据此阻塞整个D-Fix。
- `OI-05`：旧A4缺失风险设0、遍历所有边、决策与DP接口不足；由D-Fix-1/2处理。
- `OI-06`：导航派发端点一致性，E阶段接管前必须解决。
- `OI-07`：低概率取消失败/进程退出在线验证，受控部署时另行补证。
- `OI-08`：风险—偏差、预算收益及正式论文实验仍欠缺；C/D/E补证。
- `OI-09`：同一冻结快照下连续当前有效查询缺乏证据；D-Fix-3检验**在线资格**可行性，不把其当成严格认证成果。
- B3-CLOSEOUT-2 P2统计与轻量证据补正：记录在D-Fix-3证据任务，不另起大规模B3修复项目。

### 13.2 主要失败模式与应对

| 失败模式 | 不可接受做法 | 正确处理 |
|---|---|---|
| 同时occupancy与Costmap变化 | 只看B2首个错误码，误称仅occupancy变化 | 多维比较，Costmap变化使旧代价退出在线矩阵 |
| 候选batch变化但节点编号相同 | 复用先前e01代价 | 身份失效，重新冻结且不重置预算 |
| 近似代价超过时效 | 保留在 `C_work` 中继续优化 | 撤销并回退基础代价，必要时重算DP |
| 风险缺失 | 风险=0参与联合排序 | 整轮降为仅敏感性 |
| Nav2失败或TIMEOUT | 认定边不可达、写入正无穷 | 保留失败与attempted，旧启发式不擅自替换 |
| Action尚未确认结束 | 开始下一条或下一轮规划 | 禁止提交，按B3清理协议退出 |
| 近似DP选择首目标 | 标记 `CERTIFIED` | 仅 `ONLINE_SELECTED`/`FALLBACK_SELECTED` |
| DP敏感性预算不够 | 隐性超额、以0伪造敏感性 | 计数、截断评价或降级 |
| 地图走廊外更新 | 推断路径必然不变 | 仅作诊断，不直接放行 |
| 稳定组Stop后无候选 | 伪造候选以满足测试 | 如实报告；C阶段设计受控固定输入 |

### 13.3 D0签收与后续动作

本契约的**冻结内容**是：严格/在线资格隔离、多维失效判据、短时冻结与有界预算、按`freeze_id`隔离关系状态且跨冻结累计预算、三级降级、首目标认证门控、两阶段查询的预算语义、只读集成边界和C/D/E验证标准。**未冻结**的是：`T_prepare_max/T_cycle/T_cost/T_risk`、`alpha`、`B_q/B_dp`的最终论文取值和在线近似方案的实证有效性。

建议执行次序：

1. ChatGPT完成V1.1技术契约审定，用户选择文档落库；
2. Codex执行**仅文档落库**：从用户提供的审定文件原样复制/提交`TAG_CH2_D0_TECHNICAL_CONTRACT.md`，不得自行改写契约或自动开发代码；
3. ChatGPT核查仓库文档及必要的台账链接；
4. Codex依序执行 `D-Fix-1 → D-Fix-2 → D-Fix-3`，每阶段完成后源码验收；
5. C/D/E分阶段验证科研主张，论文2.4.3及算法2-1按真实实现结果另行修订。

**最终定位**：这是一套有明确假设和可追溯约束的**在线近似决策工程契约**，不构成严格地图同源认证、规划路径最优性证明或风险概率校准成果。它的科学价值必须通过C/D/E证明“相同预算下首目标决策质量确实改善”，而不是凭工程状态机完备性宣称算法有效。
