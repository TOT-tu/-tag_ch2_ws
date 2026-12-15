# TAG_CH2 V3-B Report — Competition-Sensitivity Query Policy

任务：`TAG_CH2-V3-A-C-COMPETITION-SENSITIVITY-DEVELOPMENT`
阶段：`V3-B`
状态：`COMPLETE（阶段提交与远端核对完成）`
日期：2026-12-15（Asia/Shanghai）

## 1. 身份、范围与安全边界

- V2 parent：`15a370dbe28f139d9707dd60c5f2651041986b7d`。
- V3-A recovery point：`dc2b38a5f043be31af3f2740e9bb1fd8ddb6d9fd`，已在远端分支核对。
- 当前分支：`feature/tag-ch2-competition-sensitivity-v3`。
- 本阶段只修改 Algorithm 核心接口、离线 evaluator 投影、测试、CMake 和阶段文档；未修改 `main`、Explorer、Currency 的安全放行条件、V1/V2 历史目录或历史原始数据。
- 未启动 ROS、Gazebo、Nav2、Explorer、Planner Action，也未创建新的科研 Episode。

## 2. 生产策略实现

`COMPETITION_SENSITIVITY_V3` 在正式 `run_decision_cycle()` → `select_next_query()` 路径中使用 V3-A 的同一冻结竞争结构：

1. `INCUMBENT_SENSITIVITY`：对 incumbent-only 与 shared 边计算现有单边敏感性，按严格翻转层、临界扰动量和确定性边序排序。
2. `COMPETITOR_VERIFICATION`：对 competitor-only 边计算固定 competitor 首目标下的 structural importance；只有 baseline 与屏蔽该边后的 fixed-first 代价都有限时才记录有限重要性，否则保持“无有限替代”而不伪造数值。
3. 若优先角色没有合法候选，使用另一角色；两者均无可接纳候选时使用 incumbent 序列的确定性 fallback。
4. 每次合法查询后沿既有 matrix revision、currency、admission 和重新 baseline DP 路径继续；没有把一次旧竞争结构静默用于新矩阵。

V3 base policy 的风险输入保持空集合，正式入口也不调用风险观测。这样验证的是竞争结构与敏感性本身，不是把风险乘积偷偷混入新方法。新增 `V3_RISK_AUGMENTED` 仅作诊断对照；`COMPETITION_ONLY_V3` 与 `V3_INCUMBENT_SENS_ONLY` 是消融身份，均不覆盖正式 V1/V2 身份。

`DpBudgetExecutor` 对 structural importance 使用现有 DP 预算/缓存/截止时间边界，并将该评估计入 `additional_dp_budget_units`；在只剩一个 DP 单元时，V3 不再为后查询结构评估超预算。

## 3. 生产入口证据

新增 `test_tag_ch2_competition_query_policy` 实际调用 query selector 和 DP executor，覆盖：

- 首次 incumbent 角色、随后 competitor 角色及两类候选池；
- base V3 对输入风险 0 与 1 的选择不变，且不输出 risk score；
- `V3_RISK_AUGMENTED` 明确保留风险诊断字段；
- structural importance 的有限替代与无有限替代分支；
- 无 competitor、Bq/Bdp 边界、确定性 fallback 和不超预算。

扩展的 `test_tag_ch2_decision_cycle` 走正式 decision-cycle 入口，断言 V3 trace 中角色、查询数和预算；扩展的 offline evaluator 测试覆盖四个新策略身份、decision mode、唯一查询和预算。

## 4. 历史保护与回归

- 全量 CTest：`19/19 PASS`。
- Experiment2 Python 回归：`16/16 OK`。
- 历史 800 条官方比较器逻辑、但使用本次构建 evaluator 的回放：`record_count=800, mismatch_count=0`。比较了选择结果、状态、损失、查询/Admission、阶段计数、DP 预算、风险状态、fallback、reference first-target 集合、query trace 和 selection trace。
- V2 离线身份对照：冻结 26 Problem × `{TWO_STAGE_OURS, PAPER_LAYERED_OURS_V2}` × `{0,1,3,6}`，共 `208` 条；选择、序列、损失、状态、查询、预算和风险等语义字段 `mismatch_count=0`。
- 对旧输出兼容性补回 `sequence_loss` 字段；其值由生产 reference sequence cost 与最优 reference cost 的差值计算，不改变 V1/V2 选择。

上述回归均为离线重放或合成测试，不是新的真实运行证据。

## 5. 阶段判定

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`。本阶段生产入口、测试和离线 evaluator 均在 Algorithm 仓库内，未引入 ROS 运行依赖。

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`。阶段代码提交为 `766794e7f887d982b32a044fa6549ac329ff84ea`，已普通 push；本地 HEAD、upstream、`git ls-remote` 和 GitHub API 均核对为该 SHA。

本阶段没有证明 V3 在真实机器人上有效，也没有证明新策略优于 V1/V2；V3-C 才进行冻结 26 Problem 的公平离线对照，且不得把离线结果外推为真实 ROS 证据。
