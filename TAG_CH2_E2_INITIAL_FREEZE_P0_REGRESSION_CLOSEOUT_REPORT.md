# TAG_CH2-E2-INITIAL-FREEZE-P0-REGRESSION-CLOSEOUT

日期：2026-12-08（Asia/Shanghai）
状态：`COMPLETE_PENDING_GPT_REVIEW`

## 结论

本轮完成并验证三项 P0 回归工作：

- 保留独立的初始冻结 Rolling Geometry 恢复链；
- 恢复为独立 CTest 的连续两次 Currency 失效恢复链；
- 增加重复 Refresh/Non-refresh Result 的 Explorer 生产接收入口安全断言，并修正 Oracle 初始冻结诊断分类。

未启动 Bookstore/Gazebo，未发送真实 Explorer Start、NavigateToPose 或 ComputePathToPose。未修改已验收的 Currency 资格、安全恢复、DP、Ours、统一代价、预算、Planner Admission、导航、SLAM、Nav2 或 Benchmark 生产逻辑。

## Git 身份

| 仓库 | 分支 | 本轮基准 | 本轮修改 |
|---|---|---|---|
| Algorithm `/home/robot/tag_ch2_ws` | `main` | `f40c75df110e944565f1d644b588bd7f3d229e7d` | CMake、确定性 ROS 测试、Oracle 诊断测试/分类 |
| Explorer `/home/robot/frontier_exploration_ros2` | `tag-ch2-dev` | `c06497eeaf681c5df32f2964df2465e3d3dcfb79` | `test_control_service_and_idle.cpp` 重复 Result 测试 |

两仓开始前本地 HEAD 与远端 HEAD 均匹配基准；本轮未覆盖既有未跟踪 E1/Currency 文件。

## 任务 A：两条独立 Currency 恢复链

### A1 初始冻结 Rolling Geometry

CTest：`test_tag_ch2_deterministic_ros_chain`，独立进程。

生产链实际验证：首次 Request → `OnlineDecisionNode` 初始 Currency → 测试同步点暂停 `acquire_initial_freeze()` → 兼容 Rolling Geometry 变化 → `RECOVERABLE_FORMAL_MAP_CHANGE` → ROS `STATUS_RESTART_REQUIRED` 与 typed flag → Explorer Input Refresh → 新 Batch/Decision/Freeze → Heuristic 零查询 DP → Fake NavigateToPose dispatch。

实际断言包含：`INITIAL_FREEZE_ACQUIRE`、`RESTART_REQUIRED`、typed flag、`submitted_queries=0`、非 Baseline、新 Batch/Decision 身份、最终 trace 的 DP 执行/合法复用和 audit 中 `recoverable_raw_cost_change=true`。

结果：`PASS`；正式 Request/Result 数量至少 `2/2`，最终 dispatch 数量至少 `1`。

### A2 连续两次 Currency 失效

CTest：`test_tag_ch2_two_consecutive_currency_recovery`，独立进程，使用同一 ROS Harness 和 `--two-consecutive` 场景参数。

生产链实际验证：初始有效 Request → 第一次最终 Currency 失效 → Result 1 → Explorer 新 Batch/Request → 第二次最终 Currency 失效 → Result 2 → 第三次新 Decision/Freeze → Heuristic 零查询 DP → ROS Result → Fake NavigateToPose dispatch。

实际断言：同一进程中至少 `3` 个正式 Request、`3` 个 Result；前两次均为 typed `RESTART_REQUIRED`；三次身份逐次变化且绑定；第三次 `submitted_queries=0`、非 Baseline、最终 trace 有 zero-query DP；Fake NavigateToPose dispatch 至少一次。

结果：`PASS`；两次失效均经 Algorithm 生产 Currency 观察，不是手工构造 Result 或身份。

## 任务 B：重复/迟到 Result 安全

Explorer 新增测试：

- `DuplicateInputRefreshResultDoesNotRepeatRecoveryAccounting`：重复同一合法 Refresh Result，Input Refresh 计数保持 `1`、Non-refresh 保持 `0`、recovery waiting 不被重复打开、dispatch id 不增加；随后旧身份 Result 不影响新 Decision。
- `DuplicateNonrefreshResultDoesNotRepeatFailureAccounting`：重复同一不可恢复 Result，Non-refresh 计数保持 `1`、Input Refresh 计数保持 `0`、不派发目标。

既有测试继续覆盖旧 Result 身份拒绝、Stop 后迟到导航回调和当前 Decision 保护：`StaleUnconfirmedTagCh2ResultDoesNotBlockCurrentDecision`、`FakeNavigateActionBindsDecisionDispatchUuidAndTerminalResult` 及相关 Stop 回归。

测试层级：新增用例为 `DIRECT_NODE_TEST`，通过 `receiveTagCh2DecisionResult()` 正式接收入口；不是只测 Core 辅助函数。

## 任务 C：诊断分类修正

`RealRosDecisionOracle::acquire_initial_freeze()` 不再用资格布尔值直接推断执行分类：

| 实际执行 | `fresh_input_reentry_eligible` | `recovery_classification` |
|---|---:|---|
| CURRENT 正常冻结 | false | `NOT_REQUIRED` |
| Baseline raw-cost 合法采用 | false/按观测值 | `BASELINE_ADMITTED` |
| Raw-cost/Occupancy/兼容 Geometry 合法刷新失败 | true | `INPUT_REFRESH` |
| 不可恢复初始失败 | false | `NONREFRESH_FAILURE` |
| 已消费 Freeze 再次获取 | false | `OTHER_FAILURE` |
| INDETERMINATE | — | 既有 T3/Bridge 层保留为 INDETERMINATE；本轮未伪造不稳定的 Oracle 初始并发 fence 证据 |

新增/扩展 C++ 断言覆盖 C1-C7、C9；CURRENT JSON 断言检查 `recovery_classification=NOT_REQUIRED`。既有 T3 检查 version fence 为 `INDETERMINATE`，并确认不得解释为 CURRENT 或普通 Refresh。

## Jazzy Debug 回归

镜像：`autonomous-exploration-benchmark:jazzy-harmonic`，ID：`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。构建：`Debug`、`BUILD_TESTING=ON`、`CMAKE_EXPORT_COMPILE_COMMANDS=ON`，探索器 revision override 为 `c06497eeaf681c5df32f2964df2465e3d3dcfb79`。

| 测试 | 结果 |
|---|---|
| `test_tag_ch2_decision_ros_bridge` | PASS |
| `test_tag_ch2_real_decision_oracle` | PASS，30/30 |
| `test_tag_ch2_deterministic_ros_chain` | PASS |
| `test_tag_ch2_two_consecutive_currency_recovery` | PASS |
| `test_tag_ch2_decision_cycle` | PASS，1/1 |
| `test_control_service_and_idle` | PASS，1/1 |
| `NDEBUG` | NOT_DEFINED |

构建输出包含既有聚合初始化/悬垂引用警告，但无编译失败。完整本次命令与结构化结果保存在 `TAG_CH2_E2_INITIAL_FREEZE_P0_REGRESSION_EVIDENCE/`；其中小型文件明确标记为 `STRUCTURED_TEST_RESULT`，不是伪造的原始日志。

## G1-G22 矩阵

| ID | 结论 | 证据/实际断言 |
|---|---|---|
| G1 | PASS | 双仓本地/远端基准 SHA 核对 |
| G2 | PASS | A1 独立 CTest 存在并实际执行 |
| G3 | PASS | A2 独立 CTest 存在并实际执行 |
| G4 | PASS | A1/A2 分别进程执行 |
| G5 | PASS | A2 两次实际生产 Currency 失效与两次 Result |
| G6 | PASS | A2 三次 Decision/Batch 身份绑定断言 |
| G7 | PASS | A1/A2 最终 `submitted_queries=0`、DP trace |
| G8 | PASS | 两条链 Fake NavigateToPose dispatch |
| G9 | PASS | 重复 Refresh 计数保持 1 |
| G10 | PASS | 重复 Non-refresh 计数保持 1 |
| G11 | PASS | 重复 Result 不增加 dispatch id |
| G12 | PASS | 旧 Result 不影响新 Decision |
| G13 | PASS | 既有 Stop/迟到 Result 回归通过 |
| G14 | PASS | CURRENT → `NOT_REQUIRED`，含 JSON |
| G15 | PASS | Baseline 合法采用 → `BASELINE_ADMITTED` |
| G16 | PASS | 合法刷新失败 → `INPUT_REFRESH` |
| G17 | PASS | 不可恢复失败 → `NONREFRESH_FAILURE` |
| G18 | PASS（Bridge/T3 scope） | version fence 为 `INDETERMINATE`；未冒充 Oracle 并发初始证据 |
| G19 | PASS | Currency JSON 序列化字段断言 |
| G20 | PASS | 未修改生产 Currency 资格/控制逻辑 |
| G21 | PASS | Jazzy Debug 构建与目标回归全通过 |
| G22 | PASS | 差异、暂存范围、报告和结构化结果可追溯 |

## 交付边界与下一阶段

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`。本轮仅纳入 Algorithm 的 4 个文件、Explorer 的 1 个测试文件以及本轮报告/结构化结果；Docker/ROS/Jazzy 属于已记录外部依赖。`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`，但 G18 明确限定为 Bridge/T3 证据范围。

`HEURISTIC_BOOKSTORE_OFFLINE_READINESS: READY`：离线工程 Pilot 前置回归具备条件；这不授予真实 Bookstore/Gazebo/Explorer Start 或 Nav2 Action 权限。真实运行仍须遵守 G0-G8 和新的任务合同。
