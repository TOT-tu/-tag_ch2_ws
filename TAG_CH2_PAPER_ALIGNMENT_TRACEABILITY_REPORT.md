# TAG_CH2 Paper-First Algorithm Alignment V1 — Stage A Traceability Report

日期：2026-12-14（Asia/Shanghai）  
状态：`STAGE_A_COMPLETE; TASK_IN_PROGRESS`

## 1. 审查边界

本阶段是只读审查和离线反事实审计，不修改正式在线放行条件，不启动 Gazebo、Explorer、Nav2 或新的科研 Episode。Algorithm 审查分支为 `feature/tag-ch2-paper-alignment-v1`，基线为 `712f16598de81c6be9f58ec885d49aed869523cf`；基线时本地工作区干净，GitHub `main` 与该 SHA 一致。Explorer 仅核对已登记的 `tag-ch2-dev` 身份 `11bf6c2a542d05c924d1902e1e72588f9932ece2`，未启动或修改。

论文依据是 `/home/robot/下载/留存/第二章2.1-2.5.docx`，SHA-256 为 `b016da712dd21d7284ac058dc55f0592c61e33640c4a4f5841f80dfd32f9dae3`。任务合同 SHA-256 为 `ee46401403dc7f30d69841a8e510abce32c424c08af25b0746a0b28ef692bdf8`。

## 2. 论文—生产代码追溯

| 论文定义 | 当前实现/证据 | Stage A 结论 |
|---|---|---|
| 2.2.2 统一访问代价：距离权重、传感器范围截断和信息增益幂 | `src/tag_ch2_path_refinement/src/tag_ch2_cost_model.cpp:40-54`；候选入口 `tag_ch2_candidate_contract.cpp:487-519`；在线 lower-cost 入口 `tag_ch2_online_decision.cpp` 的 `build_lower_costs` | 公式在核心、候选启发式和在线 lower matrix 中一致；配置身份没有集中成一个可审计 profile，列为后续 B1。 |
| 2.4.2 临界扰动量与敏感性 | `src/tag_ch2_path_refinement/src/tag_ch2_competition.cpp:398-454`，临界量使用 `1/max(delta, epsilon)` | 公式与论文一致；需要专项正例、无竞争者、负值/非有限值等测试，不能仅由源码核对代替。 |
| 2.4.3 三层查询排序：严格翻转层用风险×敏感性，中间层和无有限临界扰动层按风险 | `src/tag_ch2_path_refinement/src/tag_ch2_query_selection.cpp:273-315` | 当前在线选择只在 `RISK_SENSITIVITY` 模式下将 sensitivity score 与风险相乘，L2/L3 的零敏感性候选没有独立风险排序；确认为 `CONFIRMED_BUG`。 |
| 2.4.3 风险缺失不是有效零风险 | `query_selection.cpp:206-220` 在当前入口将任一风险缺失整体降级为 `SENSITIVITY_ONLY`；旧 `tag_ch2_refinement.cpp:178-187` 对缺失风险使用 `0.0` | 两套入口语义不一致，且旧入口无法用零值表达“缺失”。列为 `CONTRACT_MISMATCH`，保留旧身份并为新策略定义版本化语义。 |
| 2.4.1 规划结果与 lower cost 的关系 | `tag_ch2_cost_model.cpp:56-102` 检查端点、路径、lower bound；`tag_ch2_decision_cycle.cpp:630-645` 写入 Working Matrix | 具备局部 lower-bound 检查；需要在 B4 将明确不可达、普通失败、超时、STALE 做成不可混淆的 typed admission。 |
| 2.4.3 规划查询候选域 | `query_selection.cpp:154-179` 只枚举当前 DP 最优序列边；`query_selection.cpp:197-203` 有 `PHASE1_SEQUENCE_PREFIX`；`query_selection.cpp:222-271` 受 DP 预算限制 | 这是旧两阶段前缀策略，不等同于论文分层规则；旧模式必须冻结，新模式单独实现。 |
| Candidate Top-M 与统一代价 | `tag_ch2_candidate_contract.cpp:225-252,487-519` 先按 `heuristic_start_cost` 排序再截断 M | `gain_exponent` 会改变完整排序，冻结 C1 只保存了选后候选和部分计数，无法重建完整新 Top-M；本阶段只做 fixed-pool 反事实，不声称在线 Top-M 已验证。 |
| 风险特征 | `tag_ch2_risk_features.cpp` 的 occupied/unknown/navigation cost 线性组合；历史风险关系文件提供 26 Problem / 910 relation | 已生成 Episode 分组权重探索表；未按单一结果调权，未产生正式数据。 |
| Explorer 目标派发端点 | Algorithm 当前快照能核验 candidate identity、source/target 与 endpoint fence；Explorer 远端源码未作为本地工作区依赖 | 不能仅由 Algorithm 侧断言两端点完全一致，标记 `UNVERIFIED_HYPOTHESIS`；需要后续双仓只读追溯或授权运行证据。 |

## 3. 历史参数和数据保护

- 历史 26 个 Problem、910 条关系、2080 条离线策略记录保持不变；本阶段没有写入历史目录。
- 历史记录中的 `gain_exponent=0`、`sensor_range=0` 与当前在线 launch 观察到的 `gain_exponent=1.0`、`sensor_range=1.5` 不是同一配置身份，结论为 `CONTRACT_MISMATCH`，不能回写历史记录。
- Candidate fixed-pool 反事实表明确标记 `NOT_IDENTIFIABLE_FROM_FROZEN_C1` 的问题不能从冻结 C1 重选完整 Top-M；若需要真实新 Top-M，必须另行授权新的 C1 采样，本任务不执行。
- 离线脚本 `scripts/tag_ch2_paper_alignment_audit.py` 只读取既有 CSV/C1 metadata，生成 `TAG_CH2_PAPER_ALIGNMENT_V1_20261214/` 下的小型表格，不调用 ROS 或 Planner。

## 4. Stage A 发现分类

| ID | 分类 | 发现 | 后续动作 |
|---|---|---|---|
| A-01 | `DESIGN_CHOICE` | 统一代价数学式在核心和两个生产调用路径中一致。 | B1 集中 profile 身份和验证，不改变历史参数。 |
| A-02 | `CONTRACT_MISMATCH` | 历史离线参数与在线 launch 参数身份不同。 | 增加 profile/trace，不重写历史。 |
| A-03 | `UNVERIFIED_HYPOTHESIS` | gain exponent 变化可能改变 Top-M；冻结 C1 不足以证明完整重选。 | 仅固定池反事实；禁止伪造新 Top-M。 |
| A-04 | `CONTRACT_MISMATCH` | 旧 `PHASE1_SEQUENCE_PREFIX` 与论文 2.4.3 分层排序不是同一策略。 | 保留 Legacy，新增 `PAPER_LAYERED_OURS_V2`。 |
| A-05 | `CONFIRMED_BUG` | 当前新式 `select_next_query` 的 L2/L3 未按风险排序。 | B2 实现论文分层排序和专项测试。 |
| A-06 | `CONTRACT_MISMATCH` | 当前入口候选只来自当前最优序列，且没有论文要求的完整回退语义。 | B2/B4 增加显式候选域和可信 lower-bound 边界。 |
| A-07 | `CONTRACT_MISMATCH` | legacy refinement 缺失风险写成 0；online 入口则整体降级，身份不一致。 | 新策略禁止缺失伪装为有效零风险，旧结果不改。 |
| A-08 | `DESIGN_CHOICE` | `1/max(delta,epsilon)` 和状态划分与论文一致。 | C1 增加反例和边界测试。 |
| A-09 | `CONTRACT_MISMATCH` | `EXPLICIT_UNREACHABLE`、TIMEOUT、SERVICE_ERROR、STALE 的类型边界需要在生产 admission 统一。 | B4 typed result qualification。 |
| A-10 | `UNVERIFIED_HYPOTHESIS` | 严格认证是否始终具备冻结地图、Working Matrix 和 endpoint 的完整来源绑定尚待逐入口证明。 | C2 增加 certification gate；无证据不输出严格最优。 |
| A-11 | `UNVERIFIED_HYPOTHESIS` | Algorithm 侧 endpoint identity fence 已存在，但 Explorer 实际派发端点的跨仓一致性尚未直接审计。 | C3 只做证据和诊断，不扩大运行权限。 |

## 5. 测试矩阵（Stage A）

| 测试/证据 | 状态 | 实际证据 |
|---|---|---|
| 论文 docx 公式和章节核对 | `PASS` | 2.2.2、2.4.2、2.4.3；公式页面渲染核对；论文 SHA 见上。 |
| Stage A 静态审计脚本 | `PASS` | 输出 26 Problem、910 relation、8 Episode 分组表，summary 状态为 `STAGE_A_STATIC_AUDIT_COMPLETE`。 |
| fixed-pool gain 反事实 | `PASS` | `TAG_CH2_FIXED_CANDIDATE_GAIN_SCENARIO.csv`，不宣称 Top-M 重选。 |
| Episode 分组风险权重探索 | `PASS` | `TAG_CH2_WEIGHT_EXPLORATION_EPISODE_GROUPED.csv`，仅探索，不选择权重。 |
| 生产代码改动 | `NOT_RUN` | Stage A 明确只读；B1-B4 待执行。 |
| L2/L3 风险排序专项测试 | `NOT_RUN` | B2。 |
| typed unreachable/admission 专项测试 | `NOT_RUN` | B4。 |
| sensitivity 边界和严格认证专项测试 | `NOT_RUN` | C1-C2。 |
| 历史 C++/Python 回归 | `NOT_RUN` | 生产修改后执行；不得由本报告提前声称通过。 |
| 新策略离线评价 | `NOT_RUN` | B3 完成新策略后执行；不产生真实科研数据。 |

## 6. 阶段结论

Stage A 已完成审查和可复现静态表生成，但整体任务仍为 `IN_PROGRESS（开发中，尚未交付）`。当前没有代码—论文修订完成结论，没有新的科研数据，也没有严格最优性或真实机器人有效性结论。下一阶段只在本分支实现集中 profile、版本化查询策略、typed planner outcome 和对应专项测试；旧模式及历史结果必须可回归。

