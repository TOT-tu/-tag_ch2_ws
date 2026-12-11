# TAG_CH2-E2-75001-FINAL-FRONTIER-DECISION-AND-NAVIGATION-COMPLETION-AUDIT

状态：COMPLETE（已有证据审计完成；缺口按 NOT_VERIFIED 保留）。证据类型：STATIC_REVIEW、EXISTING_REAL_ROS_EVIDENCE_ANALYSIS。没有修改生产源码、Lightweight、DP、代价或导航参数，没有启动 ROS/Bookstore/Action。

## 直接结论

Decision 17 对应最后一个前沿导航 dispatch 10，**合法候选池只有 1 个候选**。它选择内部节点 1，因为这是唯一合法首目标；这不能证明该前沿有很高访问价值，也不能证明访问顺序最优。直接原因分类为 `LAST_REMAINING_CANDIDATE`。

历史形成原因只能给 `FRONTIER_IDENTITY_NOT_VERIFIED`：75001 没有保存完整 Candidate Batch、各候选坐标/簇大小/空间范围和冻结机器人位姿。无法证明最后前沿很早已出现、也无法证明它直到末期才出现。不得把不同 Decision 的 source_index=0 当成同一前沿。

## 固定来源与原件资格

- Algorithm 交付基准/任务开始 HEAD：d545823eef45feee60b119beff0d57e84cf9b2a5；运行源码：eef5fb82be31e2970b41e5d54d00cec9ae3e2388。
- Explorer HEAD/运行源码：710f176b0d9be26884a2e92ab73b613b6922eb30。
- 两仓开始时本地与远端相符，Explorer 干净；Algorithm 只有此前五个无关未跟踪文件，均保留。
- 原件：`/home/robot/TAG_CH2_E2_LIGHTWEIGHT_BOOKSTORE_75001_EVIDENCE/attempt_01`。
- 原归档 SHA-256 实际核对为 `097af1231fedbb346d21a782799086b923a67bfc7565a95aabdaee5b66062d80`。分析器逐一计算原件文件哈希并将实际读取的冻结源码内容哈希写入结果 JSON。
- 只读取本地原件和上述 Git 对象。没有用新运行弥补缺失数据。

## Decision 17 可重建输入/输出

| 字段 | 可验证值/资格 |
|---|---|
| Decision / Session / Freeze | 17 / frontier-explorer-1796974581717497980-1 / 17 |
| Request / 冻结 Batch | 33（decision_17.json 与全部 Currency observation 一致） |
| 派发上下文 Batch | 34（frontier_explorer.log:136） |
| 原配置 M / K | 12 / 8（实际参数 readback PASS） |
| 有效 exact-K / 合法池数 | 1 / 1；池数是生产代码与运行输出联合推导，不是伪造 Candidate 内容 |
| 完整内部访问序列 | `[1]`；0 为机器人节点，1 为唯一候选节点 |
| Candidate source index / request sequence index | 0 / 0（不要与 DP node 1 混同） |
| 决策冻结时精确机器人位姿 | NOT_VERIFIED；未保存该字段 |
| 唯一候选的精确坐标、簇大小 G、收益代理量 | NOT_VERIFIED；完整 Candidate Batch 未保存 |
| 首目标竞争 | 只有一个合法首目标；无次优首目标、无可比较次优代价差 |
| 机器人→候选 lower cost | C(0,1)=1.40005（日志精度） |
| Planner 精化后 working cost | C(0,1)=1.88693；一次合法 Phase 1 查询，B3_CURRENT，被接纳 |
| Planner 提交→完成 | 约 6.108 ms（26780223−20672068 ns） |
| Phase 2 | NO_CANDIDATE；本 Decision 没有执行风险×敏感性竞争，不能借用其它 Decision 的方法参与证据 |
| Final DP | FINAL_DP_RESULT / WORKING / revision=1 / CACHE_HIT；摘要 f2bdf1a66cee7584 |
| 固定首目标的 exact-1 最优代价 | 单关系矩阵下推导为 1.88693；不是额外执行的参考 DP |
| 实际 Nav2 起点/Goal | 约 (-2.01,5.09) → (7.70,10.71)，来自 Nav2 日志两位小数；不是精确冻结输入坐标 |
| Goal UUID | 8759dfed54c0be074571c4c945869527；dispatch=10 |
| 真正返航 | dispatch=11；UUID=5a31ea9adc9be0107521b029cdd26c2e |

合法池数推导链：运行源码 `tag_ch2_decision_ros_bridge.cpp:167–169` 设置 `candidate_count=pool.candidates().size()`、`effective_horizon=min(request.planning_horizon,candidate_count)`；`with_effective_horizon()` 将此值送入 Decision Cycle。实际配置 K=8，trace 的 final_adopted_dp_planning_horizon=1，因此 pool count=1。候选池 top-M=12，不能解释为 top-M 主动只留一个。原始检测前沿数、被位置/来源等验证拒绝的候选数量仍未知。若有效 K=8，则只能推出候选数至少 8；分析器不会将其误写为恰好 8。

## Batch 33 / 34 的来源

这两个编号不能合并。冻结源码 `frontier_explorer_core_candidate_export.cpp:96` 使用 `observation.batch_id = candidate_export_next_batch_id++`；随后的 `core_dispatch.cpp:358` 给策略上下文使用已经递增的 next ID。Node 的 `requestTagCh2Decision()` 则读取已发布 latest batch 的实际 ID，故本次请求/算法记录为 33，而策略完成回调将上下文 ID 34 传到派发日志。

这个生产调用链解释了观测到的编号差异；它不构成“Batch 34 保存了另一套可重建候选”的证据。Node 仍执行结果 Session/Batch、source/sequence、冻结端点和 Cleanup 检查。没有原始消息内容可独立复验整个 Candidate 内容绑定，故保留两个字段，不从这项元数据差异推导错误选点或安全绕过。

## 最后一次导航的真实几何与里程

| 量 | 结果与限制 |
|---|---|
| Nav2 开始导航 | 1796974720.101698562（benchmark.log:646） |
| Explorer 请求取消 | 1796974747.378991749，原因 global costmap cost=97 |
| CANCELED 终态打印 | 1796974747.631894647（frontier_explorer.log:150） |
| 持续墙钟时间 | 27.5302 s（Nav2 begin 到终态打印）；仿真时长约 16.5 s，基于 0.5 s 间隔 Clock anchor，非精确边界事件 |
| 起点→实际 Goal 欧氏距离 | 约 11.2191 m；受坐标日志舍入影响 |
| Planner polyline / Nav2 派发时规划路径长度 | PLANNED_PATH_LENGTH_NOT_VERIFIED；未保存有身份绑定的完整路径与长度，统一代价不能在 G 缺失时反推出路径 |
| 实际行驶里程 | odom 采样积分约 11.8374 m；固定 odom frame、单调接收时间插值，最大样本间隔约 0.275 s，不是地面真值 |
| 最后 Nav2 feedback distance_remaining | 2.7703 m；它是 Action 剩余距离，不能当作取消瞬间的直线距离 |
| 取消瞬间精确机器人→Goal 直线距离 | NOT_VERIFIED；没有同一时刻 map 位姿/TF |
| 邻近时刻参考 | 真正返航开始时 Nav2 记录机器人 (7.70,8.87)，与旧 Goal 相距约 1.84 m；该记录晚约 0.255 s，不能伪称为取消瞬间距离 |

此段确属较长的末期跨区域移动：当时冻结地图包围盒为 15.8×15.2 m，11.219 m 约为其对角线的 51%。这里只使用“当时已建图包围盒”作尺度参照，不假定它等于场景真实面积。真实返航另计算：墙钟约 34.7738 s、odom 积分约 13.0553 m；Episode 边界指标返航里程 13.0588 m，边界时点/插值方法不同，不能混用。

## 前沿历史与不经济回访判断

附 CSV 包含 Decision 1–17 的真实 Request/Freeze/Dispatch 身份、有效视距、内部访问序列、实际被选导航坐标及数据来源；候选坐标、Frontier Size、G、冻结机器人位姿等缺失字段留空并标明 FULL_CANDIDATE_BATCH_NOT_RECORDED。

Decision 9–17 中实际被选导航点为 D9=(4.59,12.21)、D12=(-0.14,12.71)、D15=(-2.77,11.01)、D16=(-1.68,5.06)、D17=(7.70,10.71)；D10/11/13/14 没有最终派发。这不包含任何一轮未被选中的完整候选集合，因此不能用它证明末期 Goal 此前不存在。

可进一步确认空间参考的边界：最终导航点 (7.70,10.71) 位于 D1–D5 保存的冻结地图矩形之外（D3–D5 的上边界约 y=10.35263），D6 起才在保存的地图矩形之内。CSV 单独记录了这个几何包含关系。它排除了“最早几轮已经拥有完全相同世界坐标的合法候选点”的简单说法，但不能排除相邻前沿随建图移动/增长，也不能证明 D6 就首次产生了最终那一簇前沿；仍不授予 FRONTIER_APPEARED_LATE 或严格历史同一性。

在已有 Nav2 开始导航的 map 位姿日志中，D9 的机器人位置 (6.10,9.19) 距最后 Goal 参考点约 2.2069 m，小于最终的 11.2191 m。但这是离散位置到最终空间参考点的几何比较，既不是整条历史轨迹最近距离，也不证明该时刻同一前沿已出现、可达或有合法访问机会；未保存 map→odom TF，不能将 odom 全轨迹直接投到 map 算严格最近距离。

差值约 9.01 m 只能是几何参照，不能声称早访问必定节省 9.01 m，更不能据此给 EARLY_FRONTIER_DEFERRED_BY_ORDERING。最终历史类别为 FRONTIER_IDENTITY_NOT_VERIFIED，可避免低效回访为 NOT_VERIFIED。

## 当前代价、exact-K 与技术选择

冻结 `tag_ch2_cost_model.cpp:52–55` 实现 `wd*max(0,L-rs)/max(1,G)^gamma`；候选构建 `tag_ch2_candidate_contract.cpp:487–489` 以 frontier_size 作为 G。实际 wd=1、rs=1.5、gamma=1。它已经考虑收益，但簇大小并非独立验证的可见未知区域面积/体积；本次没有足够输入证明该代理量造成了最后目标的选择问题。

冻结 `compute_first_target_competition()` 为每个合法 first 计算固定 exact-K 最优代价，然后选最小者；没有“该前沿是否值得继续访问”的停止决策。N=1、K=1 时唯一的 finite first 即被选择。由于缺失 G、备选集合及历史对应关系，无法区分“早期排序推迟”与“晚出现”；也无法证明该前沿无访问价值。

Explorer 已有 `active_goal_visible_reveal_length()` 调用 `compute_visible_reveal_gain()`，在派发目标位置模拟传感器朝向，估计有遮挡约束的可见未知边界长度；可作为未来收益研究的现有基础，但本次未记录该量。它使用长度单位，当前 G 使用簇单元数，不能直接互换。若将其纳入 G，需要明确单位/归一化、重新定义收益代理并独立验证，会影响第二章方法说明和比较范围。现有可见收益/稳定替代机制也不验证距离完成分支的地图揭露，因为近距离完成会先返回；没有地图证据时，不能据此批准方案3或方案4。

优先方案为方案1：NO_ORDERING_CHANGE_JUSTIFIED。方案2/3/4/5 均缺少各自必要的历史机会、真实未知区观测或收益证据，不能直接改排序、收益或完成阈值。

唯一推荐下一阶段：MINIMAL_FROZEN_CANDIDATE_INPUT_AND_IDENTITY_EVIDENCE_CLOSEOUT——先做轻量冻结输入记录与离线验证，记录 Request/Freeze/Dispatch 身份、机器人位姿、完整合法候选 source/坐标/size、地图版本及小型矩阵；优先使跨 Decision 的前沿对应关系和编号链可复验。复用现有接口，不新增大型观测系统，不在本轮实施或启动新探索。之后才有依据选择排序、收益模型或地图完成判定的研究方向。

## Q1—Q10 直接回答

| 问题 | 审计回答 |
|---|---|
| Q1 为什么选最后 Goal | 唯一合法池候选，exact-1 没有竞争；不是已证明的收益最优或不合理排序 |
| Q2 早期是否已出现 | NOT_VERIFIED；缺少未选候选的坐标/簇区域/身份历史 |
| Q3 是否可避免低效回访 | 长距离移动可观察；可避免回访没有证据 |
| Q4 代价是否考虑收益 | 是，G=Frontier Size 代理，经 max(1,G)^gamma 分母归一；不是已验证的信息可见量 |
| Q5 九次取消原因 | 八次距离完成，最后一次 global Costmap 阻塞；详见导航审查与 11 行 CSV |
| Q6 距离完成是否等于地图完成 | 只能证实源码分支、阈值和生命周期；MAP_REVEAL_NOT_VERIFIED |
| Q7 唯一 ABORTED | 导航 BT 等 ComputePathToPose Goal acknowledgment 超时；深层原因及与 Lightweight 因果关系未证明 |
| Q8 耗尽是否证明全环境探索 | 否；是当前检测/过滤后无合法前沿，不是覆盖率或零未知区域证明 |
| Q9 是否改目标选择 | 本轮不建议；NO_ORDERING_CHANGE_JUSTIFIED |
| Q10 下一步先做什么 | 上述轻量冻结输入及身份链证据补齐；先解决可核查性，不能按主观轨迹直接归因排序/收益/完成策略 |

复现命令、测试、证据缺口和交付门禁见 `TAG_CH2_75001_AUDIT_ACCEPTANCE_MATRIX.md`。本次完成的是审计，不把 75001 改写为正式论文样本。
