# TAG_CH2 Paper-First Algorithm Alignment V1 — Final Report

日期：2026-12-15（Asia/Shanghai）
状态：`IN_PROGRESS（开发中，尚未交付）` — 本地代码、测试和报告已完成；远端之后的四个提交因 GitHub TLS 连接故障尚未核对。

## 1. 交付范围

本任务只执行了论文—算法一致性审查、宿主机 C++ 构建、单元/回归测试和冻结离线反事实分析。没有启动 Gazebo、Explorer、Nav2、真实 `ComputePathToPose`、`NavigateToPose` 或新的科研 Episode；`real_ros_starts=0`、`real_planner_queries=0`、`new_scientific_samples=0`。

论文依据为 `/home/robot/下载/留存/第二章2.1-2.5.docx`，SHA-256：`b016da712dd21d7284ac058dc55f0592c61e33640c4a4f5841f80dfd32f9dae3`。任务合同 SHA-256：`ee46401403dc7f30d69841a8e510abce32c424c08af25b0746a0b28ef692bdf8`。

## 2. 主要修改

- 增加 `UnifiedCostProfile` 和配置验证；新增 `PAPER_ALIGNED_PROFILE`，历史配置不改。
- 保留旧 `LEGACY_TWO_STAGE_OURS_V1` 的 Phase 1 前缀语义，新增 `PAPER_LAYERED_OURS_V2`。
- 新策略按论文三层排序：严格翻转层风险×敏感性；TIED/TIE_ONLY/NO_COMPETITOR 层按风险；NO_FINITE_CRITICAL 层按风险。缺失风险不会伪装成有效零风险。
- 增加 typed `OracleFailureKind`。只有可信明确不可达结果才能在新 Paper policy 下将对应 `C_work` 关系置为 `∞`；timeout、service error、STALE 和未认证失败保留 lower cost，不推导不可达。
- 保持 Legacy 离线历史语义不变，避免回写或改变既有实验结果。
- 现有严格认证代码继续要求 lower-bound premise；未验证 lower bound 不会产生 `CERTIFIED`。

## 3. 阶段提交与恢复点

| 阶段 | 本地提交 | 阶段结果 | 远端核对 |
|---|---|---|---|
| A 只读审查 | `1aa94c3dd9b02a0b724e5558a36da5a03b4bcb79` | 追溯、差距、测试矩阵和静态反事实表 | 已推送并核对 |
| B1 cost profile | `10c6c537cddcd2374abf4c45399bfa1f1d549aff` | profile 身份、验证和 cost/candidate 回归 | 已推送并核对 |
| B2 layered query | `8ac91b0bdf723f0045e1705ad2f5eb7fee151bd4` | L1/L2/L3 风险排序专项测试通过 | 已推送并核对 |
| B3 strategy split | `eec1db9c11dc34e26e9b1b16816db5646d26ba31` | Legacy 与 Paper evaluator 身份分离 | 已推送并核对 |
| B4 typed outcome | `af484b569aa219362f861ecc488d881b4920e166` | trusted/untrusted unreachable 边界和 trace | 已推送并核对 |
| B4 兼容修正 | `1a10b99` | Legacy 语义恢复后历史 800/800 回归通过 | 待网络恢复后推送 |
| D 离线评价 | `dcc14c0` | 312 条新策略/对照离线结果 | 待网络恢复后推送 |
| 报告收尾 | `05dde4a` | 最终报告与交付状态记录 | 待网络恢复后推送 |
| 元数据修订 | `80daeda` | 修正报告 HEAD、阶段数和空白格式 | 待网络恢复后推送 |

分支：`feature/tag-ch2-paper-alignment-v1`。基线：`712f16598de81c6be9f58ec885d49aed869523cf`。本地最后一个已记录收尾提交：`80daeda`。最后一次已确认远端 HEAD：`af484b569aa219362f861ecc488d881b4920e166`。`git push` 连续遭遇 `gnutls_handshake() failed`，因此当前不能诚实标记为远端交付完成，也没有强制推送或修改 `main`。

## 4. 测试矩阵实际结果

- C++ core 构建：`build/tag_ch2_b2_2_3_b_core`，通过。
- CTest：17/17 PASS，包括 cost model、candidate contract、competition、refinement、online decision、query selection、decision cycle、offline evaluator 和 golden tests。
- 论文分层专项：TIED 中间层和 NO_FINITE_CRITICAL 第三层的风险变化均实际改变选择，PASS。
- typed Planner outcome：trusted explicit unreachable 写入 `C_work=∞`；同文字但 `UNTRUSTED_FAILURE` 不写入，PASS。
- 历史回归：第一批 10 Problem × 7 策略/预算/seed，共 800 条，`0 mismatch`，PASS。
- 新离线评价：26 Problem × 3 strategy × 4 budget，共 312 条，PASS；两份历史输出目录未修改。
- Python：审计脚本、离线评价脚本 `py_compile` 通过；Stage A 静态审计输出非空。

## 5. 新离线结果

证据目录：`TAG_CH2_PAPER_ALIGNMENT_V1_20261215/`。

| 策略 | Bq | Decision output | Quality verified | 平均归一化首目标损失 | τ≤5% | 平均查询数 |
|---|---:|---:|---:|---:|---:|---:|
| Legacy | 0 | 26/26 | 13/21 | 0.04583 | 80.95% | 0.000 |
| Paper Layered | 0 | 26/26 | 13/21 | 0.04583 | 80.95% | 0.000 |
| Legacy | 1 | 26/26 | 12/21 | 0.03771 | 71.43% | 1.000 |
| Paper Layered | 1 | 26/26 | 12/24 | 0.04415 | 75.00% | 1.000 |
| Legacy | 3 | 26/26 | 6/21 | 0.06527 | 61.90% | 2.885 |
| Paper Layered | 3 | 26/26 | 15/24 | 0.03326 | 79.17% | 1.962 |
| Legacy | 6 | 26/26 | 12/21 | 0.05287 | 71.43% | 4.808 |
| Paper Layered | 6 | 26/26 | 15/24 | 0.03953 | 75.00% | 2.346 |

这里明确区分：`Decision output available` 只表示选出了首目标；`Quality verified` 表示该首目标与可用合法 reference 的最优首目标集合一致。26 个 Problem 中有 2 个 reference infeasible，因此可验证质量的分母不是始终 26；Full Reference 的 24 个可行 Problem 作为 `REFERENCE_AVAILABLE`，不能把这项结果解释为真实 Planner 证据。

## 6. 对合同问题的直接回答

1. Raw 全图一致性不是普通滚动决策输出的绝对必要条件；它是严格当前地图/严格最优认证的重要前提。身份、候选、端点、占据几何、Planner 配置、查询结果路径和清理证据仍必须保留。
2. `ONLINE_ESTIMATE` 不能被复用为 `B3_CURRENT`。本轮保留正式 Currency 放行条件，没有把 Raw-only 变化自动升级为严格当前性；profile 与 evidence level 必须分开。
3. `PAPER_LAYERED_OURS_V2` 在相同冻结输入下于 Bq=3、6 提高了可验证首目标数量/比例并降低平均损失，但这只是离线反事实结果，不是线上方法优越性证明。
4. 通过 typed outcome 测试，没有接受错误候选身份、错误 Planner 状态、路径不合法、未经资格认证的不可达结果；同文字 `NO_VALID_PATH` 的未认证失败不会排除关系。
5. 论文方法需要使用独立策略身份，不能把 Legacy 两阶段前缀实现改名后冒充最新论文方法；本轮没有修改历史数据，也没有改变论文评价标准。
6. 当前不批准下一步最小在线生产改造。原因是新策略尚未获得真实 ROS Planner/Explorer 端点绑定、实时 Currency 证据和真实运行验证；下一步如需线上实施，必须另行授权正式采样并完成跨仓证据审查。

## 7. 未验证与停止边界

- Explorer 实际派发端点与 Algorithm frozen endpoint 的跨仓运行级一致性未在本任务中验证。
- Raw Costmap 持续更新下的真实 `ONLINE_ESTIMATE` liveness/safety 未重新运行；本任务没有放宽生产 Currency。
- 新策略的结果质量仍依赖冻结离线 reference；不能推导真实地图下严格最优。
- 远端之后的四个提交尚未因网络故障完成 SHA 核对。网络恢复后需推送 `af484b5..80daeda` 之后的本地收尾链，并核对远端最终 SHA；不得改写历史。

任务在此停止，不自动进入真实探索或论文正式实验。
