# TAG_CH2-E2 Lightweight Currency Production Admission and Fair Controlled Validation

状态：`LIGHTWEIGHT_LIVENESS_ONLY`

本轮没有修改正式在线 Currency、Ours、Planner、DP、Input Refresh 或导航逻辑；没有启动真实 ROS、Gazebo、Bookstore、Explorer、NavigateToPose 或 ComputePathToPose。仅新增/修正离线生产 Adapter 测试和证据报告。

## 1. 生产语义审查

`FullCurrencyStatus::CURRENT` 仍要求冻结与当前地图、Epoch、几何、Candidate 身份、参数、Planner 配置及版本围栏一致。Raw Costmap 更新会同时形成 `raw_cost_changed` 和版本围栏变化；当前生产 `admit_cost()` 对三个时点的 Raw/版本围栏导致的不可严格认证状态返回 `DIAGNOSTIC_ONLY`，不会把它改写成 `B3_CURRENT`。

`admit_cost()` 的不可放宽条件已由当前源码和生产测试确认：完整 query/source identity、成功 Action、Nav2 错误码为零、有效路径、有效诊断代价、端点和 Planner 身份一致、时间顺序、年龄/deadline 合格、Action 清理可信，以及 Candidate、Epoch、Geometry、参数、Planner 和 Source 条件有效。身份、执行资格或路径不合法时是 `NO_RESULT`；可诊断但非严格当前时是 `DIAGNOSTIC_ONLY`。

当前 `ONLINE_ESTIMATE` 只覆盖上述硬条件均满足、但不是三时点全 CURRENT/B3 的有效结果。它不能直接复用为 Raw-only stale 的准入语义。风险特征绑定冻结 Joint Snapshot；Raw 更新后必须在新的合法 Snapshot 中重算，局部 Raw 变化不能证明旧风险、旧 Planner、Working Matrix 或 Final DP 仍然严格有效。

## 2. 公平同输入对照

T6 通过生产 `observe_full_currency()`、`adapt_planner_execution_result()`、`gate_planner_result_by_currency()`、`build_planner_observation()` 和 `admit_cost()` 构造并判断结果。Strict 与独立测试专用 Lightweight 使用同一 Candidate、同一身份、同一 Raw-only 更新、同一 Planner 响应、同一路径、同一清理状态和同一预算；不再通过改变 `raw_cost_changed` 或直接注入 `ONLINE_ESTIMATE` 制造对照。

独立 Lightweight 只允许身份、Action、路径、诊断代价和清理均有效，且变化只能由 Raw Costmap 更新及其对应版本围栏引起；结果标记为非认证估计，绝不标记 `B3_CURRENT`。Candidate 身份、Planner 配置、失败 Action、无效路径、不可信清理或其它非 Raw 变化均拒绝。

| 策略 | 状态 | Decision output | Decision quality |
|---|---|---:|---:|
| Strict | `admit_cost() = DIAGNOSTIC_ONLY` | 不可采用 | 未验证 |
| Lightweight | 测试专用 `raw_only_non_certified_estimate` | 可提供普通估计 | 未验证 |

因此观察到 liveness/output gain，但没有可靠参考决策，也没有证明 Raw 更新后旧路径在当前地图仍可行；`DECISION_OUTPUT_AVAILABLE` 不等于 `DECISION_QUALITY_VERIFIED`。

## 3. T5–T7

- T5 Candidate 身份：PASS。候选 batch/source identity 变化被生产准入拒绝；同输入测试覆盖身份错误。
- T6 Planner 结果资格：PASS。正常 Raw-only 结果严格准入为 `DIAGNOSTIC_ONLY`；错误身份、失败 Action、无效路径、错误 Planner、未确认清理均被拒绝；测试专用 Lightweight 不越过这些边界。
- T7 Working Matrix/Final DP：PASS（核心生产 Decision Cycle 回归）。非认证估计没有被写成 CURRENT，输出首目标没有被解释为质量证明。

## 4. 最终回答

1. Raw 全图一致性是严格认证结果的必要条件，但不是普通滚动输出唯一可能的输入条件；若放宽，必须形成独立、非认证证据等级。
2. 身份、来源、Action、路径、清理、Candidate、端点、Epoch、Geometry、参数、Planner、时间、年龄/deadline 和版本围栏检查必须保留。
3. 当前 `ONLINE_ESTIMATE` 不能直接复用；若未来实施，应新增明确命名的非认证估计语义和下游隔离，不得修改 `hard_invalidation` 使所有 Raw-only 自动通过。
4. 相同输入下，独立 Lightweight 测试策略减少了 Strict 的完整 Decision 废弃并提供普通估计输出。
5. 没有错误接受旧 Planner 结果、错误 Candidate、失败 Action、无效路径或不可信清理；接纳的 Raw-only 结果明确不是严格认证结果。
6. 不需要改变现有论文方法定义；若采用估计模式，必须单独披露，不能记为 B3_CURRENT 或严格 Ours 证据。
7. 当前不批准生产改造。结论为 `LIGHTWEIGHT_LIVENESS_ONLY`；需先定义并验证当前地图下的路径/代价安全边界，再由独立审查决定是否提出最小生产改造。

## 5. 环境与回归证据

- Algorithm 起始源码身份：`9d6693eb964ef50c70f37f2497ff529ac25ce3ee`。
- Explorer：`ec26b870c93dc75aa5c8e33da1f51a1a8bfa81e5`。
- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`，ID `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。
- Jazzy Debug 构建成功；核心 CTest `17/17` 通过；`test_tag_ch2_online_admission` 通过；编译数据库无 `NDEBUG`。
- 完整 Adapter CTest 为 `23/28` 通过，5 项为既有 deterministic/recovery/C4 fixture 测试缺少其历史输入文件，未将其伪装为本轮 PASS。
