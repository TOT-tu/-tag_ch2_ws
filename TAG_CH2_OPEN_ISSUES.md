# TAG_CH2 Open Issues

本台账仅记录尚未完成、需跨阶段追踪的事项。状态含义：`OPEN` 为尚未解决，`NEEDS_ONLINE_VALIDATION` 为代码或离线测试完成但尚未真实运行验证，`RESOLVED` 为本仓库已完成的代码问题。

| 编号 | 问题 | 状态 | 计划阶段 | 依据/提交SHA |
|---|---|---|---|---|
| OI-01 | 已在同次真实运行中得到正式候选、占据图和 raw Costmap 的非空联合快照；候选与地图内容仍无严格来源绑定证据。 | OPEN | 后续地图同步/认证阶段 | B2-CLOSEOUT-2（本阶段提交） |
| OI-02 | 严格地图关联可信验证器尚未实现；B3-CLOSEOUT-2新增的内容变化事件记录仍不证明候选、双地图和Nav2内部地图严格同源；D-Fix-1仅提供在线资格，不关闭该问题。 | OPEN | 后续地图同步/认证阶段 | `e737f37`、`4bbdf67`、B2-CLOSEOUT-2、B3-CLOSEOUT-1、B3-CLOSEOUT-2、D-Fix-1 |
| OI-03 | STOP-Fix已在开发 overlay 部署；真实立即 Stop 后观察窗口内没有新的目标派发。 | RESOLVED | 已完成 | explorer `43c2d60`、B2-CLOSEOUT-2 |
| OI-04 | B3查询已实现请求契约、查询前后currency、过期结果隔离、查询预算、服务器/查询/清理期限和严格串行生命周期；B3-CLOSEOUT-1补充了内容派生的冻结本地参数版本，并以非零诊断配置完成一条`CURRENT`真实查询。 | RESOLVED | 已完成 | B3.2、`536e0aa2d49eb0965f279dac9d86ee2f37bfd5c4`、B3-CLOSEOUT-1源码提交 |
| OI-05 | D-Fix-3.1已把真实正式候选、双地图、D-Fix-1风险资格和多维currency接入D-Fix-2冻结输入，并在bookstore完成只读`C_lower`基准DP；但B3真实查询结果仍未接入DP代价矩阵，旧A4入口问题也未由本阶段处理，真实两阶段查询闭环仍未集成。 | OPEN | 决策模块集成阶段 | `TAG_CH2_A4_DECISION_AUDIT.md`、B3-CLOSEOUT-1（`NOT_INTEGRATED`）、D-Fix-1、D-Fix-2.3-CLOSEOUT-1、D-Fix-3.1 |
| OI-06 | B3.1/B3.3规划查询使用规范化代表位置和冻结关系端点，真实e0j/eij请求已记录；探索器最终`NavigateToPose`派发端点与该查询端点的一致性仍待集成证明。 | OPEN | 决策集成验证 | B1.6、B2.2.3-B、B3.1、`536e0aa2d49eb0965f279dac9d86ee2f37bfd5c4` |
| OI-07 | 正常立即 Stop 的在线验证已完成；取消拒绝、Nav2服务异常和进程退出的最终收敛边界仍缺真实在线证据。 | NEEDS_ONLINE_VALIDATION | 部署/安全验证 | explorer `43c2d60`、B2-CLOSEOUT-2 |
| OI-08 | B3.2、B3.3、B3-CLOSEOUT-1/2已取得少量真实规划代价、`CURRENT`与`STALE`隔离样本；风险—路径代价偏差关系、权重有效性、足量样本和论文对照实验仍未完成。 | OPEN | 论文实验阶段 | A1-A4、B3.2、B3-CLOSEOUT-1、B3-CLOSEOUT-2 |
| OI-09 | B3-CLOSEOUT-2完成3个动态正式批次，但每批仅提交1条且均因occupancy内容变化为`STALE`；同一冻结快照两条`CURRENT`未出现，立即Stop后稳定对照因正式候选流失效不可用；D-Fix-1仅增加诊断/在线资格接口，未补足实验样本。 | OPEN | D0实验设计讨论 | B3-CLOSEOUT-2、D-Fix-1 |

## 已关闭（简要）

| 编号 | 问题 | 状态 | 依据/提交SHA |
|---|---|---|---|
| CI-01 | 独立候选池可由调用方自填版本和文字获得严格`VERIFIED`。 | RESOLVED | `4bbdf67cc39b79f17eac6bc29f20f67e48f617ae` |
| CI-02 | 正式候选批次仅检查参数指纹非零，未绑定实际参数内容。 | RESOLVED | `4bbdf67cc39b79f17eac6bc29f20f67e48f617ae` |
| CI-03 | A4查询优先级比较器的两两epsilon比较不满足严格弱序。 | RESOLVED | `4bbdf67cc39b79f17eac6bc29f20f67e48f617ae` |
| CI-04 | 历史`stop -t 5`被误解为立即Stop；另行发现的立即Stop异步重选漏洞已修复。 | RESOLVED（在线部署仍见OI-03/OI-07） | explorer `43c2d60b926190d615670d38f7d765124f42b037` |
| CI-05 | 非`SUCCEEDED` Action终态可被错误码0误映射为成功。 | RESOLVED | `536e0aa2d49eb0965f279dac9d86ee2f37bfd5c4` |
| CI-06 | 客户端超时先关闭ROS、迟到handle/结果可能逃逸，且未确认清理时缺少单在途门禁。 | RESOLVED | `536e0aa2d49eb0965f279dac9d86ee2f37bfd5c4` |
| CI-07 | Action服务器等待与候选/联合快照准备缺少独立有界期限。 | RESOLVED | `536e0aa2d49eb0965f279dac9d86ee2f37bfd5c4` |
| CI-08 | 候选不变时缺少占据图、raw Costmap内容独立变化及接收版本变化的currency回归。 | RESOLVED | `536e0aa2d49eb0965f279dac9d86ee2f37bfd5c4` |

后续阶段交付时，仅在本台账中更新实际涉及的条目和提交SHA；不要用Git提交成功替代真实ROS或论文实验验证。
