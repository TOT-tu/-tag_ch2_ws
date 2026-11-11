# TAG_CH2-D-Fix-2.3-CLOSEOUT-1 阶段报告

## 完成状态

本轮完成 D-Fix-2.3 的定点验收返工。修改只覆盖纯 C++ 合成 Oracle 决策循环、其审计轨迹和定向测试；未修改探索器仓库，未执行真实 ROS/Nav2 Action，也未开始 D-Fix-3。

## P1 修复

- **P1-1 时间一致性：** `SyntheticDecisionOracle::submit_query()` 校验脚本提交时刻不得早于当前模拟时钟，并对 `COMPLETED` 事件校验 `submitted_at <= completed_at` 后把单调 `steady_clock` 推进到完成时刻；`SUBMITTED` 仅推进到提交时刻。矛盾时间以 `contract_valid=false` 和原因拒绝，绝不回拨时间或编造完成时间。完整查询轨迹记录 `submitted_at`、`completed_at` 和实际 `used_at`。
- **P1-2 最终资格：** 删除历史 `saw_online_cost`/`saw_b3_current` 标志。终态依据最终冻结、最终 `C_work` 是否区别于 `C_lower`、最终仍 admitted 的边状态和实际 DP 结果：只有实际用有效工作矩阵求解才为 `ONLINE_SELECTED`；否则为 `FALLBACK_SELECTED + ONLINE_HEURISTIC`。旧冻结资格不继承。
- **P1-3 硬失效终态：** 集中处理终态。最终 currency 硬失效或已标记冻结硬失效均设置局部 `stop_reason=HARD_INVALIDATION`，并返回 `NO_VALID_DECISION`、空首目标和空序列，避免末尾覆盖。`QUERY_CLEANUP_UNCONFIRMED` 优先安全终止；合同/生命周期矛盾则为 `ACTION_FAILURE + NO_VALID_DECISION`，不把基准结果包装成可派发目标。
- **P1-4 Oracle 一致性：** 增加 `NOT_SUBMITTED`、`SUBMITTED`、`COMPLETED` 的提交/完成/身份/时间检查，以及原始 B3 状态与 Admission 的组合检查。实际声称提交的查询先记账，再验证完成/Admission 合同；非法 `TIMEOUT+B3_CURRENT` 等组合不能写 `C_work`，且预算不退还。

审计轨迹扩展为：查询具有 decision/freeze/相位/依据/可选时间/原始 B3/Admission 接纳标志；接纳和撤销均具有 freeze、边、旧/新代价、矩阵版本和原因。过期撤销在下一次选择前或最终求解前进行。

## 两条完整合成链

所有数据来自本次实际执行的 `test_tag_ch2_decision_cycle` 输出，验证范围为 `SYNTHETIC_TEST`。

### 测试 A：首目标翻转与第二阶段提交

配置为 `K=1, B_q=2, alpha=0.5, B_dp=20, T_cost=2 s`。

| 项目 | 实际结果 |
|---|---|
| 初始首目标 / 序列 | `1 / [1]` |
| 第一条实际查询 | `e01`，PHASE1 |
| 事件时间 | 提交 10 ms，完成/使用 20 ms（相对 `t0`） |
| 查询前后代价 | `2.12132 -> 100` |
| 接纳与矩阵版本 | `ONLINE_ESTIMATE` 已接纳，版本 `0 -> 1` |
| 更新后首目标 / 序列 | `2 / [2]` |
| 第二阶段实际查询 | `e02`，PHASE2 |
| 最终查询 / DP 新计算次数 | `2 / 2` |

测试直接断言两次提交、首目标翻转、第二条边来自新序列、`submitted_q <= B_q`、`dp_solver_count <= B_dp`，最终为 `ONLINE_SELECTED + ONLINE_HEURISTIC`。

### 测试 B：接纳、过期撤销与回退

配置同测试 A，但 `T_cost=50 ms`。第一条 `ONLINE_ESTIMATE` 在 20 ms 完成并于 20 ms 使用、成功写入 `C_work`；后续事件把合成时钟推进至 210 ms，因年龄超过 `T_cost` 在选择前撤销。

| 项目 | 实际结果 |
|---|---|
| 完成 / 接纳使用时间 | `20 ms / 20 ms` |
| 撤销时间 / `T_cost` | `210 ms / 50 ms` |
| 撤销前后代价 | `100 -> 2.12132`（恢复 `C_lower`） |
| 矩阵版本 | `1 -> 2`（接纳前为 0） |
| 撤销原因 | `cost_expired_before_selection` |
| 最终选择 / 证据 | `FALLBACK_SELECTED / ONLINE_HEURISTIC` |
| 最终首目标 / 序列 | `1 / [1]` |

因此历史上的在线接纳不会让最终回退路径误报为 `ONLINE_SELECTED` 或 `B3_OBSERVABLE_CURRENT`。

## 安全回归

- R1：`TIMEOUT + B3_CURRENT` 被拒绝；真实提交数保持 1，未写入 `C_work`，终态为 `ACTION_FAILURE + NO_VALID_DECISION`。
- R2：最后一次 currency 硬失效返回 `NO_VALID_DECISION + HARD_INVALIDATION`，首目标为空。
- R3：旧冻结的 `B3_CURRENT` 接纳后重冻结，最终冻结为 11，输出 `FALLBACK_SELECTED + ONLINE_HEURISTIC`，不继承旧资格。
- R4：`UNCONFIRMED` 清理后恰有一条提交/轨迹、无首目标或序列，且不继续查询。
- R5：测试 A、B 均直接验证两阶段查询数和 DP 计数不超过配置预算。
- R6：保留微型 exact-K 参考矩阵：工作矩阵更新后首目标由 1 翻转到 2，序列为 `[2]`，矩阵版本为 1。

## 构建与测试证据

```bash
colcon --log-base .closeout_log build \
  --build-base .closeout_build --install-base .closeout_install \
  --packages-select tag_ch2_path_refinement tag_ch2_ros_adapter --symlink-install
ctest --test-dir .closeout_build/tag_ch2_path_refinement \
  -R 'test_tag_ch2_(decision_cycle|query_selection|online_decision|competition|refinement)' \
  --output-on-failure
```

- `tag_ch2_path_refinement` 构建成功。
- 重点 CTest 5/5 通过：`decision_cycle`、`query_selection`、`online_decision`、`competition`、`refinement`。
- `tag_ch2_ros_adapter` 兼容构建已尝试但为 **NOT_VERIFIED**：环境缺少 `nav2_msgs` CMake 包，配置阶段失败；这不是源码编译失败，未执行 ROS/Action 测试。
- 未执行真实 Nav2、`NavigateToPose`、bookstore 动态探索或论文实验。

## D-Fix-3 边界与剩余事项

真实 B3 Action 生命周期、`build_planner_observation()` / `admit_cost()` 受控证据链、真实多维 currency 观察、真实清理执行和导航派发仍属于 D-Fix-3 或后续在线验证。合成 Oracle 的 `B3_CURRENT` 不是严格认证；本轮没有关闭 OI-02、OI-05、OI-06 或 OI-09。
