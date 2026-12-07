# TAG_CH2-E2-CURRENCY-DETERMINISTIC-ROS-CHAIN-CLOSEOUT

## 状态

`COMPLETE_PENDING_GPT_REVIEW`

本轮未启动真实 Bookstore、Gazebo、Explorer 正式 Start、NavigateToPose、ComputePathToPose 或正式科研 Episode。

## 实施范围

- 复用既有 `RealRosDecisionOracleConfig::before_currency_observation`，未新增第二套 Currency 同步架构。
- 仅在 `TAG_CH2_ONLINE_DECISION_TEST_SEAM` 测试目标中把现有回调接入在线节点；正式 `tag_ch2_online_decision_node` 不启用该宏。
- 新增 Debug 隔离 ROS 测试，装配生产 Explorer 节点、测试接线的生产 Algorithm 在线节点、Fake map/costmap/TF 和 Fake NavigateToPose。
- 未修改 Currency 判断、DP 数学、查询预算、Planner Admission 或 Explorer 正常导航机制。

## 验收矩阵

| requirement_id | production_entrypoint | test_input / assertion | observed_behavior | evidence_type | status |
|---|---|---|---|---|---|
| T1 | `RealRosDecisionOracle::observe_currency()`；OnlineDecisionNode config 接线 | 复用既有回调；测试宏仅存在于专项目标 | worker 在现有观察点暂停，正式生产目标无测试宏 | STATIC_REVIEW + SYNTHETIC_TEST | PASS |
| T2 | Algorithm online request path | 合法 Batch/Request；首个 Currency 观察 | Decision 2 初始输入通过生产在线节点建立，未触发初始失效 | SYNTHETIC_TEST | PASS |
| T3 | `ros_receive_cost()` → `MapSnapshotStore` | 暂停 Final Output 前发送 Costmap content 17 + geometry 变化；释放前等待 | 变化通过 Algorithm 正式 Costmap subscription 消费，随后触发目标失效 | SYNTHETIC_TEST + ORIGINAL_LOG | PASS |
| T4 | `run_decision_cycle()` Final Output Currency | 断言 Result 为 `RESTART_REQUIRED`，reason 含 `FINAL_OUTPUT_CURRENCY_CHECK` 和 `INPUT_REFRESH_REQUIRED` | Decision 2 生产 Result 满足断言 | SYNTHETIC_TEST + ORIGINAL_LOG | PASS |
| T5 | Explorer `receiveTagCh2DecisionResult()` | 断言旧结果不派发、`baseline_fallback=false`、查询数为 0 | Explorer 进入输入刷新恢复，不走 Baseline Fallback | SYNTHETIC_TEST + ORIGINAL_LOG | PASS |
| T6 | Explorer recovery timer → production candidate/request path | 断言第二个 Request 身份与第一请求不同 | 恢复定时器产生新 Batch/Request，未手工递增身份 | SYNTHETIC_TEST + ORIGINAL_LOG | PASS |
| T7 | Algorithm Request subscription → joint snapshot/DP | Decision 3 trace 断言 `submitted_q=0`、`final_dp_attempted=true`、`COMPUTED/CACHE_HIT`、`BASELINE_DP_RESULT` | 新请求完成生产零查询 DP 路径；本次值相同的 DP 结果以 `CACHE_HIT` 记录 | SYNTHETIC_TEST + ORIGINAL_LOG | PASS |
| T8 | Algorithm Result Publisher → Explorer Result Subscription | 断言 Result identity 与第二请求一致 | 正式 ROS Result 链接收并通过身份检查 | SYNTHETIC_TEST + ORIGINAL_LOG | PASS |
| T9 | Explorer Selection Policy → `send_selected_frontier_goal()` | Fake NavigateToPose dispatch count >= 1 | Decision 3 合法 `FALLBACK_SELECTED` 目标实际派发 | SYNTHETIC_TEST + ORIGINAL_LOG | PASS |
| T10 | 同一隔离 ROS 运行 | 统一 CTest run；保存 Request/Result/trace/cleanup | Decision 2 失效、恢复、新请求、新 Result 和 Fake dispatch 可追溯 | ORIGINAL_LOG + STRUCTURED_TEST_RESULT | PASS |

Decision 3 的实际 request identity 由 Explorer 生产调度器维护；本测试从已有合法夹具状态建立 Decision 2，因此恢复请求的数值 ID 不要求等于字面值 3，只要求由生产逻辑生成且与旧请求不同。其 `decision_1_traces.json` 是恢复后的新请求，`decision_2_traces.json` 是失效的旧请求。

## 实际测试

环境：`autonomous-exploration-benchmark:jazzy-harmonic`，ROS Jazzy，Debug，`BUILD_TESTING=ON`，Algorithm SHA `42b9d37f31effbc5547bfdc0236155ac5d3a3cff`，Explorer SHA `cecd7b18b7c63215dabb4aa6f70f1bc81e2e29af`，镜像 ID `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。

- Deterministic chain：`test_tag_ch2_deterministic_ros_chain`，`1/1 PASS`。
- 受影响 ROS adapter：`4/4 PASS`（online admission、decision ROS bridge、real decision oracle、real refreeze）。
- Path Refinement：`16/16 PASS`。
- Explorer：`10/10 PASS`。
- Debug `compile_commands.json`：未发现 `-DNDEBUG` 或 `/DNDEBUG`。
- `git diff --check`：PASS。

原始/结构化证据位于 `TAG_CH2_E2_CURRENCY_DETERMINISTIC_ROS_CHAIN_EVIDENCE/`，包括最终构建日志、专项 CTest 输出、Decision 1/2 审计与 trace、Oracle cleanup 状态、回归日志及身份文件。

## Git 交付自审

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

本轮新增测试、CMake 接线、`tf2_msgs` 依赖和测试接线源码均位于 Algorithm 仓库；Explorer 生产库由当前已核对的 Explorer checkout 提供。Docker/ROS Jazzy/Explorer 为已记录外部或既有仓库依赖。两个历史未跟踪 E1 文件未纳入提交。

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`

本报告不授予真实 ROS 或论文实验资格；本任务结束后停止，等待 GPT 独立源码审查。
