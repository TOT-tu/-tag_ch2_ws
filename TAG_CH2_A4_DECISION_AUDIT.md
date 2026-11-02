# A4 决策模块只读审查与最小复现

本文件记录现有决策模块待后续修复的问题。A4未修改该模块，也不以现有CTest通过推断其满足最新版第二章查询策略。

## 严格弱序反例（P0，后续决策集成前处理）

位置：`src/tag_ch2_path_refinement/src/tag_ch2_refinement.cpp` 的 `sort_query_priorities()`。

固定输入：`epsilon=1e-9`。A、B、C的 `tier=1`、`risk=1`、`sensitivity.state=STRICT_FLIP` 相同；其余有关字段为：

|项|edge|primary_score|
|---|---|---|
|A|(0,1)|0.2|
|B|(0,2)|0.2 + 0.75e-9|
|C|(0,3)|0.2 + 1.5e-9|

按当前比较器：

- A与B的主分差不超过epsilon，按edge得到 `A < B`；
- B与C同理，得到 `B < C`；
- C与A的主分差超过epsilon，按主分降序得到 `C < A`。

形成 `A < B < C < A` 环，违反传递性，因而不满足 `stable_sort` 的严格弱序前提。该结论来自逐条件代入，不执行不满足前提的三元素排序。后续应使用明确的严格全序键（例如有限数精确降序加稳定编号），把容差用于决策分组/认证，或制定具有传递性的显式量化分组；不能简单在两两比较中继续使用epsilon。实施时需增加传递性、反对称性和置换一致性测试。

## 风险缺失和关系范围（P0/P1）

`rank_query_candidates()` 遍历 `source=0..M` 和 `target=1..M` 的所有非自环、未attempted且有限代价关系。对没有RiskMap条目的关系，`risk == risks.end() ? 0.0 : risk->second` 将缺失风险置零。RiskMap为 `map<Edge,double>`，不能表达A3.3四种有效性状态。

当前入口没有最优序列参数，也未用当前最优序列筛选待查询关系；`attempted` 表示已尝试，而非完整的已精化状态。三种tier由敏感性状态产生，没有显式的正常/备用查询模式。`run_path_refinement()` 直接取排序首项，不能据此认定已实现最新版策略。

后续需要先定义有状态风险适配、缺失时备用模式，再在当前最优序列上筛选未精化关系。查询预算、认证和DP修改应在单独决策集成任务中进行，不纳入A4。
