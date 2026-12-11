# TAG_CH2-E2 Decision-Relevant Currency Dependency Report

状态：`ROUTE_C_EVIDENCE_INSUFFICIENT`。本轮没有修改在线 Currency 放行条件，没有接入在线 Decision，也没有启动真实 ROS。

## 1. 生产调用链结论

`build_joint_decision_snapshot()` 通过 `build_candidate_pool_snapshot()` 建立候选关系和统一访问代价，再对每条 `DirectedAccessRelation` 调用 `compute_corridor_risk()`。后者依次调用 Occupancy 特征和 `compute_navigation_cost_exposure()`；Raw Costmap 通过代价暴露直接进入综合风险评分。因此 Raw-only 变化不能被视为与风险无关。

`SourceAssociationStatus::NOT_VERIFIED` 是当前 Joint Snapshot 的明确结果：候选来源可信并不等价于候选与地图内容具有严格 provenance。调用方不能把候选时间、版本字段或同一 frame 自行升级为严格内容来源证明。

## 2. 依赖矩阵

| 计算对象 | Occupancy | Raw Costmap | Candidate | Planner | 是否可局部重算 |
|---|---|---|---|---|---|
| Candidate Pool | 几何、robot pose、地图边界 | 无直接读取 | 必需；由 `build_candidate_pool_snapshot()` 建立 | 无 | 可重建，但当前历史输入缺失 |
| 统一访问代价 | 地图几何和候选端点 | 无直接读取 | 必需；`build_lower_costs()` | 无 | 仅在候选池和参数身份保持时可复用 |
| 障碍密度特征 | `compute_occupancy_features()` | 无 | 关系端点/走廊 | 无 | 可按关系重算，需完整采样集合 |
| 未知比例特征 | `compute_occupancy_features()` | 无 | 关系端点/走廊 | 无 | 可按关系重算，需完整采样集合 |
| 导航代价暴露 | 几何用于 world→cost 映射 | `ValidatedCostGrid` 实际采样 | 关系端点/走廊 | 无 | 仅当坐标转换、边界和 `Q_ij` 完整可证时 |
| 综合风险评分 | Occupancy 两项 | 导航代价暴露 | 关系端点 | 无 | 可按关系重算；不等于 Decision 可继续 |
| Decision Sensitivity | 依赖当前 `C_work`、horizon、epsilon | 间接：Raw 变化使旧关系/查询资格失效 | Edge 身份 | 无直接路径输入 | 需新的合法矩阵和身份；不能复用旧敏感性 |
| Planner Admission | Currency 和输入身份 | Raw 变化是 hard invalidation | Edge/冻结身份 | Planner 配置、真实 action 结果 | 旧结果不可复用；需重新合法查询或拒绝 |
| Working Matrix | 初始统一代价、已接纳查询 | 间接：旧 query 结果受 Currency 约束 | Edge、freeze identity | 查询结果及 source identity | 需新 Decision 上下文重建，不能原地标 CURRENT |
| Final DP | `C_lower/C_work`、horizon、budget | 间接：上游失效即不得采用旧矩阵 | Candidate pool/Edge | 间接通过查询成本 | 必须在最终 CURRENT 上重新执行或安全拒绝 |

关键实现位置：`tag_ch2_joint_snapshot.cpp:196-228`、`tag_ch2_risk_features.cpp:45-108`、`tag_ch2_cost_features.cpp:95-160`、`tag_ch2_online_admission.cpp:201-240`、`tag_ch2_decision_cycle.cpp:393-433,475-709`。

## 3. 可证明与不可证明的边界

生产函数可以证明：若 Occupancy、几何、候选端点和参数保持，且 Raw 变化集合 `ΔC` 与实际代价采样集合 `Q_ij` 不相交，则该关系的导航代价暴露特征可保持不变。新加入的 C++ 测试验证了这一函数级性质，并验证了命中采样、255 unknown、几何采样约束的行为。

这不证明 Planner 路径不变、不证明未查询竞争关系不变、不证明 Working Matrix 仍有效，也不证明最终 DP 首目标不翻转。因此该条件最多产生 `RISK_FEATURE_INVARIANT_ONLY`，不能产生 `CURRENT` 或 `DECISION_REVALIDATION_ACCEPTED`。

## 4. 74003 证据缺口

74003 的 Decision Trace 和 Raw Pair 没有提供可绑定到 D6–D10 的完整 Candidate Batch、每条关系的端点、当时的 Occupancy 内容和可重建的正式 Joint Snapshot；也没有真实 Planner path 与候选竞争边界的完整联合证据。因此本轮所有历史空间交集均标记 `HISTORICAL_CANDIDATE_NOT_AVAILABLE`，没有用相邻 Decision 候选拼接，也没有虚构空间结果。

唯一最重要的缺口是：**每个 Decision/Freeze 的正式 Candidate Batch 与同一冻结地图快照的内容级绑定，以及对应关系端点。**

最小补采方案：在现有 `build_joint_decision_snapshot()` 输入处记录 Candidate session/batch/source version、端点摘要、Occupancy/Raw Costmap snapshot id/content version/geometry/SHA、Joint Snapshot id 和 freeze identity；在 `admit_cost()`/query trace 记录 Planner query identity、地图身份和终态；在最终 DP 记录 `C_work` revision/digest。字段应挂在既有 Decision/Freeze 证据上，不新增大型 Observer，不改变 Decision 时序。
