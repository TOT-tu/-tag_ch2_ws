# TAG_CH2-E2-NAV-PREEMPTION-AND-CURRENCY-LIVENESS-REDESIGN-P0

状态：`INCOMPLETE（已授权检查点交付，尚未完成全部强制验收）`

## 结论

- `PREEMPTION_ROOT_CAUSE`: `PARTIALLY_CONFIRMED`。历史运行确实有三次 `CANCELED`，但原始运行没有记录 cancel request、cancel reason 或调用函数；不能仅凭日志相邻关系认定由哪一次 TAG_CH2 抢占触发。
- `UNNECESSARY_PREEMPTION_GUARD`: `PASS`（Fake NavigateToPose/Explorer 生产入口）。普通有效地图更新保持 ACTIVE；没有稳定替代依据时不取消；稳定候选达到既有重复命中要求后才请求取消。
- `BLOCKED_GOAL_SAFETY`: `PASS`（既有生产测试）。阻断目标仍可走明确安全取消路径，不要求替代候选。
- `NEAR_GOAL_COMPLETION`: `PASS`（既有生产测试）。
- `TRUSTED_TERMINAL`: `PASS`（既有生产测试）。取消响应与可信终态之间不派发新目标。
- `NO_LEGACY_SELECTION_BYPASS`: `PASS`（源码与专项测试）。取消后通过 `try_send_next_goal()` 进入正式 TAG_CH2 policy/Decision 路径，未提前用 MRTSP 选择目标。
- `ORIGINAL_REGRESSION`: `PASS`（Original 分支相关既有 Explorer 测试）。未修改 Original 逻辑。
- `CURRENCY_PRODUCTION_UNCHANGED`: `PASS`（本轮没有修改 Algorithm 或 Currency 生产文件）。
- `JAZZY_DEBUG_REGRESSION`: `PARTIAL`。Explorer 定向回归 4/4 PASS；两个跨仓 Currency chain 均 FAIL。
- `HEURISTIC_BOOKSTORE_OFFLINE_READINESS`: `NOT_READY`。跨仓强制回归未通过，且本轮禁止真实 Bookstore 复测。

## 阶段 A：真实取消证据

原始证据目录：`/home/robot/TAG_CH2_E2_HEURISTIC_BOOKSTORE_POST_FIX_VERIFY_RUN_20261208/episode`。闭合摘要记录 3 次 NavigateToPose，终态均为 status 5/CANCELED；日志未出现 `TAG_CH2_PREEMPTION_REQUIRES_TRUSTED_TERMINAL`、`POLICY_PREEMPTION`，也没有 cancel request/response 字符串。三次目标位置、取消请求时间、取消函数、取消是否接受、机器人里程均为 `NOT_VERIFIED`。

完整逐行时间线见 [TAG_CH2_E2_NAV_PREEMPTION_CANCEL_TIMELINE.csv](TAG_CH2_E2_NAV_PREEMPTION_CANCEL_TIMELINE.csv)。可确认的间隔为：Dispatch 1→2 为 0.128967762 s，Dispatch 2→3 为 1.909239054 s；Dispatch 3 终态后至 cleanup-enter 为约 1171.686 s 的右删失区间，不能当作普通完整 idle interval。Decision 3/4 的 Currency invalidation 出现在 Dispatch 2 终态之后；这支持“导航终态与后续 Currency 失败是不同事件”，但不证明前一终态的取消原因。

## 阶段 B/C：源码审查与最小修改

修改生产函数：`FrontierExplorerCore::consider_preempt_active_goal()`，并补充既有取消生命周期日志。

基准代码在 TAG_CH2 分支中可在完整 snapshot、过滤集合和稳定替代检查前直接设置 `tag_ch2_preemption_pending_` 并调用 `request_active_goal_cancel()`。本轮删除这两处 TAG_CH2 提前取消；刷新 snapshot 后：

1. 当前前沿仍存在且未被安全条件否定时，记录 `PREEMPTION_SKIPPED_ACTIVE_GOAL_VALID` 并保持目标；
2. 非阻断目标只有 `has_stable_replacement_candidate(filtered_frontiers)` 达到既有重复命中要求才取消；
3. 阻断目标保留原有安全取消，不要求替代候选；
4. 新目标仍由可信终态后的正式 TAG_CH2 Decision/policy 路径产生；没有新增参数、没有修改 Currency、Heuristic、Original、消息或 Nav2 状态机。

新增/补强日志包含 `session_id`、`navigation_opportunity_id`、`dispatch_id`、`goal_kind`、`map_generation`、`candidate_batch_id`（无法在该阶段绑定时显式为 `NOT_ASSIGNED`），以及取消原因/稳定性信息。

## 阶段 D：测试矩阵

| 要求 | 正式入口/实现 | 实际测试与断言 | 状态 | 证据 |
|---|---|---|---|---|
| D1 普通地图更新 | `consider_preempt_active_goal` | `TagCh2KeepsActiveGoalAcrossRepeatedValidMapUpdates`：3 次更新，cancel=0、ACTIVE | PASS | `frontier_exploration_ros2/test/test_preemption_flow.cpp`；CTest XML |
| D2 低收益无稳定替代 | 同上/稳定候选门禁 | `TagCh2RequiresStableReplacementBeforeCancel` 首次观察 cancel=0 | PASS | 同上 |
| D3 稳定替代 | 同上/`has_stable_replacement_candidate` | 第二次相同替代候选 cancel=1、CANCELING、Decision=0 | PASS | 同上 |
| D4 可信终态前不派发 | `cancel_response_callback`/`get_result_callback` | 取消接受后直到可信 CANCELED 无新 Decision；终态后请求正式 Decision | PASS | `test_preemption_flow` 38/38 |
| D5 取消拒绝 | `cancel_response_callback` | 既有拒绝测试断言 ACTIVE、无重复取消 | PASS | `test_preemption_flow` |
| D6 Blocked Goal | blocked branch | 既有测试断言明确取消 | PASS | `test_preemption_flow` |
| D7 Near-goal | near-goal branch | 既有 near-goal 断言保持 | PASS | `test_preemption_flow` |
| D8 重复更新 | pending/cancel gate | 既有测试断言 cancel 不重复 | PASS | `test_preemption_flow` |
| D9 Stop 竞争 | stop/cleanup path | 既有 control/idle 生产入口回归通过 | PASS | `test_control_service_and_idle` 39/39 |
| D10 新 Decision Currency 失效 | Explorer↔Algorithm ROS chain | `test_tag_ch2_deterministic_ros_chain` 与 `test_tag_ch2_two_consecutive_currency_recovery` 均因 `REQUEST_IDENTITY_OR_SINGLE_INFLIGHT_GATE` FAIL；不得宣称通过 | FAIL | Jazzy CTest 输出 |
| D11 Original 不回归 | Original policy path | `test_unified_navigation_dispatch`、既有 preemption/blocked/near-goal tests | PASS | Explorer CTest |

Jazzy 容器 Debug 构建成功，`CMAKE_BUILD_TYPE=Debug`；CTest 运行前显式 source `install/setup.bash`。首次未 source overlay 的动态库失败与容器参数解析失败均被识别为环境/命令错误，未计作源码 PASS。最终 Explorer 定向 CTest 为 4/4 PASS。Adapter 两个跨仓测试实际执行且均 FAIL，失败证据保留在本地构建目录 `/home/robot/TAG_CH2_E2_NAV_PREEMPTION_P0_BUILD_20261208`。

## 阶段 E：Currency

见 [TAG_CH2_CURRENCY_LIVENESS_ASSESSMENT.md](TAG_CH2_CURRENCY_LIVENESS_ASSESSMENT.md)。结论是 Currency 仍可能独立造成持续决策失败；本轮不修改其实现，也不把该风险归因成已证实的算法缺陷。

## G1—G20 矩阵

| ID | 状态 | 实际依据 |
|---|---|---|
| G1 | PASS | 双仓 branch/基准核对，源码修改仅 Explorer 两个允许文件 |
| G2 | PARTIAL | 三次终态分类完成；取消触发函数/原因等原始字段 NOT_VERIFIED |
| G3 | PASS | 修复前风险由源码审查确定，修复后夹具实际触发稳定门禁 |
| G4 | PASS | 多次有效地图更新 cancel=0 |
| G5 | PASS | 无稳定替代首轮 cancel=0 |
| G6 | PASS | 稳定候选第二次观察仍会 cancel |
| G7 | PASS | blocked 既有安全取消测试 |
| G8 | PASS | near-goal 既有测试 |
| G9 | PASS | cancel pending 防重复测试 |
| G10 | PASS | cancel reject 状态恢复测试 |
| G11 | PASS | trusted terminal 前不派发测试 |
| G12 | PASS | stop/idle 回归；无真实 Stop 扩权 |
| G13 | PASS | dispatch identity/stale result 既有回归 |
| G14 | PASS | TAG formal policy/request path 保留 |
| G15 | PASS | Original 相关定向测试通过 |
| G16 | PASS | Currency 生产文件未修改 |
| G17 | PASS | 三次运行离线 Currency 对比完成 |
| G18 | FAIL | 两个强制跨仓 Currency chain FAIL |
| G19 | PASS | 八类抢占事件日志已补齐字段 |
| G20 | PARTIAL | 报告/CSV/JSON与源码测试可提交；跨仓失败使完整验收不成立 |

## Git、证据与边界

- Algorithm：`main`，基准 `e559d1315d3efda8fa829c8d9629a80fba5f0b05`；保留原有未跟踪文件，不纳入本任务。
- Explorer：`tag-ch2-dev`，基准 `c6ddb1b594bf92793f451ccc876302fcaf796623`；本轮仅暂存 `src/frontier_explorer_core_dispatch.cpp` 与 `test/test_preemption_flow.cpp`。
- Algorithm 生产代码未修改。未运行真实 Bookstore/Gazebo/Explorer Start/NavigateToPose/ComputePathToPose。
- `RUNTIME_DEPENDENCY_GIT_COVERAGE`: `PASS`（本轮新增生产逻辑只依赖已跟踪 Explorer 源码和既有测试；大型构建/真实原始证据留在仓库外并在报告中指明）。
- `ACCEPTANCE_EVIDENCE_INTEGRITY`: `FAIL`，因为 D10/G18 实际 FAIL；状态必须保持 `INCOMPLETE`。
- 不具备下一次真实 Bookstore 离线准入条件；须先单独审查并修复跨仓 `REQUEST_IDENTITY_OR_SINGLE_INFLIGHT_GATE` 链问题，不能在本任务中扩大到 Currency 或真实复测。
