# TAG_CH2-E2-OURS-D9-RECOVERY-TERMINATION-ROOT-CAUSE-CLOSEOUT

状态：`ROOT_CAUSE_LOGICALLY_IMPLIED_PENDING_GPT_REVIEW`

## 1. 范围与身份

本轮只重新读取原始 Episode `TAG_CH2-E2-OURS-PILOT-CONTINUATION-20261208-01`，审查冻结 Explorer 源码和 Runner 生产脚本；没有启动 Bookstore/Gazebo/Explorer，没有发送真实导航或规划 Action，没有修改生产源码或恢复预算。

运行源码：Algorithm `db45581382f2b6b29732f5d1fac92ff76339cd8d`，Explorer `afb52e1cac7e3374589ba6c2ae09d2201c6feade`。本轮仓库审查基准为前置提交 `b0d175321a4ae9f43052a3ebfd68a0f1c8477258`；本轮提交另行记录。

## 2. 最终结论

D9 是第六次 Input Refresh 失败。生产 `receiveTagCh2DecisionResult()` 在 D9 递增计数后应调用 `stop_exploration_session("EXPLORATION_RECOVERY_EXHAUSTED:INPUT_REFRESH_COUNT_LIMIT")`。该停止调用由完整 typed Result、D3 成功 dispatch 后的源码重置语义和 D4—D9 顺序严格推导，但原始日志没有直接记录该调用，因此证据等级是 `EXPLORER_STOP_LOGICALLY_IMPLIED`，不是 `EXPLORER_STOP_OBSERVED`。

Explorer 可能已经停止探索会话，但 Runner 没有识别它：Analyzer 只在日志中搜索 `EXPLORATION_RECOVERY_EXHAUSTED`，而 D9 直接停止分支没有输出该字符串；Monitor 因而持续到 deadline 并写入 `TIME_LIMIT_REACHED`。Explorer 节点仍存活到 Runner cleanup，不等于探索会话仍为 RUNNING。

8 秒单调墙钟预算不能验证，原因是归档缺少首次 Input Refresh 的 `steady_now_ns()` 与 D9 Result 的同一单调时钟对。D9 已满足次数上限，不需要用仿真时间差补证墙钟条件。

## 3. A：D4—D9 状态重建

### Q1：D3 派发 Goal 2 后预算是否重置？

`DERIVED_FROM_VERIFIED_TRANSITIONS`。D3 的 `DECISION_ACCEPTED` 和 Goal 2 accepted 在原始 Explorer 日志中存在；生产 `accept_tag_ch2_decision()` 在 `send_selected_frontier_goal()` 成功后清零 Input Refresh、Non-refresh 和 steady 起点。计数清零本身没有单独运行日志，所以不是直接观察。

### Q2：D4—D9 哪些属于 Input Refresh，哪些属于 Non-refresh？

D4、D5、D6、D7、D8、D9 全部属于 Input Refresh。D5/D7 虽然 Result reason 以 `ACTION_FAILURE` 开头，但 typed `recoverable_raw_cost_change=true`，且 reason 包含 `RECOVERABLE_RAW_COST_CHANGE`；生产 `input_refresh_result_reason()` 明确接受该 token。D4/D8/D9 含 `INPUT_REFRESH_REQUIRED`，D6 含 `RECOVERABLE_RAW_COST_CHANGE`。

### Q3：D5 和 D7 进入哪条分支？

均进入 Input Refresh 分支，不是 Non-refresh。它们会调用 `record_tag_ch2_input_refresh_failure()`、创建 200 ms wall timer，并不会调用 `record_tag_ch2_nonrefresh_failure()`。

### Q4：D9 之后 Input Refresh 失败次数是多少？

D9 处理完成后为 6；D4—D9 分别为 1—6。D9 的第六次递增触发次数耗尽。

### Q5：D9 之后 Non-refresh 失败次数是多少？

0。本轮 D4—D9 没有进入 Non-refresh 分支。

### Q6：是否触发 6 次 Input Refresh 上限？

是，逻辑上确认。D9 后 `count_exhausted=true`。

### Q7：是否触发 8 秒单调墙钟上限？

`NOT_VERIFIED`。不能用 ROS 仿真时间、日志墙钟或 refreeze trace 的局部 steady 时间替代完整的首次刷新到 D9 Result 的 steady elapsed。

### Q8：是否触发 Non-refresh 两次上限？

否；D4—D9 的 Non-refresh 计数为 0。

## 4. B：Explorer 是否主动停止

### Q9：是否有证据证明调用了 `stop_exploration_session()`？

有完整生产转换和 typed 运行输入构成的逻辑证据，但没有直接调用日志：`EXPLORER_STOP_LOGICALLY_IMPLIED`。D9 进入 Input Refresh 分支，计数达到 6，源码随后直接调用带有 `INPUT_REFRESH_COUNT_LIMIT` 的停止函数。原始日志只记录了 D9 request/cancel，没有记录停止 reason。

### Q10：D9 后探索会话是 RUNNING 还是非运行状态？

`NON_RUNNING_LOGICALLY_IMPLIED`。D9 停止函数会把 `exploration_enabled=false` 并重置运行时状态；Explorer 进程之后仍存活到 Runner cleanup，但进程存活不能证明探索会话 RUNNING。没有独立的 session state 事件，因此保留该证据等级。

停止路径还包括 baseline fallback、query cleanup safety 和其他入口；本次 typed Result 与日志没有证据指向这些路径。

## 5. C：Runner 为什么记录 TIME_LIMIT_REACHED

Runner `monitor_e1_runtime.py` 的默认 reason 是 `TIME_LIMIT_REACHED`。它只有在 Analyzer 返回 `recovery_exhausted_observed` 或其他明确条件时提前改变 reason。Analyzer `analyze_e1_runtime.py` 只用正则从 `frontier_explorer.log` 搜索 `EXPLORATION_RECOVERY_EXHAUSTED`。D9 停止分支没有输出该字符串，故 Analyzer 返回 false，Monitor 没有提前停止；最终自然到 deadline，写入 `TIME_LIMIT_REACHED`。

这说明停止事件传播合同不完整，不说明 Explorer 一定继续运行。`runtime_stop_trigger.json`、`runtime_monitor.log` 和 cleanup 证据共同显示 Runner 的实际观测结果是 timeout；Explorer 的内部停止只能由状态转换推导。

## 6. D：Timer 与调度早退

按合同，已确认主动停止解释后，不再把 Timer 或 `try_send_next_goal()` 作为首要历史根因。代码确实在每次未耗尽的 Input Refresh 结果后创建 200 ms timer，并在 callback 中清除 recovery waiting、调用 `try_send_next_goal()`；但本次没有 timer 创建/触发结构化事件。D9 在创建 timer 前就因第六次计数达到上限直接停止，因此 D9 没有后续 timer 调度可供审计。

因此 Q12、Q13：`NOT_VERIFIED / NOT_APPLICABLE_TO_D9_STOP_PATH`。本轮不声称 timer 失效，也不把 scheduler guard 误判为历史根因。

## 7. 其他最终问题

| 问题 | 结论 |
|---|---|
| Q14 首个异常事件 | D2 `POST_QUERY_CURRENCY_CHECK:INPUT_REFRESH_REQUIRED`；D4—D9 是 D3/Goal2 后的新恢复窗口 |
| Q15 D9 后不再产生 Decision 的直接原因 | D9 第六次 Input Refresh 达到次数上限，逻辑上停止探索会话；停止事件未传播给 Runner |
| Q16 下一轮修改哪个生产函数 | 首先是停止事件输出/传播链：`receiveTagCh2DecisionResult()` 的预算耗尽分支、`stop_exploration_session()` 结构化事件、Analyzer/Monitor；不改 Currency 数学 |
| Q17 是否影响第二章方法或安全合同 | 不应影响；建议只补充可观测性与停止原因传播，并保持现有安全分支 |

## 8. 验收矩阵

| ID | 状态 | 实现/入口 | 实际观察或推导 | 证据 |
|---|---|---|---|---|
| G1 | PASS | 双仓身份 | SHA 与 HEAD 已核对 | result JSON |
| G2 | PASS | 原始 Episode | decision 4—9、日志、stop 文件重读 | evidence inventory（前置）与原始根目录 |
| G3 | DERIVED | `accept_tag_ch2_decision` | D3 accepted 后源码清零 | Explorer source + log |
| G4 | PASS | Result typed fields | D4—D9 六条完整记录 | recovery CSV |
| G5 | DERIVED | `record_tag_ch2_input_refresh_failure` | count 0→6 | recovery CSV |
| G6 | PASS | Non-refresh branch | D4—D9 均未进入 | recovery CSV |
| G7 | NOT_VERIFIED | `steady_now_ns` | 起止 steady 证据不完整 | monotonic CSV |
| G8 | LOGICALLY_IMPLIED | receive result budget check | D9 count limit | stop path audit |
| G9 | LOGICALLY_IMPLIED | `stop_exploration_session` | D9 分支直接调用 | source + typed results |
| G10 | LOGICALLY_IMPLIED | exploration session state | `exploration_enabled=false` 由停止函数设置 | source; no direct state event |
| G11 | FAIL | Analyzer/Monitor propagation | stop string未出现在日志 | monitor CSV |
| G12 | PASS | Monitor deadline | timeout文件与日志一致 | runtime_stop_trigger/runtime_monitor.log |
| G13 | PASS | timebase policy | 未使用仿真时间证明8秒 | monotonic CSV |
| G14 | PASS | classification | stop logic 与 runner timeout 分开 | main report |
| G15 | NOT_APPLICABLE | recovery timer | D9在创建timer前停止 | source |
| G16 | NOT_APPLICABLE | scheduler guard | 不是本次首要路径 | source + stop audit |
| G17 | PASS | evidence levels | observed/derived/not verified分离 | all deliverables |
| G18 | PASS | minimum fix | 只建议停止事件传播 | minimum fix |
| G19 | PASS | production source | 未修改 | git diff |
| G20 | PASS | real runtime | 本轮 0 次 | execution record |
| G21 | PASS | evidence preservation | 原始目录未改 | evidence root |
| G22 | PENDING | Git delivery | 本轮提交后核对 | commit/push result |

## 9. 交付边界

本轮没有修改生产代码、没有增加预算、没有调整研究算法。大型原始日志仍保留在仓库外权威目录。建议下一步只在获得审查授权后实施停止事件结构化传播和离线 Analyzer/Monitor 回归；不要直接增加 Input Refresh 次数或墙钟预算。
