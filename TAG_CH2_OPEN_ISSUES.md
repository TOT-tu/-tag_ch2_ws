# TAG_CH2 Open Issues

本台账仅记录尚未完成、需跨阶段追踪的事项。状态含义：`OPEN` 为尚未解决，`NEEDS_ONLINE_VALIDATION` 为代码或离线测试完成但尚未真实运行验证，`RESOLVED` 为本仓库已完成的代码问题。

| 编号 | 问题 | 状态 | 计划阶段 | 依据/提交SHA |
|---|---|---|---|---|
| OI-01 | 已在同次真实运行中得到正式候选、占据图和 raw Costmap 的非空联合快照；候选与地图内容仍无严格来源绑定证据。 | OPEN | 后续地图同步/认证阶段 | B2-CLOSEOUT-2（本阶段提交） |
| OI-02 | 严格地图关联可信验证器尚未实现；当前所有自填`VERIFIED`请求均明确拒绝。 | OPEN | 后续地图同步/认证阶段 | `e737f37`、`4bbdf67`、B2-CLOSEOUT-2 |
| OI-03 | STOP-Fix已在开发 overlay 部署；真实立即 Stop 后观察窗口内没有新的目标派发。 | RESOLVED | 已完成 | explorer `43c2d60`、B2-CLOSEOUT-2 |
| OI-04 | B3.1已冻结查询端点、yaw和统一代价契约；B3.2仍需核对实际 Nav2 Action、planner_id、内部代价地图和发送时序，B3.3仍需实时 currency 隔离。 | OPEN | B3.2 / B3.3 | B3.1（本阶段提交） |
| OI-05 | A4旧决策入口仍把缺失风险置零、遍历全部有限关系，且`attempted`/`refined`与当前最优序列和正常/备用模式未完成适配。 | OPEN | 决策模块集成阶段 | `TAG_CH2_A4_DECISION_AUDIT.md` |
| OI-06 | B3.1已固定规划查询使用规范化代表位置和冻结关系端点；最终交给 Nav2 的派发目标与该端点的一致性仍待真实链路证明。 | OPEN | B3.2 / 集成验证 | B1.6、B2.2.3-B、B3.1（本阶段提交） |
| OI-07 | 正常立即 Stop 的在线验证已完成；取消拒绝、Nav2服务异常和进程退出的最终收敛边界仍缺真实在线证据。 | NEEDS_ONLINE_VALIDATION | 部署/安全验证 | explorer `43c2d60`、B2-CLOSEOUT-2 |
| OI-08 | 风险特征与实际路径代价偏差的关系、权重有效性及论文对照实验尚未完成。 | OPEN | 论文实验阶段 | A1-A4仅合成/离线验证 |

## 已关闭（简要）

| 编号 | 问题 | 状态 | 依据/提交SHA |
|---|---|---|---|
| CI-01 | 独立候选池可由调用方自填版本和文字获得严格`VERIFIED`。 | RESOLVED | `4bbdf67cc39b79f17eac6bc29f20f67e48f617ae` |
| CI-02 | 正式候选批次仅检查参数指纹非零，未绑定实际参数内容。 | RESOLVED | `4bbdf67cc39b79f17eac6bc29f20f67e48f617ae` |
| CI-03 | A4查询优先级比较器的两两epsilon比较不满足严格弱序。 | RESOLVED | `4bbdf67cc39b79f17eac6bc29f20f67e48f617ae` |
| CI-04 | 历史`stop -t 5`被误解为立即Stop；另行发现的立即Stop异步重选漏洞已修复。 | RESOLVED（在线部署仍见OI-03/OI-07） | explorer `43c2d60b926190d615670d38f7d765124f42b037` |

后续阶段交付时，仅在本台账中更新实际涉及的条目和提交SHA；不要用Git提交成功替代真实ROS或论文实验验证。
