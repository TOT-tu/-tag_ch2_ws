# TAG_CH2 V3-A Report — First-Target Competition Structure

任务：`TAG_CH2-V3-A-C-COMPETITION-SENSITIVITY-DEVELOPMENT`
阶段：`V3-A`
状态：`COMPLETE（阶段已提交并远端核对）`
日期：2026-12-15（Asia/Shanghai）

## 1. 身份与边界

- V2 parent baseline：`15a370dbe28f139d9707dd60c5f2651041986b7d`。
- 当前开发分支：`feature/tag-ch2-competition-sensitivity-v3`。
- 本阶段只修改 Algorithm 代码、核心测试和阶段文档；没有修改 `main`、Explorer、Currency 安全门禁或历史数据。
- 没有启动 ROS、Gazebo、Nav2、Explorer、Planner Action 或新的科研 Episode。

## 2. 实现内容

`FirstTargetCompetition` 现在在同一次反向 DP 中保留：

- incumbent first target、最强有限 competitor first target；
- 两者的有限代价、competition gap 和 deterministic tie 集合；
- incumbent 与 competitor 的固定首目标最优序列；
- `CompetitionProvenance`：freeze ID、matrix revision、candidate mapping identity、planning horizon 和 unified-cost profile。

新增 `classify_competition_relations()`，将两条有向序列分类为 incumbent-only、competitor-only 和 shared。分类器拒绝零端点、自环及重复边形成的非法序列。DP 未读取完整 reference matrix，也未为每个首目标重新枚举排列。

`DpBudgetExecutor` 在 baseline/work matrix 的 DP 结果生成处附加当前冻结身份和矩阵版本，缓存结果继续使用已有 freeze/matrix key；因此旧竞争结果不会被静默复用于新 matrix revision。

## 3. 专项测试

新增目标：`test_tag_ch2_competition_structure`，实际覆盖：

- `M=1,K=1`、`M=2,K=2`、`M>K`、`M=12,K=8`；
- 最强竞争首目标、固定首目标序列及代价一致性；
- 并列首目标、单一有限首目标、无 exact-K 序列；
- 非对称有向关系、等价后续序列的确定性恢复；
- 关系分类、矩阵 revision/provenance 差异；
- 非法零端点、自环和重复关系拒绝。

实际执行命令：

```text
cmake -S src/tag_ch2_path_refinement -B build/tag_ch2_v3_core -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON
cmake --build build/tag_ch2_v3_core --target test_tag_ch2_competition_structure test_tag_ch2_competition test_tag_ch2_decision_cycle test_tag_ch2_query_selection -j2
ctest --test-dir build/tag_ch2_v3_core -R 'test_tag_ch2_(competition_structure|competition|decision_cycle|query_selection)$' --output-on-failure
```

结果：`4/4 PASS`。首次运行发现分类器未拒绝重复节点形成的自环；修复 `source == target` 检查后重新构建并运行，最终退出码为 0。该失败及修复保留在本阶段开发记录中，没有缩减断言。

已有随机 exhaustive competition/sensitivity test `test_tag_ch2_competition` 同时通过；现有 decision/query-selection tests 通过。

## 4. 计算复杂度

竞争者和两条序列恢复复用 `ReverseSolver` 的 memo。新增首目标扫描为 `O(M)`，序列恢复为 `O(KM)` 的已有状态查找；关系分类为 `O(K^2)` 的小规模向量比较。没有对每个竞争首目标重新枚举全部访问排列，也没有使用 reference matrix。生产 DP 的预算计数仍由既有 `DpBudgetExecutor` 管理。

## 5. 证据与依赖完整性

证据类型：`STRUCTURED_TEST_RESULT` 与 `REPORT_SUMMARY`；构建目录和二进制不纳入 Git。新增正式代码、测试和本报告均在本阶段范围内，后续显式暂存。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`（本阶段仅依赖已跟踪 Algorithm C++ 源码/CMake、测试源和 Debug 构建工具；未新增仓库外脚本或 ROS 运行依赖）。

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`：V3-A 实现和专项合成测试已通过。阶段提交为 `dc2b38a5f043be31af3f2740e9bb1fd8ddb6d9fd`，已通过普通 push，并用 `git ls-remote` 与 GitHub API 核对远端同 SHA。V3-B/V3-C 的后续状态不由本报告替代。

## 6. 恢复点与后续

本阶段恢复点为 `dc2b38a5f043be31af3f2740e9bb1fd8ddb6d9fd`，包含设计基线、竞争接口/实现、测试和 CMake 注册。V3-B 在独立提交中继续实现新查询策略，保持 V1/V2 身份和结果不变。
