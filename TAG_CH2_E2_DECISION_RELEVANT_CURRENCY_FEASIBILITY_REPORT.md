# TAG_CH2-E2 Decision-Relevant Currency Minimal Feasibility

最终状态：`ROUTE_C_EVIDENCE_INSUFFICIENT`

## 1. 本轮结论

Raw Costmap 确实影响风险特征，且生产 C++ 函数支持对单条关系重新计算风险特征；但 74003 缺少将 Raw Pair、候选关系、地图来源和 Planner/Working Matrix 绑定起来的完整证据。因而只能证明风险层的局部可重算，不能证明 Ours 可以减少整个 Decision 的废弃，更不能放行旧 STALE Decision。

本轮没有达到 `ROUTE_C_MINIMAL_FEASIBLE`，也没有证明 `ROUTE_C_NOT_VIABLE_UNDER_CURRENT_CONTRACT`。当前唯一合法结论是证据不足。

## 2. T1–T4 生产函数验证

- T1：Raw 变化在实际风险采样集合外，风险状态、采样集合、特征和分数保持一致：PASS。
- T2：Raw 变化命中采样集合，重新调用生产 `compute_corridor_risk()` 得到有效变化，且与完整重算参考一致：PASS。
- T3：255 unknown 和 254 high-cost 被实际采样统计；全 unknown 得到 `NO_VALID_COST`，不当作零风险：PASS。
- T4：风险走廊与 Occupancy 几何不一致时，生产代价采样拒绝：PASS。

这些测试证明的是生产风险函数的局部计算语义，不是在线 Currency 放行测试。

## 3. 决策持续性判定

`RISK_FEATURE_INVARIANT_ONLY`：可以在 `ΔC∩Q_ij=∅` 且所有采样与输入身份完整时成立。

`DECISION_RECOMPUTATION_REQUIRED`：若 `ΔC` 命中 `Q_ij`，必须重算该关系风险，并在新的合法 Decision 上重新执行必要的查询选择、Sensitivity、Working Matrix 和最终 DP；旧 query、旧 sensitivity、旧 C_work 和旧首目标不能直接复用。

`DECISION_REVALIDATION_ACCEPTED`：本轮没有任何历史 Decision 达到此条件。Risk×Sensitivity 只是查询优先级，不是首目标稳定性证书；旧 Planner Path 不受 Raw 变化影响也不能推出新地图下不存在更优替代路径。

相较现有 Input Refresh，Route C 若未来成立，实质增量只能是：在新输入身份下复用已证明不受影响的关系风险，减少风险计算工作；它不能把旧 Freeze 标记 CURRENT，也不能自动保留旧 Planner 结果。当前尚未证明它能减少完整 Decision Refresh 或提高合法 Decision 数量。

## 4. 74003 逐组状态

详见 [空间验证 CSV](TAG_CH2_E2_74003_DECISION_RELEVANCE_ANALYSIS.csv)。D5 是 Raw+Occupancy，不作为 Raw-only 正例；D6–D10 虽为 Raw-only，但均缺少合法历史 Candidate/端点/地图内容级绑定，不能进行空间重建。

## 5. 最小补充证据

下一次 Pilot 只需在既有生产入口增加有界结构化证据：Candidate Batch/端点与 Joint Snapshot 绑定、两张地图的 snapshot/version/geometry/SHA、每条关系的 `Q_ij` 摘要、Planner query identity/终态、`C_work` revision/digest、Final DP 输入 digest。所有记录必须带 Decision/Freeze identity，且不得改变时序或资格。

在补齐前，不应实施决策相关 Currency 放行，不应复用旧 Planner 结果，不应将风险局部重算 PASS 解读为探索连续性 PASS。
