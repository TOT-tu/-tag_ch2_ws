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
| OI-10 | E1原始Level 4运行条件仍未补足；E2-A已将实验模式、清理确认、指标采集与离线资格复核纳入独立入口。应用层Stop和Oracle当前状态已有生产证据接口，正式E2实验仍未启动。 | TRANSFERRED_TO_E2 | E2-B获得授权后执行受控预实验；不得将E1工程验证数据直接纳入论文统计 | TAG_CH2-E1-FINAL-RUNTIME-CLOSEOUT、TAG_CH2-E2-A-EXPERIMENT-READINESS |
| OI-11 | E2运行环境已恢复稳定readiness；一次诊断性技术episode完成8个探索目标、自然无前沿终止、成功返航和安全Stop，并真实验证一次显式BASELINE fallback导航。该运行不属于正式论文统计样本，后续正式多episode实验仍需独立授权。 | PARTIAL | 后续正式E2实验阶段 | `TAG_CH2_E2_RUNTIME_RECOVERY_AND_FULL_EXPLORATION_REPORT.md`、私有证据仓库 `TAG_CH2_E2_RUNTIME_RECOVERY_AND_FULL_EXPLORATION_20261130` |

## C4-3 当前遗留问题（唯一状态表）

本表以 `43a0bf0510d8a517a186b6a3c95baaa6c6377505` 为审查锚点，并由 `TAG_CH2-C4-3-C1-CLOSEOUT-1` 更新。每个编号仅在此出现一次；离线修复不等于真实 Pilot 验证。

| 编号 | 当前状态 | 已完成边界 | 剩余验证/计划 |
|---|---|---|---|
| SR-OPEN-1 | RESOLVED | RUN-1 主要逐边原始 Attempt 已归档。 | 无重复导出要求。 |
| SR-OPEN-2 | RESOLVED | 正式入口使用 Python 标准 JSON 序列化。 | C4-3-C2 重做实际部署预检。 |
| SR-OPEN-3 | RESOLVED | Explorer恢复工程episode已记录进程退出、容器删除及删除后查询失败。 | 正式Pilot仍应按同一清理合同执行。 |
| SR-OPEN-4 | RESOLVED | 首次 Graph 确认锁定，追加观察及配置差异拒绝。 | 新真实环境在线复核。 |
| SR-OPEN-5 | RESOLVED | 四类提交状态互斥计数。 | 真实异常样本在线复核。 |
| SR-OPEN-6 | RESOLVED | 生产 PREPARE 控制流及失败门禁已离线执行。 | 实际 Pilot 运行。 |
| SR-OPEN-7 | RESOLVED | Runner 计数在实际调用点增加，QUERY_INTENT 后调用前失败保持 0。 | 真实 M² 运行复核。 |
| A-OPEN-1 | RESOLVED | 完整元数据且无参考的严格 C1 进入 diagnostic registry；不进入 pending。 | 实际新案例接入复核。 |
| A-OPEN-2 | NEEDS_ONLINE_VALIDATION | 新案例选择信任接口、正式来源链和逐口径资格接口已接通；最终episode资格与三层配置资格已由生产函数离线计算并接入选择。 | C4-3-C2 实际参考/风险接入。 |
| A-OPEN-3 | OPEN | 未改变。 | C4-3-D 真实 M=3/M=4 语义验证。 |
| A-OPEN-4 | NEEDS_ONLINE_VALIDATION | slot/episode/sequence 身份冲突已离线拒绝。 | C4-3-D 多案例真实组装及 requested policies。 |
| A-OPEN-5 | NEEDS_ONLINE_VALIDATION | 冻结摘要、自检、fsync 及原子无覆盖发布已实现。 | C4-3-D/C4-4 真实复验。 |
| B-OPEN-1 | NEEDS_ONLINE_VALIDATION | V2 冻结实际参数；生产读取 Manifest effective_horizon 并核验配置；来源身份与最终三层配置门禁已离线核验。 | 新 Pilot 实际有效参数核验。 |
| B-OPEN-2 | NEEDS_ONLINE_VALIDATION | 工程episode已取得真实非空候选；NP3 中 UNKNOWN 来源被严格拒绝；冻结源码副本与部署revision已独立绑定。 | 需要重新授权正式 Pilot。 |
| B-OPEN-3 | NEEDS_ONLINE_VALIDATION | 原始事件重建、遗漏拒绝、语义篡改拒绝及首槽暂停已离线验证；非空选择仅有 SYNTHETIC_TEST_ONLY 夹具。 | 尚未建立非空正式 Pilot 集合。 |
| CP-OPEN-1 | RESOLVED | 通用 `target_problem_obtained` 和四类最终状态替代历史 M=3 字段。 | 无。 |
| CP-OPEN-2 | NEEDS_ONLINE_VALIDATION | 最终episode资格、正式三层配置、原始来源重建和首槽分段恢复已离线验证；未授予数据集资格。 | 需要新的有效正式Pilot批次。 |
| CP-OPEN-3 | PARTIAL | 正式入口连接既有 C3 runner，并有参考/L3/风险条件编排。 | 参考工具链后续授权执行。 |
| PA-OPEN-1 | RESOLVED | 已真实验证SLAM、Planner、Controller、BT Navigator、双Costmap、NavigateToPose、推进时钟及TF的完整门禁。 | 新正式Pilot复用该门禁。 |
| PA-OPEN-2 | NEEDS_ONLINE_VALIDATION | 工程模式任意合法M已与配置有效性分离并真实取得M=2严格Problem；最终episode资格及三层配置门禁已离线计算。 | 新正式 episode 安全资格尚未真实复核。 |
| PA-OPEN-3 | NEEDS_ONLINE_VALIDATION | 新Pilot唯一选择目录及四文件磁盘独立复验已通过；来源身份、原始事件重建和语义篡改拒绝已离线验证。 | 需重新授权正式 Pilot 并取得真实批次证据。 |
| PA-OPEN-4 | NEEDS_ONLINE_VALIDATION | Exporter显式窗口及`EXPORT_LIMIT_REACHED`正常终止已真实验证；来源错误、异常终止、最终episode资格和首槽安全停止均有离线回归；历史R12机制仍仅有支持性证据。 | 新正式Pilot复核异常边界；不改写R12原始证据。 |
| PA-OPEN-5 | RESOLVED | 历史零候选根因定位为Gazebo GUI崩溃后旧门禁误放行；恢复部署后真实取得非空候选、1个已接受导航目标及3个严格C1 Problem。 | 无；正式采集另行授权。 |

### C4-3-C2-A pilot execution update (2026-11-24)

PA-T1—PA-T5 passed offline. The first authorized real pilot container reached the pre-start readiness gate but timed out waiting for an ACTIVE planner with raw Costmap; Explorer was not started and later slots were safety-stopped. Selection remains unfrozen (`selected_count=0`), and source-map association remains `NOT_VERIFIED`. Evidence: `TAG_CH2_C4_3_C2_A_PILOT_CAPTURE_AND_FREEZE_REPORT.md` and the external run directory recorded there.

RUN-1 subsequently corrected the historical deployment mismatch and completed all nine bounded episodes. Each episode had one Start and a confirmed Stop, but none exported a formal C1 Problem; selection remains empty and C4-3-C2-B remains unauthorized.

EXPORTER-RECOVERY-AND-SINGLE-VERIFY: `capture_window_start` and normal deadline classification were verified in one real ROS engineering episode, but the R12 root-cause claim is downgraded to `SUPPORTED_FAILURE_MECHANISM`. The committed `exporter_failure_diagnosis.json` mixed a new engineering-run summary into its `r12_original` object, so it cannot independently prove the complete historical R12 mechanism. The original evidence is not rewritten. The engineering episode still received zero candidate batches and produced no Problem or navigation goal; formal pilot capability and dataset admission remain open.

SOURCE-IDENTITY-AND-CAPTURE-GATE-CLOSEOUT (2026-11-26): NP3 was independently diagnosed as a build-source identity failure: the Explorer source was supplied through a symlink without `.git`, so CMake embedded `UNKNOWN`; the allow-list correctly rejected all 27 candidate batches. The runner now validates checkout/build/node-library identity before deployment, rejects a mismatching candidate batch at the earliest safe callback point, and refuses continuation after a safety failure. The exporter’s distinct-batch sampling transition is covered by a production C++ state component and CTest. A cold-start Jazzy deployment built from a copied checkout containing `.git` observed the audited Explorer revision. These are offline/deployment-preflight results only; no new formal Pilot or dataset admission was performed.

FIRST-SLOT-GATE-PATCH-1 (2026-11-26): GPT审查指出上一轮报告的 `ACCEPTANCE_EVIDENCE_INTEGRITY=FAIL`，原因包括runtime清理路径错误、终止原因合同不一致、metadata覆盖配置资格、最终episode资格默认放行、独立复验可写metadata、resume未实际执行及时钟仅比较首尾值。本轮已建立失败复现和离线生产调用链修复；七项FIX均以 `SYNTHETIC_TEST_ONLY` 通过，真实首槽、正式九slot采集和数据集准入仍未执行，待GPT源码复审。

SIMPLIFIED-CAPTURE-DESIGN (2026-11-26): 原九槽自动化采集路线因研究设计决策暂停，状态为 `SUSPENDED_BY_RESEARCH_DESIGN_DECISION`；不继续 FIRST-SLOT-GATE-PATCH-2、旧首槽或剩余槽入口。新路线改为六个独立单 episode 先导采集，允许 `2<=M<=4`，每 episode 最多一个案例；本轮仅完成设计和历史证据可行性核查，未启动真实环境、未执行参考查询，`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`、`DATASET_ADMISSION=NOT_GRANTED`。旧路线未解决的生产问题不因暂停而标记已修复。

EXPLORER-READINESS-RECOVERY (2026-11-26): the zero-candidate engineering run's original benchmark log confirms a Gazebo GUI segmentation fault followed by required-process shutdown; the old gate nevertheless admitted Start from Planner plus one raw Costmap sample. The production gate now requires stable full Nav2 lifecycle, advancing simulation clock, both Explorer Costmaps, TF, and NavigateToPose server readiness. One authorized recovery environment using the historically successful X11/GPU deployment produced one non-empty M=2 candidate batch, one accepted NavigateToPose goal, and three independently strict-C1-valid Problems before a clean Stop. This was engineering verification only: formal Pilot and dataset admission remain ungranted.

### D0-EVAL formal-experiment closeout items

| 编号 | 当前状态 | 实际问题 | 后续阶段 |
|---|---|---|---|
| DE-OPEN-1 | NEEDS_ONLINE_VALIDATION | 离线生产入口已验证策略可见输入隔离及查询后结果影响；当前数据集组装保留反例和运行证据。 | 仅离线技术验证；仍待GPT审查及后续在线/多案例资格，不授予D1/D2资格 |
| DE-OPEN-2 | NEEDS_ONLINE_VALIDATION | 离线生产入口已验证零预算、低预算、重优化预算及缓存计数边界；当前结果仍属于技术验证。 | 仍待GPT审查及后续实验资格，不授予D1/D2资格 |
| DE-OPEN-3 | NEEDS_ONLINE_VALIDATION | 离线评价器已输出实际DP/敏感性/缓存计数并通过当前专项回归。 | 仍待GPT审查和正式数据实验复核，不授予D1/D2资格 |
| DE-OPEN-4 | NEEDS_ONLINE_VALIDATION | 离线分支已记录DP、Oracle回放及进程耗时；真实Nav2规划时间保持`NOT_MEASURED`。 | 真实在线计时仍未验证 |
| DE-OPEN-5 | PARTIAL | Dataset Manifest、核心案例资格绑定及篡改拒绝已由生产入口验证；V1.1采用两层Manifest，EP04_M7因完整历史部署身份证据不可访问而排除，部分风险案例仍为诊断用途；EP03 M2零/低预算离线回归已复跑。 | 数据集准入仍未授予，待GPT审查 |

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
## 2026-11-26：SINGLE-EPISODE-CAPTURE

简化采样 SE-A 离线门禁通过，但唯一授权真实启动在 benchmark/Explorer 启动前因容器 wrapper 在 `set -u` 下 source Jazzy setup 时 `AMENT_TRACE_SETUP_FILES` 未绑定而阻断；未启动真实环境、未产生候选或 Problem，未重试。状态：`PRE_START_GATE_BLOCKED`；需后续独立授权修正 wrapper 后再运行。

RUN-1：Shell 初始化已修复并通过真实容器预检；正式 runner 在 benchmark 启动前拒绝 `DEPLOYMENT_CONFIGURATION_MISMATCH`。容器内冻结 checkout revision 为空且 Explorer 安装二进制未嵌入期望 revision，故未启动 benchmark/Explorer/Exporter，未产生候选。状态：`PRE_START_GATE_BLOCKED`；不得在本任务内更换部署或重试。

RUNTIME-PREFLIGHT：修正冻结 checkout 挂载路径、项目级 safe.directory 及 node-library revision fallback 后，生产 runner `--deployment-preflight-only` 在 Jazzy 容器内通过；未启动任何 ROS 节点。EP01 仍等待单独授权。

RUN-2：唯一正式容器启动后，benchmark 启动但 Explorer Start 未发生；导航就绪稳定门禁因 `CLOCK_NOT_ADVANCING` 阻断，TF/NavigateToPose server 亦未就绪。容器已清理，未产生候选或 Problem；不自动重试。

RUN-3（2026-11-26）：完成两次有界正式容器尝试。第一次未发送 Explorer Start，Nav2 lifecycle 在 `planner_server/change_state` 超时，已安全清理；第二次恢复至 `ROS_LOCALHOST_ONLY=0` 后达到完整导航就绪并发送唯一 Explorer Start，实际导出 3 个严格 C1-valid Problem（M=1、5、7），均不满足简化采样范围 `2<=M<=4`，因此 `range_eligible_count=0`、`selected_count=0`。容器、Explorer、Exporter 均已清理，未执行参考查询；正式 Pilot 案例资格与数据集准入仍未授予。证据：`TAG_CH2_C4_3_SINGLE_EPISODE_CAPTURE_RUN_3_REPORT.md` 及外部运行目录。

ROS-RUNTIME-KNOWLEDGE-CONSOLIDATION（2026-11-26）：已将 RUN-3 Attempt 02 的成功环境、部署身份、启动顺序、历史故障与有界恢复规则固化到 `TAG_CH2_ROS_RUNTIME_GUIDE.md`，双仓 `AGENTS.md` 与交付 Skill 已要求真实任务开始时复用该指南。此文档固化不改变未解决边界：preflight/正式参数完整一致性、地图与 Costmap 严格新鲜/同源、最终科研案例自动资格仍未验证；`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`、`DATASET_ADMISSION=NOT_GRANTED`。

SIMPLIFIED-PILOT-REMAINING-EPISODES（2026-11-26）：EP02 初次运行误复用了 EP01 的 `run_id=43002`，该记录保留为身份冲突证据；用户随后明确授权一次重试，重试使用唯一 `run_id=43020`，取得 3 个严格 C1 Problem（M=2、6、7），其中 M=2 范围合格。随后按新的有界恢复授权完成 EP03—EP06（run_id=43003—43006），各取得 3 个严格 C1 Problem；EP03、EP05、EP06 各有 1 个 M=2 范围合格案例，EP04 无范围合格案例。共 6 个计划槽位、7 次实际探索执行（含一次授权重试），所有运行安全清理通过；选中案例仍待 GPT 逐案例审查，未执行参考查询，`DATASET_ADMISSION=NOT_GRANTED`。证据及清单见 `TAG_CH2_C4_3_REMAINING_EPISODES_RECOVERY_AND_RESUME_REPORT.md`。

CASE-REFERENCE-AND-RISK-1（2026-11-26）：EP03 的首个范围合格 Problem 已通过严格预查询资格，完成 4 条有向关系的真实 `ComputePathToPose` 查询、H0 恢复、C3 L3 独立复验，以及 A/B 风险特征导出和独立 C++ 参考审计。A/B 分别获得 `C4_RISK_READY_A/B`，但 `SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`、`DATASET_ADMISSION=NOT_GRANTED` 保持不变；该结果不关闭 DE-OPEN-1—5，也不授予更大案例集资格。证据见 `TAG_CH2_C4_3_CASE_REFERENCE_AND_RISK_1_REPORT.md` 及其 artifacts 目录。

### CASE-REFERENCE-AND-RISK-2 (2026-11-27)

EP03遗留证据已完成离线重核：原报告启发式数值属于REPORT_EXTRACTION_ERROR，原始C1关系、独立欧氏下界、C3参考代价合同均保持有效；未重新查询。EP05、EP06各4条及EP01 M=5的25条ComputePathToPose均已在冻结Controlled Context中完成，L3 `REFERENCE_DATA_VALID`及风险A/B资格仍以各自历史报告为准。EP01_M5 风险导出实际为16条`VALID`、9条`TRUNCATED`，不得写作完整 `C4_RISK_READY`；严格SOURCE_MAP_ASSOCIATION仍为`NOT_VERIFIED`，`DATASET_ADMISSION`仍为`NOT_GRANTED`。

D0-EVAL-CLOSEOUT（2026-11-27）：DE-OPEN-1—5 已通过离线生产评价器的技术验证关闭。证据目录 `TAG_CH2_D0_EVAL_CLOSEOUT_ARTIFACTS/` 保存历史 M=2、EP03、EP06 及 EP01_M5 的结构化输出、输入验证、查询/DP轨迹和SHA-256清单；`scripts/d_eval/d_eval_closeout_checks.py` 实际验证隐藏未查询参考关系隔离、零查询/零DP预算、查询唯一性和计时字段。EP01_M5风险输入为 `PARTIAL_RISK_DIAGNOSTIC_INPUT`，RISK_ONLY 被生产入口明确拒绝；这不是风险数据资格或数据集准入。真实ROS/Nav2时间为 `NOT_MEASURED`，`DATASET_ADMISSION=NOT_GRANTED`，`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`，D1/D2仍未授权。

D0-EVAL-CLOSEOUT-FIX-1（2026-11-27）：针对源码审查补齐实际策略接口隔离、低预算控制流、DpBudgetExecutor计数/计时、案例资格身份绑定和生产风险轨迹字段。FIX-T1—T4及16项纯C++ CTest通过；EP01_M5仍仅为部分风险诊断，`ACTUAL_RISK_DOWNGRADE_OBSERVED=NO`，不因TRUNCATED记录推断生产降级。

C4-RISK-COVERAGE-DIAGNOSTIC（2026-11-27）：对既有21个严格C1 Problem的549条合法有向关系执行Policy A离线C++风险诊断，结果为482 `VALID`、67 `TRUNCATED`、0其他无效、0未执行；独立地图边界判定与C++状态549/549一致。EP01_M5复现16 VALID/9 TRUNCATED，9条均涉及边界外/边界裕量不足的目标5；M=5五个Problem均非完整风险输入，M=6为1/3完整，M=7本批次6/6完整。Costmap覆盖度仅作描述性统计，不改变VALID资格。生产`selection_trace`离线回放实际观察到Phase 2当前候选缺失风险时进入并保持`SENSITIVITY_ONLY`；非候选关系缺失不触发。该诊断不授予`C4_RISK_READY`、`DATASET_ADMISSION`或D1/D2资格；`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`保持不变。证据见`TAG_CH2_C4_RISK_COVERAGE_DIAGNOSTIC_REPORT.md`及其artifacts。

C4-3-CASE-REFERENCE-AND-RISK-3（2026-11-27）：EP04 M7扩展案例已按冻结授权完成唯一49条真实有向`ComputePathToPose`查询，49/49成功、L3 `REFERENCE_DATA_VALID`，批次及容器清理通过。Policy A/B风险导出在生产前置独立数值复验处阻断，错误为`independent numeric mismatch: path_polyline_length_m`；未修改原始查询证据、未放宽规则，A/B资格保持`NOT_RUN`，独立Audit为`BLOCKED`。`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`、`DATASET_ADMISSION=NOT_GRANTED`保持不变。证据见`TAG_CH2_C4_3_CASE_REFERENCE_AND_RISK_3_REPORT.md`及其artifacts。

C4-3-CASE-REFERENCE-AND-RISK-3-FIX-1（2026-11-27）：在不重新执行真实查询的前提下，生产路径代价改为显式顺序binary64累加；EP04 M7 49/49完整L3复验、Policy A/B Worker、独立C++ Audit及风险资格均通过。宿主/容器对保留原始路径未复现旧 mismatch，历史单次触发因此标记`ROOT_CAUSE_NOT_DETERMINED`，未放宽数值合同。通用入口已改为经身份验证的M²预算，风险容器固定digest并保护输出边界，证据导出失败传播为最终FAIL。`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`、`DATASET_ADMISSION=NOT_GRANTED`、`FORMAL_THESIS_STATISTICS=NOT_AUTHORIZED`保持不变；跨批次预算、整批墙钟期限、数据集准入等开放问题仍保留。

C4-3-CASE-REFERENCE-AND-RISK-4（2026-11-28）：EP05 M6 指定 Problem 已在一次受控参考容器中完成36/36次真实 `ComputePathToPose`，31条 `SUCCESS`、5条可信 `NO_VALID_PATH`，全部Action终态和H0恢复通过，未重复、未重试、无NOT_RUN。生产L3入口正确拒绝生成完整有限参考矩阵（`REFERENCE_COSTS_INCOMPLETE`），因此Policy A/B Worker、独立Audit和风险READY均未执行，不授予错误资格。原始失败关系及完整诊断已归档；EP04 M7 FIX-1 派生数据已稳定归档。`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`、`DATASET_ADMISSION=NOT_GRANTED`、`FORMAL_THESIS_STATISTICS=NOT_AUTHORIZED`继续保持。

C4-3-CASE-REFERENCE-AND-RISK-5（2026-11-28）：EP01 RUN3_ATTEMPT_02 M7指定Problem已在一次受控参考环境中完成49/49次真实`ComputePathToPose`，43条`SUCCESS`、6条可信`NO_VALID_PATH`（节点1到其余候选），0重复、0 NOT_RUN、内外清理PASS。生产L3构建器正确拒绝不完整有限矩阵，Policy A/B及独立Audit保持`NOT_RUN_L3_BLOCKED`；这完成了计划内扩展案例的工程执行，但不授予该案例L3或风险READY。CR4遗留门禁已补齐；EP05 M6节点6离线诊断为`SUPPORTED_HYPOTHESIS`而非确定根因；EP04 M7的完整小型Reference/L3/A/B风险文件已补入Git。历史549条风险关系的独立Audit缺口、整体数据集资格、严格地图同源及正式论文统计仍开放，`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`、`DATASET_ADMISSION=NOT_GRANTED`、`FORMAL_THESIS_STATISTICS=NOT_AUTHORIZED`保持不变。

### E2-OURS-FULL-EXPLORATION（2026-11-29）

Ours 在线探索已在真实 bookstore 中完成一次正式 Start（当前算法 SHA `d73f9cb925284290ed1d84a36588cfc5c5337fc2` 的部署身份曾验证通过）。该运行取得 2 次真实路径精化、Admission、工作矩阵更新及成功 NavigateToPose 闭环，但第三次导航机会在 `PREPARATION_TIMEOUT` 后触发 `HARD_INVALIDATION`/`REDECISION_EXHAUSTED`，未取得可信探索完成事件。指标采集器随后发现并修复了 `period_s` 参数读取错误；修复后的独立恢复尝试因 benchmark 进程组残留/时钟跳变和 Nav2 readiness 不稳定未发送第二次 Explorer Start。完整探索状态仍为 `NOT_COMPLETED`，不得据此授予论文统计资格。原始证据保存在外部私有证据仓库/目录；本任务不修改算法安全规则或参数。

### E2-BOUNDED-EXPLORATION-RECOVERY（2026-11-29）

Explorer 已增加有界请求级恢复：可恢复的 Currency/准备失败经过 0.2 s 定时等待后重新生成正式决策，同一导航机会最多 4 次，身份异常、Action 清理未确认及未知失败仍安全阻断。Explorer 生产回归已通过更新后的有界重决策测试。真实恢复运行尚未取得有效 Start：runner 在 Bookstore 启动阶段再次出现进程组/生命周期初始化异常，已安全清理并保留原始日志；R1 初始冻结重捕获、完整恢复在线闭环及完整探索仍未验证。状态：`INCOMPLETE`。
### E2-BOUNDED-EXPLORATION-RECOVERY-CONTINUE-1（2026-11-29）

算法在线节点已加入 timer 驱动的 5 秒 pending 初始准备窗口，Explorer 恢复调度加入统一等待门禁，`capture-pid` 正确保存 PGID；算法提交 `46529ed6fc84ea753a8ae9bd7f83266aff0f5074`，Explorer 提交 `0c6ffa604ea6d58b69156fb8d493ffa8b4c40c55`。attempt_06 在 Jazzy readiness PASS 后发送一次 Explorer Start，完成 6 次决策请求、8 次 Planner 提交、5 次矩阵更新及 2 次成功精化 NavigateToPose；决策 3/4 发生硬失效，决策 5 初始准备超时，随后达到 `EXPLORATION_RECOVERY_EXHAUSTED`。恢复链和导航闭环获得部分真实证据，但未取得可信正常探索完成事件，`FULL_EXPLORATION=NOT_COMPLETED`、`FORMAL_THESIS_STATISTICS=NOT_AUTHORIZED`。T1 专项确定性夹具及覆盖/严格同源仍未完成。证据见外部私有仓库 `TAG_CH2_E2_BOUNDED_EXPLORATION_RECOVERY_CONTINUE_1_20261129` 提交 `91ad580d09e58eb0d4d83fe545d72519c305a155`。
### E2-PRACTICAL-ONLINE-FALLBACK（2026-11-29）

已实现并通过 Debug 离线回归的单次 `BASELINE_FALLBACK` 降级路径：正常精化失败且清理确认后，同一导航机会最多产生一次零查询基准 DP 请求；下一机会恢复正常精化。第一次真实尝试因部署 Explorer 嵌入短 revision 被请求身份门禁拒绝，已安全 Stop；两次修正完整 revision 后的 Bookstore 启动均未在 readiness 窗口内完成，未发送新的 Explorer Start。未观察到真实 fallback 决策、ComputePathToPose 或 NavigateToPose 成功闭环，`FULL_EXPLORATION=NOT_COMPLETED`、`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`、`FORMAL_THESIS_STATISTICS=NOT_AUTHORIZED`保持不变。证据见 `TAG_CH2_E2_PRACTICAL_ONLINE_FALLBACK_REPORT.md` 及私有证据包 `TAG_CH2_E2_PRACTICAL_ONLINE_FALLBACK_20261129`。

### E2-PRACTICAL-ONLINE-FALLBACK-CONTINUE-1（2026-11-30）

### E2-PRACTICAL-ONLINE-FALLBACK-CONTINUE-2（2026-11-30）

完成 raw-only 预提交 currency 传播、baseline 初始资格和 fallback 机会复位修复；Debug 构建、Oracle 25/25、Explorer 控制及 decision-cycle 回归通过。ROS adapter 22/24 通过，两个旧 C4 门禁测试因容器缺少仓库外历史输入失败。真实运行未取得 readiness：GUI 无 X11，server-only 无 GPU lidar/Costmap，headless-rendering 在 OpenGL 场景崩溃。未发送 Explorer Start、ComputePathToPose 或 NavigateToPose。状态保持 `INCOMPLETE`，证据目录：`TAG_CH2_E2_PRACTICAL_ONLINE_FALLBACK_CONTINUE_2_ARTIFACTS`。

完成独立基准 DP 路径、raw-only 资格边界、目标通行性检查及结构化恢复分类修复。三次 Benchmark readiness 均 PASS；两次正式 Explorer Start 均取得真实 NavigateToPose 终态，但未取得 `BASELINE_FALLBACK_SELECTED`。第一次运行暴露 `HARD_INVALIDATION:*` 包装原因未被旧前缀门禁识别；第三次运行进一步确认查询提交前 raw Costmap 变化被归类为 `ACTION_FAILURE:COMPLETED`，已在最终源码中修复。由于本轮 Benchmark 启动上限3次、Explorer Start上限2次均已用尽，未追加重试。`FULL_EXPLORATION=NOT_COMPLETED`、`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`、`FORMAL_THESIS_STATISTICS=NOT_AUTHORIZED`保持不变。原始证据：`/home/robot/TAG_CH2_E2_PRACTICAL_ONLINE_FALLBACK_CONTINUE_1_ARTIFACTS`；阶段报告：`TAG_CH2_E2_PRACTICAL_ONLINE_FALLBACK_CONTINUE_1_REPORT.md`。

### E2-RUNTIME-RECOVERY-AND-FULL-EXPLORATION（2026-11-30）

基于算法 `c01a73c85a5c39e329e2ce49be5aeb48d46d4a34` 和 Explorer `7cbfeb61e448bb085af2dd8f31dc418bbe0f28e1`，历史成功镜像及X11/Bookstore配置恢复稳定readiness。一次Start完成19次真实Planner查询、7个正常精化决策、1个显式零查询BASELINE fallback决策、8个探索导航目标及成功返航；真实fallback目标成功，下一机会恢复精化。Explorer记录`No more frontiers found`和`Returned to start pose`，Stop返回idle且全部导航Action终态，因此`FULL_EXPLORATION=COMPLETED`、`FALLBACK_ONLINE_SUPPORT=VERIFIED`。该结果仍为诊断性技术验证；`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`、`COVERAGE_REFERENCE=NOT_VERIFIED`、`FORMAL_THESIS_STATISTICS=NOT_AUTHORIZED`。证据见阶段报告及私有仓库`TOT-tu/TAG_CH2_E2_RUNTIME_RECOVERY_AND_FULL_EXPLORATION_20261130`。
