# TAG_CH2 Open Issues

本台账仅记录尚未完成、需跨阶段追踪的事项。状态含义：`OPEN` 为尚未解决，`NEEDS_ONLINE_VALIDATION` 为代码或离线测试完成但尚未真实运行验证，`RESOLVED` 为本仓库已完成的代码问题。

| 编号 | 问题 | 状态 | 计划阶段 | 依据/提交SHA |
|---|---|---|---|---|
| OI-01 | 已在同次真实运行中得到正式候选、占据图和 raw Costmap 的非空联合快照；候选与地图内容仍无严格来源绑定证据。 | OPEN | 后续地图同步/认证阶段 | B2-CLOSEOUT-2（本阶段提交） |
| OI-02 | 严格地图关联可信验证器尚未实现；B3-CLOSEOUT-2新增的内容变化事件记录仍不证明候选、双地图和Nav2内部地图严格同源；D-Fix-1仅提供在线资格，不关闭该问题。 | OPEN | 后续地图同步/认证阶段 | `e737f37`、`4bbdf67`、B2-CLOSEOUT-2、B3-CLOSEOUT-1、B3-CLOSEOUT-2、D-Fix-1 |
| OI-03 | STOP-Fix已在开发 overlay 部署；真实立即 Stop 后观察窗口内没有新的目标派发。 | RESOLVED | 已完成 | explorer `43c2d60`、B2-CLOSEOUT-2 |
| OI-04 | B3查询已实现请求契约、查询前后currency、过期结果隔离、查询预算、服务器/查询/清理期限和严格串行生命周期；B3-CLOSEOUT-1补充了内容派生的冻结本地参数版本，并以非零诊断配置完成一条`CURRENT`真实查询。 | RESOLVED | 已完成 | B3.2、`536e0aa2d49eb0965f279dac9d86ee2f37bfd5c4`、B3-CLOSEOUT-1源码提交 |
| OI-05 | R4已完成真实单边闭环；D-Fix-3.3-C-1已完成同一合法冻结下3条不同真实 Action–Admission–`C_work`–DP 连续闭环。D-Fix-3.3-C-2三次自然窗口均未发生硬失效/实际重冻结（第三次无合法候选冻结）；真实跨冻结闭环仍待后续授权验证。 | OPEN | 后续跨冻结验证阶段 | D-Fix-3.2-C-REAL-VERIFY-R4、D-Fix-3.3-A、D-Fix-3.3-B、D-Fix-3.3-C-1、D-Fix-3.3-C-2 |
| OI-06 | B3.1/B3.3规划查询使用规范化代表位置和冻结关系端点，真实e0j/eij请求已记录；探索器最终`NavigateToPose`派发端点与该查询端点的一致性仍待集成证明。 | OPEN | 决策集成验证 | B1.6、B2.2.3-B、B3.1、`536e0aa2d49eb0965f279dac9d86ee2f37bfd5c4` |
| OI-07 | 正常立即 Stop 的在线验证已完成；取消拒绝、Nav2服务异常和进程退出的最终收敛边界仍缺真实在线证据。 | NEEDS_ONLINE_VALIDATION | 部署/安全验证 | explorer `43c2d60`、B2-CLOSEOUT-2 |
| OI-08 | B3.2、B3.3、B3-CLOSEOUT-1/2已取得少量真实规划代价、`CURRENT`与`STALE`隔离样本；风险—路径代价偏差关系、权重有效性、足量样本和论文对照实验仍未完成。 | OPEN | 论文实验阶段 | A1-A4、B3.2、B3-CLOSEOUT-1、B3-CLOSEOUT-2 |
| OI-09 | 历史动态样本中同一冻结两条`CURRENT`未出现；D-Fix-3.3-C-1现已在同一合法冻结下取得3条不同真实 `B3_CURRENT` 查询、3次接纳和3次矩阵更新，且无硬失效。严格地图同源仍由 OI-01/OI-02 跟踪。 | RESOLVED | 已完成 | B3-CLOSEOUT-2、D-Fix-1、D-Fix-3.3-C-1 |

## C4-3-A 遗留问题

以下问题依据 `19d24199f0b6acd5ad1f8d8c3cdbe0ecb265ab43`、`TAG_CH2-C4-3-A-PATCH-2`（`PARTIALLY_ACCEPTED`）登记，均保持 `OPEN`，不代表 C4-3-A 已完全关闭。

| 编号 | 问题 | 状态 | 计划阶段 | 依据/提交SHA |
|---|---|---|---|---|
| A-OPEN-1 | 可信参考缺失但元数据完整的严格 C1 案例仍需进入正式诊断 registry；元数据缺失只能进入 pending。 | OPEN | C4-3-C 正式采集登记接入前 | `19d24199f0b6acd5ad1f8d8c3cdbe0ecb265ab43` |
| A-OPEN-2 | 当前可信目录主要覆盖历史 M=2；需要多案例可信证据、A/B独立资格和固定信任根下的完整绑定。 | OPEN | 新案例参考及风险资格接入前 | `19d24199f0b6acd5ad1f8d8c3cdbe0ecb265ab43` |
| A-OPEN-3 | M=3/M=4 合成规模测试尚未证明真实合法 M² 关系、参考代价和风险 CSV 语义完整一致。 | OPEN | C4-3-D | `19d24199f0b6acd5ad1f8d8c3cdbe0ecb265ab43` |
| A-OPEN-4 | 采集位置冲突、requested_policies 筛选及多案例身份冲突仍需完整生产处理。 | OPEN | C4-3-D | `19d24199f0b6acd5ad1f8d8c3cdbe0ecb265ab43` |
| A-OPEN-5 | 发布前全部来源前后摘要、自检、故障注入及完整持久化边界仍需在真实多案例流程中复验。 | OPEN | C4-3-D；C4-4独立复验 | `19d24199f0b6acd5ad1f8d8c3cdbe0ecb265ab43` |

## C4-3-B 遗留问题

以下问题依据 `62d1647040f8f3311799412ce4f1ce40a588070e`、`TAG_CH2-C4-3-B`（`DESIGN_ACCEPTED / IMPLEMENTATION_OPEN_ISSUES_RETAINED`）登记，均保持 `OPEN`。

| 编号 | 问题 | 状态 | 计划阶段 | 依据/提交SHA |
|---|---|---|---|---|
| B-OPEN-1 | 选择工具尚未核验真实 C1 冻结配置、effective_horizon 与实际环境/算法配置绑定；当前协议使用计划配置 `min(4,M)`。 | OPEN | C4-3-C准备阶段 | `62d1647040f8f3311799412ce4f1ce40a588070e` |
| B-OPEN-2 | 选择工具尚未完整约束 pilot slot、episode、采集序号冲突及环境一致性。 | OPEN | C4-3-C准备阶段 | `62d1647040f8f3311799412ce4f1ce40a588070e` |
| B-OPEN-3 | CLI尚未接入真实采集记录及选择事实不可覆盖发布，尚未生成 capture_attempts、capture_records 和 selection_result。 | OPEN | C4-3-C首次正式采集前 | `62d1647040f8f3311799412ce4f1ce40a588070e` |

## C4-1-C2 RUN-1 / C4-3-C1 收尾问题

依据 `ddac1010be63106a8dc5dcf0b1c17dfed16d9180` 及本阶段 C4-3-C1 提交更新。离线修复不等于真实 Pilot 验证。

| 编号 | 问题 | 状态 | 本阶段处理结果 | 剩余验证/计划阶段 | 依据 |
|---|---|---|---|---|---|
| SR-OPEN-1 | RUN-1 逐边原始 Attempt 证据此前未在 Git 可审查位置。 | RESOLVED（本阶段导出） | 复制 Batch manifest、Ledger、9 条 Attempt 原始文件及 SHA 清单；原始运行目录未改写。 | 后续审查导出完整性 | `TAG_CH2_C4_3_C1_PILOT_CAPTURE_PREPARATION_ARTIFACTS/historical_run1_batch/` |
| SR-OPEN-2 | 历史 deployment_preflight.json 不是合法 JSON。 | RESOLVED（新入口） | 新入口只使用 Python JSON 序列化并在无 ROS 预检中解析；历史原件保留。 | 真实 Pilot 前重新执行部署预检 | `scripts/c4/run_c4_3_pilot_reference_batch.sh` |
| SR-OPEN-3 | 容器清理不能只依据主命令退出码。 | NEEDS_ONLINE_VALIDATION | RUN-1 shell 入口新增实际 `docker inspect` 删除核查和独立状态字段。 | 下一次实际容器运行验证删除状态 | `scripts/c3/run_c4_1_c2_verify_4_service_discovery_fix_run_1.sh` |
| SR-OPEN-4 | Graph 验证器首次确认后追加观察及配置绑定约束不足。 | RESOLVED（离线） | 验证器支持显式分类版本/配置绑定、稳定性重置和确认后超时/追加观察拒绝；历史 37/1819、22/1060、27/1315 回归通过。 | 真实新环境仍需在线验证 | `scripts/c3/c4_1_c2_verify_1_single_action.py` |
| SR-OPEN-5 | Audit 与 Ledger 提交事实冲突时可能误分类为未提交。 | RESOLVED（离线） | Ledger 已观察提交而 Audit 不完整时分类为 `UNKNOWN`，不再默认为 `CONFIRMED_NOT_SUBMITTED`。 | 真实异常运行仍需在线验证 | `scripts/c3/c3_full_m2_diagnostic.py` |
| SR-OPEN-6 | 生产关系统计及正式 PREPARE 控制流覆盖不足。 | RESOLVED（离线） | CP-T1/2 及历史 Graph、提交统计和前置门禁回归使用生产入口完成。 | 新 Pilot 仍需真实采集证据 | 本阶段测试结果 |
| SR-OPEN-7 | runner_invocation_count 混用 Coordinator 调用次数。 | RESOLVED（离线） | `coordinator_run_count=1` 与逐边 `runner_invocation_count=attempt_started_count` 分离。 | 真实 M² 运行复核 | `scripts/c3/c3_c3_full_m2_action.py` |
| B-OPEN-1 | 选择器未绑定真实 C1 effective_horizon/config。 | RESOLVED（离线） | `validate_capture_record()` 读取严格 C1 manifest、关系集合和实际 horizon；新配置绑定协议身份。 | 新 Pilot 实际参数仍需在线核验 | 本阶段提交 |
| B-OPEN-2 | slot/episode/sequence 冲突及环境一致性不足。 | RESOLVED（离线） | 通用 capture 记录校验并拒绝 slot-episode、sequence-Problem 冲突；元数据逐字段绑定。 | 新 Pilot 真实事件顺序仍需在线核验 | 本阶段提交 |
| B-OPEN-3 | 采集记录及选择结果缺少不可覆盖发布。 | RESOLVED（离线） | 新增 `capture_attempts.json`、`capture_records.csv`、`selection_result.json` 原子无覆盖冻结入口。 | 尚未产生正式 Pilot 文件 | 本阶段提交 |

### A/B 资格接入状态补充

| 编号 | 当前状态 | 本阶段结果 | 剩余边界 |
|---|---|---|---|
| A-OPEN-1 | RESOLVED（离线） | 严格 C1、完整 metadata、参考缺失时进入正式诊断 registry；metadata 缺失保持 pending。 | 新 Pilot 实际接入 |
| A-OPEN-2 | NEEDS_ONLINE_VALIDATION | 新案例来源、A/B 独立资格字段和参考入口门禁已准备。 | C4-3-C2 实际参考/风险接入 |
| A-OPEN-3 | OPEN | 未改变；真实 M=3/M=4 参考与风险一致性仍未证明。 | C4-3-D |
| A-OPEN-4 | NEEDS_ONLINE_VALIDATION | 采集身份冲突及 requested policy 接口已覆盖离线场景。 | C4-3-D 多案例真实组装 |
| A-OPEN-5 | NEEDS_ONLINE_VALIDATION | 选择冻结无覆盖发布和摘要清单已准备。 | C4-3-D/C4-4 真实复验 |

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
