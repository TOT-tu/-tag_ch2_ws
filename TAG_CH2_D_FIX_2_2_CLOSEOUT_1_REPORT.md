# TAG_CH2-D-Fix-2.2-CLOSEOUT-1 报告

## 结论

本轮六项定点问题及两项补充回归已完成，未进入D-Fix-2.3。所有证据均为 `SYNTHETIC_TEST`，没有执行真实Nav2 Action或目标派发。

## 修复内容

1. **首次基准DP**：选择器比较 `C_work` 与 `C_lower` 的实际矩阵值；相等时通过 baseline 入口取得/复用结果。首次冻结计 `baseline_dp_count += 1`、`dp_solver_count` 不增加；重冻结后的新 baseline 按额外DP计数。
2. **统一重优化预留**：第一、第二阶段在返回新查询关系前都要求 `B_dp - dp_solver_count >= 1`。第一阶段不因不计算敏感性而跳过预留；预算耗尽返回 `DP_BUDGET_EXHAUSTED`。
3. **撤销后的矩阵版本**：过期撤销先于结果构造和DP获取；结果版本取实际撤销后的 `frozen.matrix_revision`，随后只使用当前矩阵的DP结果。若恢复为 `C_lower`，可合法命中 baseline 缓存。
4. **重冻结风险模式**：重冻结保留逻辑决策级 phase、累计预算和 `entered_phase2`，但清除冻结周期级 `risk_mode_downgraded`、序列和矩阵记录；新冻结可重新进入 `RISK_SENSITIVITY`。
5. **敏感性缓存利用**：新增 `has_edge_sensitivity_cache()` 只读接口。当前冻结/当前矩阵版本的缓存命中不占用预算；只有缓存未命中时才受 `remaining_dp - 1` 新增DP单位限制，未评价关系标记为 partial。
6. **模式与依据分离**：删除 `DETERMINISTIC_BUDGET_FALLBACK` 运行模式。正式 mode 仅为 `RISK_SENSITIVITY` 或 `SENSITIVITY_ONLY`；预算不足时返回 `SelectionBasis::DETERMINISTIC_BUDGET_FALLBACK`。

## 修改文件

- `src/tag_ch2_path_refinement/include/tag_ch2_path_refinement/tag_ch2_online_decision.hpp`
- `src/tag_ch2_path_refinement/src/tag_ch2_online_decision.cpp`
- `src/tag_ch2_path_refinement/include/tag_ch2_path_refinement/tag_ch2_query_selection.hpp`
- `src/tag_ch2_path_refinement/src/tag_ch2_query_selection.cpp`
- `src/tag_ch2_path_refinement/test/test_tag_ch2_online_decision.cpp`
- `src/tag_ch2_path_refinement/test/test_tag_ch2_query_selection.cpp`
- `TAG_CH2_D_FIX_2_2_REPORT.md`（追加本轮摘要）
- `TAG_CH2_D_FIX_2_2_CLOSEOUT_1_REPORT.md`

## 专项测试

新增/补强测试覆盖：

- T1：首次冻结选择复用 baseline，`baseline_dp_count=1`、`dp_solver_count=0`；
- T2：第一阶段仍有查询额度但DP耗尽时拒绝选边；
- T3：在线代价过期撤销后结果 `matrix_revision` 与最新矩阵一致；
- T4：风险降级后合法重冻结可恢复 `RISK_SENSITIVITY`，phase/累计预算不重置；
- T5：剩余DP仅1且已有敏感性缓存时，缓存关系可参与排序且不新增DP；
- T6：部分敏感性评价使用 `SENSITIVITY_ONLY + DETERMINISTIC_BUDGET_FALLBACK`，不把未评价当作零；
- 代价更新导致当前最优序列重新获取；
- `max_refreezes=2` 下重复 freeze ID 拒绝且不改变计数/当前身份；
- 撤销时 `C_work == C_lower` 不错误增加矩阵版本。

## 构建与回归

本机临时目录执行：

```bash
colcon build --packages-select tag_ch2_path_refinement \
  --build-base <temporary> --install-base <temporary> \
  --cmake-args -DBUILD_TESTING=ON
colcon test --packages-select tag_ch2_path_refinement \
  --build-base <temporary> --install-base <temporary> \
  --event-handlers console_direct+
```

结果：`tag_ch2_path_refinement` 13/13 通过，包括 `test_tag_ch2_query_selection`、`test_tag_ch2_online_decision`、`test_tag_ch2_competition` 和 `test_tag_ch2_refinement`。

因公开接口变化，另使用既有 `autonomous-exploration-benchmark:jazzy-harmonic` 容器和只读探索器消息接口完成 `tag_ch2_path_refinement` 与 `tag_ch2_ros_adapter` 构建检查。仅有既有测试 warning，无本轮新增编译错误。

## 剩余边界

D-Fix-2.3 仍需实现真实规划查询执行、查询结果接纳闭环、最终首目标认证门控及目标派发。真实ROS/Nav2、bookstore探索和完整Oracle循环均未执行。OI-05保持不变。
