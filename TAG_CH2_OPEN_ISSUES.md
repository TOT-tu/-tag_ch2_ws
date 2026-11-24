# TAG_CH2 Open Issues

本台账仅记录尚未完成、需跨阶段追踪的事项。状态含义：`OPEN` 为尚未解决，`PARTIAL` 为仅完成部分合同或证据，`NEEDS_ONLINE_VALIDATION` 为代码或离线测试完成但尚未真实运行验证，`RESOLVED` 为本仓库已完成的代码问题。

| 编号 | 问题 | 状态 | 计划阶段 | 依据/提交SHA |
|---|---|---|---|---|
| OI-01 | 已在同次真实运行中得到正式候选、占据图和 raw Costmap 的非空联合快照；候选与地图内容仍无严格来源绑定证据。 | OPEN | 后续地图同步/认证阶段 | B2-CLOSEOUT-2（本阶段提交） |
| OI-02 | 严格地图关联可信验证器尚未实现；B3-CLOSEOUT-2新增的内容变化事件记录仍不证明候选、双地图和Nav2内部地图严格同源；D-Fix-1仅提供在线资格，不关闭该问题。 | OPEN | 后续地图同步/认证阶段 | `e737f37`、`4bbdf67`、B2-CLOSEOUT-2、B3-CLOSEOUT-1、B3-CLOSEOUT-2、D-Fix-1 |
| OI-03 | STOP-Fix已在开发 overlay 部署；真实立即 Stop 后观察窗口内没有新的目标派发。 | RESOLVED | 已完成 | explorer `43c2d60`、B2-CLOSEOUT-2 |
| OI-04 | B3查询已实现请求契约、查询前后currency、过期结果隔离、查询预算、服务器/查询/清理期限和严格串行生命周期；B3-CLOSEOUT-1补充了内容派生的冻结本地参数版本，并以非零诊断配置完成一条`CURRENT`真实查询。 | RESOLVED | 已完成 | B3.2、`536e0aa2d49eb0965f279dac9d86ee2f37bfd5c4`、B3-CLOSEOUT-1源码提交 |
| OI-05 | R4已完成真实单边闭环；D-Fix-3.3-C-1已完成同一合法冻结下3条不同真实 Action–Admission–`C_work`–DP 连续闭环。D-Fix-3.3-C-2三次自然窗口均未发生硬失效/实际重冻结（第三次无合法候选冻结）；真实跨冻结闭环仍待后续授权验证。 | OPEN | 后续跨冻结验证阶段 | D-Fix-3.2-C-REAL-VERIFY-R4、D-Fix-3.3-A、D-Fix-3.3-B、D-Fix-3.3-C-1、D-Fix-3.3-C-2 |
| OI-06 | B3.1/B3.3规划查询使用规范化代表位置和冻结关系端点，真实e0j/eij请求已记录；探索器最终`NavigateToPose`派发端点与该查询端点的一致性仍待集成证明。 | OPEN | 决策集成验证 | B1.6、B2.2.3-B、B3.1、`536e0aa2d49eb0965f279dac9d86ee2f37bfd5c4` |
| OI-07 | 正常立即 Stop 的在线验证已完成；取消拒绝、Nav2服务异常和进程退出的最终收敛边界仍缺真实在线证据。 | NEEDS_ONLINE_VALIDATION | 部署/安全验证 | explorer `43c2d60`、B2-CLOSEOUT-2 |
| OI-08 | 统一离线策略评价器及历史M=2技术性评价已建立；该单一小案例不构成风险有效性、策略优势、足量样本或论文统计证据。正式多案例风险分析及策略/消融实验仍未完成。 | OPEN | D1/D2及论文实验阶段 | A1-A4、B3.2、D0-EVAL |
| OI-09 | 历史动态样本中同一冻结两条`CURRENT`未出现；D-Fix-3.3-C-1现已在同一合法冻结下取得3条不同真实 `B3_CURRENT` 查询、3次接纳和3次矩阵更新，且无硬失效。严格地图同源仍由 OI-01/OI-02 跟踪。 | RESOLVED | 已完成 | B3-CLOSEOUT-2、D-Fix-1、D-Fix-3.3-C-1 |

## C4-3 当前遗留问题（唯一状态表）

本表以 `43a0bf0510d8a517a186b6a3c95baaa6c6377505` 为审查锚点，并由 `TAG_CH2-C4-3-C1-CLOSEOUT-1` 更新。每个编号仅在此出现一次；离线修复不等于真实 Pilot 验证。

| 编号 | 当前状态 | 已完成边界 | 剩余验证/计划 |
|---|---|---|---|
| SR-OPEN-1 | RESOLVED | RUN-1 主要逐边原始 Attempt 已归档。 | 无重复导出要求。 |
| SR-OPEN-2 | RESOLVED | 正式入口使用 Python 标准 JSON 序列化。 | C4-3-C2 重做实际部署预检。 |
| SR-OPEN-3 | NEEDS_ONLINE_VALIDATION | 无 ROS 容器已验证独立退出码、删除及删除后查询。 | 实际 Pilot 容器清理复核。 |
| SR-OPEN-4 | RESOLVED | 首次 Graph 确认锁定，追加观察及配置差异拒绝。 | 新真实环境在线复核。 |
| SR-OPEN-5 | RESOLVED | 四类提交状态互斥计数。 | 真实异常样本在线复核。 |
| SR-OPEN-6 | RESOLVED | 生产 PREPARE 控制流及失败门禁已离线执行。 | 实际 Pilot 运行。 |
| SR-OPEN-7 | RESOLVED | Runner 计数在实际调用点增加，QUERY_INTENT 后调用前失败保持 0。 | 真实 M² 运行复核。 |
| A-OPEN-1 | RESOLVED | 完整元数据且无参考的严格 C1 进入 diagnostic registry；不进入 pending。 | 实际新案例接入复核。 |
| A-OPEN-2 | PARTIAL | 新案例选择信任接口、正式来源链和逐口径资格接口已接通。 | C4-3-C2 实际参考/风险接入。 |
| A-OPEN-3 | OPEN | 未改变。 | C4-3-D 真实 M=3/M=4 语义验证。 |
| A-OPEN-4 | NEEDS_ONLINE_VALIDATION | slot/episode/sequence 身份冲突已离线拒绝。 | C4-3-D 多案例真实组装及 requested policies。 |
| A-OPEN-5 | NEEDS_ONLINE_VALIDATION | 冻结摘要、自检、fsync 及原子无覆盖发布已实现。 | C4-3-D/C4-4 真实复验。 |
| B-OPEN-1 | PARTIAL | V2 冻结实际参数；生产读取 Manifest effective_horizon 并核验配置。 | 新 Pilot 实际有效参数核验。 |
| B-OPEN-2 | NEEDS_ONLINE_VALIDATION | 使用 Exporter JSONL 追加行序并双向约束 slot/episode。 | 新 Pilot 真实事件复核。 |
| B-OPEN-3 | PARTIAL | 正式尝试、记录、选择及 manifest 的生产发布路径已实现。 | 尚未生成正式 Pilot 文件。 |
| CP-OPEN-1 | RESOLVED | 通用 `target_problem_obtained` 和四类最终状态替代历史 M=3 字段。 | 无。 |
| CP-OPEN-2 | PARTIAL | episode 登记、事件解析、强元数据、选择和冻结已接通。 | C4-3-C2 真实采集闭环。 |
| CP-OPEN-3 | PARTIAL | 正式入口连接既有 C3 runner，并有参考/L3/风险条件编排。 | 参考工具链后续授权执行。 |
| PA-OPEN-1 | PARTIAL | Planner/raw Costmap就绪恢复已验证。 | Explorer恢复任务继续核查完整导航就绪。 |
| PA-OPEN-2 | PARTIAL | 已记录实际配置，但episode安全资格尚未完全绑定。 | 后续采集恢复。 |
| PA-OPEN-3 | PARTIAL | 严格C1读取存在，正式真实冻结及源文件独立复验尚未接通。 | 新正式pilot前。 |
| PA-OPEN-4 | PARTIAL | Exporter显式窗口已真实验证；R12机制仅有支持性证据。 | 修复异常最终分类，并重新取得不混入新工程摘要的原始证据。 |
| PA-OPEN-5 | OPEN | Start后候选批次与导航目标仍为0。 | `EXPLORER-READINESS-RECOVERY`核查BT Navigator及候选生成。 |

### C4-3-C2-A pilot execution update (2026-11-24)

PA-T1—PA-T5 passed offline. The first authorized real pilot container reached the pre-start readiness gate but timed out waiting for an ACTIVE planner with raw Costmap; Explorer was not started and later slots were safety-stopped. Selection remains unfrozen (`selected_count=0`), and source-map association remains `NOT_VERIFIED`. Evidence: `TAG_CH2_C4_3_C2_A_PILOT_CAPTURE_AND_FREEZE_REPORT.md` and the external run directory recorded there.

RUN-1 subsequently corrected the historical deployment mismatch and completed all nine bounded episodes. Each episode had one Start and a confirmed Stop, but none exported a formal C1 Problem; selection remains empty and C4-3-C2-B remains unauthorized.

EXPORTER-RECOVERY-AND-SINGLE-VERIFY: `capture_window_start` and normal deadline classification were verified in one real ROS engineering episode, but the R12 root-cause claim is downgraded to `SUPPORTED_FAILURE_MECHANISM`. The committed `exporter_failure_diagnosis.json` mixed a new engineering-run summary into its `r12_original` object, so it cannot independently prove the complete historical R12 mechanism. The original evidence is not rewritten. The engineering episode still received zero candidate batches and produced no Problem or navigation goal; formal pilot capability and dataset admission remain open.

### D0-EVAL update (2026-11-25)

The offline evaluator now provides an edge-addressed fixed-reference replay Oracle, shared query/DP budgets, seven strategies, fixed-first reference decision loss, and deterministic historical M=2 technical evaluation for both risk policies. This is `HISTORICAL_REAL_INPUT_TECHNICAL_EVAL` only: capture metadata remains unresolved, dataset admission remains `NOT_GRANTED`, and no formal thesis statistics are authorized. OI-08 therefore remains open.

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
