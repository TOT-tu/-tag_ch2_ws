# TAG_CH2-E2 Decision-Relevant Currency Implementation Contract V1

状态：`NOT_AUTHORIZED_FOR_IMPLEMENTATION`

本文件只定义补证后的审查边界，不授权当前把决策相关 Currency 接入在线生产路径。

## 必须保持

- 严格 Currency 的 Raw Costmap、Occupancy、Epoch、Geometry、Candidate、参数、Planner、Source 和 Fence 条件不放宽。
- 旧 STALE Planner 结果、旧 Sensitivity、旧 Working Matrix 和旧 Final DP 不得被重新标记 CURRENT。
- 不改变 `Bq=3`、`Bdp=32`、`max_refreezes=0`、Input Refresh 次数/时间、Ours Phase 1/Phase 2 或风险数学定义。
- Risk×Sensitivity 仍只作为查询优先级，不作为首目标不翻转证书。

## 允许的最小方向

仅在补齐内容级证据并通过审查后，研究以下“新 Decision 重建”方向：

1. 在现有 `build_joint_decision_snapshot()` 建立新的 Candidate/Map/Joint Snapshot identity。
2. 对每条关系重新执行生产 `compute_corridor_risk()`；只有 `ΔC∩Q_ij=∅` 且采样集合、几何和来源证据完整时，才可将该关系标记为风险不变。
3. 命中关系必须完整重算，不能按最终分数接近而复用。
4. 所有已查询 Planner 结果重新执行现有 Admission；不能因旧路径未命中变化区域而自动复用。
5. 任何可能影响候选竞争、查询选择、Sensitivity、C_work 或 DP 的情况，必须在新合法上下文中重新计算；最终再次执行 Currency。

## 最小证据字段

每个 Decision/Freeze 必须绑定：Candidate session/batch/source version、端点和候选摘要；Occupancy/Raw Costmap snapshot id、receive/content version、epoch、geometry、SHA；Joint Snapshot id；关系 `Q_ij` 的实际采样索引/坐标摘要；Planner query identity、终态及地图身份；C_work revision/digest；Final DP 输入 matrix kind/revision/digest。

记录应复用既有 Decision Trace、Currency Diagnostic、Planner Admission 和 Final DP 证据，不建立新的大型 Observer，不影响在线回调时序。

## 反例和失败路径

- 历史 Candidate 或端点缺失：`HISTORICAL_CANDIDATE_NOT_AVAILABLE`。
- 坐标转换越界、采样缺失、几何不兼容：`SPATIAL_REVALIDATION_NOT_QUALIFIED`。
- 任何候选、Occupancy、Epoch、参数、Planner 或 Source 身份变化：撤销相关结果。
- 无法证明未查询竞争关系和 DP 首目标稳定：`DECISION_RECOMPUTATION_REQUIRED` 或拒绝。
- 新输入在重建期间再次变化：重新建立新 Decision 或安全拒绝，不复用旧结果。

## 必须通过的生产级反例测试

必须扩展到生产 Online Decision/Admission 路径，覆盖 T5 Candidate identity、T6 stale Planner result、T7 C_work/Final DP invalidation；当前三项为 `NOT_RUN`。只有这些测试和内容级证据通过后，才可另行审查是否进入真实 Pilot。
