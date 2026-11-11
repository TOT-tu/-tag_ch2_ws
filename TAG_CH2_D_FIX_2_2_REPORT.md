# TAG_CH2-D-Fix-2.2 阶段报告

## 完成状态

D-Fix-2.2 查询选择器已完成。实现范围限定为纯 C++ 两阶段选边策略；未实现规划查询执行、完整 Oracle 循环、NavigateToPose 或目标派发。

## 实现内容

- `DecisionContext` 新增已使用 `freeze_id` 集合，首次冻结和每次重冻结成功后登记；重复 ID 在同一逻辑决策内拒绝。
- `revoke_admitted_cost()` 仅在 `C_work` 实际存储值恢复为 `C_lower` 时递增 `matrix_revision`，资格状态仍正常撤销。
- 新增 `tag_ch2_query_selection.hpp/.cpp`：
  - 通过 `DpBudgetExecutor::solve_first_target()` 获取当前矩阵的有效 DP 序列；
  - 第一阶段只从当前最优序列构造关系，按序列前部优先，严格复用 `phase1_limit/phase1_used`，不在选择器内提交查询；
  - 第二阶段仅从当前最优序列未 attempted、无在线可用代价且可提交的关系中选择；
  - 通过 `evaluate_edge_sensitivity()` 获取敏感性，按状态层级、风险×敏感性分数和边编号确定性排序；
  - 风险缺失、过期、无效或身份不一致时永久降级为 `SENSITIVITY_ONLY`，有效风险0不等同于缺失；
  - 风险/敏感性预算不足时记录部分评价或 `DETERMINISTIC_BUDGET_FALLBACK`，并始终预留至少1个查询后重新优化 DP 单位；
  - 选边结果携带 phase、mode、basis、冻结身份、matrix revision、当前首目标/序列、风险和敏感性证据。

## 修改文件

- `src/tag_ch2_path_refinement/include/tag_ch2_path_refinement/tag_ch2_online_decision.hpp`
- `src/tag_ch2_path_refinement/src/tag_ch2_online_decision.cpp`
- `src/tag_ch2_path_refinement/include/tag_ch2_path_refinement/tag_ch2_query_selection.hpp`
- `src/tag_ch2_path_refinement/src/tag_ch2_query_selection.cpp`
- `src/tag_ch2_path_refinement/test/test_tag_ch2_online_decision.cpp`
- `src/tag_ch2_path_refinement/test/test_tag_ch2_query_selection.cpp`
- `src/tag_ch2_path_refinement/CMakeLists.txt`
- `TAG_CH2_D_FIX_2_2_REPORT.md`

## 测试证据

证据等级为 `SYNTHETIC_TEST`；没有声称 `REAL_ROS_VERIFIED`。

本机纯 C++ 临时构建执行：

```bash
colcon build --packages-select tag_ch2_path_refinement \
  --build-base <temporary> --install-base <temporary> \
  --cmake-args -DBUILD_TESTING=ON
colcon test --packages-select tag_ch2_path_refinement \
  --build-base <temporary> --install-base <temporary> \
  --event-handlers console_direct+
```

结果：`tag_ch2_path_refinement` 13/13 通过，包括原有 `candidate_contract`、`competition`、`refinement`，D-Fix-2.1 `online_decision`，以及新增 `query_selection`。

专项覆盖：第一阶段序列前部、额度耗尽转阶段、当前序列变化、有效风险/风险0/风险缺失降级、敏感性预算保留与部分评价、确定性排序、期限/旧冻结/重复 freeze ID 和撤销版本计数。

因公开头文件新增接口，使用 `autonomous-exploration-benchmark:jazzy-harmonic` 容器、只读探索器消息接口完成 `tag_ch2_path_refinement` 与 `tag_ch2_ros_adapter` 构建检查。编译仅报告既有测试 warning。

## 契约符合性与边界

实现沿用 D0 V1.1 的统一访问代价、exact-K DP、单边 Envelope 敏感性、`B_q/B_dp` 累计预算、phase-1 比例和缓存计数语义；新增接口不输出 `CERTIFIED`/`CERTIFIED_TIE`。

D-Fix-2.3 仍需实现实际规划查询执行、查询结果接纳后的完整循环、最终首目标认证门控和目标派发。真实 ROS/Nav2、动态探索及实验数据均未在本阶段执行。

## CLOSEOUT-1 返工摘要

本轮修复了首次基准DP计数、两阶段查询后的DP预留、过期撤销后的矩阵版本输出、重冻结风险模式恢复、敏感性缓存按实际新增DP计数利用，以及正式运行模式与确定性选边依据混用六项问题。新增专项覆盖首次 baseline 免费计数、DP耗尽拒绝、过期矩阵重取、重冻结风险恢复、缓存敏感性和 `SENSITIVITY_ONLY + DETERMINISTIC_BUDGET_FALLBACK` 语义。详见 `TAG_CH2_D_FIX_2_2_CLOSEOUT_1_REPORT.md`。
