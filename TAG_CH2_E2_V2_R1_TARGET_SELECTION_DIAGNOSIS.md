# TAG_CH2-E2-V2-R1 目标选择诊断

状态：`PARTIAL_COMPLETE_EVIDENCE_LIMITED`

## 可复核的实际选择

Evidence 脚本 `analyze_pilot_v2_r1.py` 从三份原始 `frontier_explorer.log` 解析 dispatch pose、frontier reference、size、UUID、接受时间和终态；`candidate_selection_comparison.csv` 从每个 TAG decision JSON/summary 提取 selected source index、矩阵种类/版本、查询数和 Admission 计数。

P01 的 dispatch 4 是 reference `(-1.08,12.15)`、dispatch `(-1.19,12.21)`、size 35，UUID `a8fc37f520ed390331792b6dce38dfcc`，墙钟执行 303.433 s。P02 dispatch 4/6 的 UUID 分别为 `b8d52f8232c1f522039ee73d464e2f8a` 和 `548510b0dcb5b8a85075123c9ea4e49c`，执行 48.195 s/729.495 s；P03 dispatch 8/10 的 UUID 为 `5fa24a5b2fe4fca179444e56aff486e0` 和 `6a8cd1252c221a4d08a2e0ef8834ef23`，执行 523.773 s/484.264 s。

## P02：为什么没有证明“右上角绿色候选”未被选中

P02 的生产配置是 `M=12,H=4,Bq=0`。summary 中记录 11 个 formal decision、0 Planner submissions、0 matrix updates；其中 3 个 decision 明确 `baseline_fallback=true`。这证明了零查询路径和显式 fallback 的发生，但没有保存用户截图时刻的完整候选 batch、候选世界坐标、过滤前后集合或右上角标记的 candidate/source index。因此以下问题均为 `NOT_RECONSTRUCTIBLE`：

1. 右上角标记是否属于同一批有效 frontier；
2. 它是否进入 TAG Top-M；
3. 它的代价、收益和 DP 排名；
4. 实际选择是否比它更差。

不能用截图颜色、最终地图或当前日志反推这些值。正确结论是：P02 的选择由生产 TAG decision/fallback 链产生，但“右上角候选为何未选”缺少历史候选快照，不能归因于代价模型。

## P03：查询是否改变首目标

P03 的每个 decision trace 保存 `selected_sequence`、`current_first_target`、查询阶段和最终 working/baseline 矩阵身份。可以确认：17 次 Planner submission、15 次 trusted/admitted 统计结果、12 次 matrix update、4 次 baseline fallback、6 次 final-working-matrix decisions。由于 trace 的 baseline 与最终首目标字段并非每次都在同一提交摘要中完整保存，**可严格确认的“首目标改变次数”只能写为 `NOT_DETERMINED_FROM_COMPLETE_RECORD`**；不能以“17次查询/12次更新”代替该计数。

可确认的语义事实：P03 首轮 trace 的工作矩阵被采用（matrix revision 1，selected sequence `[2,1,3]`），其查询过程真实经历 PHASE1/PHASE2、风险评分与 `STRICT_FLIP`；后续至少出现 `POST_QUERY_CURRENCY_CHECK:RECOVERABLE_RAW_COST_CHANGE`，随后进入 baseline fallback。查询并不自动意味着导航目标改善。

## 不能重建的项目

`candidate_selection_comparison.csv` 将有记录的 decision 标为 `EXACT_RECORDED_DECISION`，但候选全集、裁剪前数量、每个候选 gain/cost/validity、次优代价差和截图时刻候选身份标为缺失。不得把该表扩展解释为完整候选排序。

## 建议

下一次离线/在线采集前，应在正式 candidate export 中持久化每次决策的完整候选池、过滤元数据、source index、代表点、gain、validity、baseline DP 序列和 working DP 序列；否则无法回答 P02 视觉候选问题或 Q7 的精确首目标翻转次数。
