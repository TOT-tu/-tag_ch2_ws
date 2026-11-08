# TAG_CH2-D-Fix-2.1-CLOSEOUT-1 报告

## 结论

本轮定点验收返工已完成，未扩展到 D-Fix-2.2/2.3。五项问题均已修复并由合成专项测试覆盖；当前实现不新增 ROS 查询、不派发 NavigateToPose，也不改变 D-Fix-1/B2/B3 的资格语义。

## 五项修复

1. **旧冻结身份隔离（P1-1）**：`can_submit_query()`、`record_query_submitted()`、`solve_first_target()`、`evaluate_edge_sensitivity()` 和 `baseline_result()` 统一检查当前 `run_id/decision_id/freeze_id`。旧冻结返回 `REJECTED` 或 `INVALID_ARGUMENT`，不增加预算、不修改 `attempted`，旧缓存不作为当前结果。
2. **新正式候选批次（P1-2）**：`DecisionContext` 保存最近成功冻结的来源身份。重冻结必须使用不同 snapshot；同 session 要求 batch 严格递增，跨 session 要求 session 变化，并核对 session/batch/source revision/fingerprint、候选池 `parameter_version` 及地图关联版本。拒绝不会改变累计预算或当前冻结身份。
3. **DP期限（P1-3）**：DP入口增加可注入 `SteadyTimePoint`。身份和硬失效检查后，缓存命中可受控返回；新计算在 `cycle_deadline` 到期时返回 `DEADLINE_EXPIRED`，不调用 DP、不消耗 `B_dp`。
4. **矩阵版本精确性（P2-1）**：`C_work` 与新代价使用实际 double 值比较；即使差异小于 epsilon，只要存储值不同就递增 `matrix_revision` 并使旧 working/sensitivity 缓存失效。相同值仅更新 admission 证据，不重复 DP。撤销恢复 `C_lower` 采用同样规则。
5. **参数与缓存身份（P2-2）**：冻结身份必须匹配候选池 `parameter_version`。DP缓存键补充 run/decision、horizon 和完整 `UnifiedCostConfig`，避免不同逻辑决策、视距或配置错误共享；baseline 缓存读取同样受当前冻结身份门禁。

## 修改文件

- `src/tag_ch2_path_refinement/include/tag_ch2_path_refinement/tag_ch2_online_decision.hpp`
- `src/tag_ch2_path_refinement/src/tag_ch2_online_decision.cpp`
- `src/tag_ch2_path_refinement/test/test_tag_ch2_online_decision.cpp`
- `TAG_CH2_D_FIX_2_1_REPORT.md`（追加返工摘要）
- `TAG_CH2_D_FIX_2_1_CLOSEOUT_1_REPORT.md`

## 专项与回归测试

`test_tag_ch2_online_decision` 覆盖：

- T1：重冻结后旧冻结查询/DP拒绝且预算不变；
- T2：仅换 freeze ID、复用旧候选池拒绝且状态不变；
- T3：新 session/batch 合法重冻结成功，旧 attempted/代价不继承，累计预算保留；
- T4：`B_dp` 有余额但 `T_cycle` 到期时不启动 DP；
- T5：epsilon 内实际数值变化递增矩阵版本并失效缓存，参数版本不一致拒绝冻结。

在本机纯 C++ 环境执行：

```bash
colcon build --packages-select tag_ch2_path_refinement \
  --build-base <temporary> --install-base <temporary> \
  --cmake-args -DBUILD_TESTING=ON
colcon test --packages-select tag_ch2_path_refinement \
  --build-base <temporary> --install-base <temporary> \
  --event-handlers console_direct+
```

结果：`tag_ch2_path_refinement` 12/12 通过，包括 `candidate_contract` 40项确定性+1000随机参考、`competition`、`refinement` 及新增 `online_decision`。

随后使用既有 `autonomous-exploration-benchmark:jazzy-harmonic` 容器和只读探索器消息接口完成受影响包的构建检查；真实 ROS/Nav2 查询仍为 `NOT_VERIFIED`。构建中的既有 dangling-reference/unused-function 为警告，不是本轮新增错误。

## 验收边界

D-Fix-2.1-CLOSEOUT-1 已满足本轮五项返工条件。D-Fix-2.2 查询策略、D-Fix-2.3 规划决策/目标派发、真实机器人/真实 Nav2 验证均留待后续明确授权；OI-05 不关闭。
