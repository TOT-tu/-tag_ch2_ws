# TAG_CH2-E2 Baseline Fallback Recovery Contract V1

本文件是下一阶段的最小实现合同，不是本轮自动 Fallback 的授权。本轮没有修改生产机制，也没有启动真实运行。

## 1. 进入条件

仅当以下条件全部成立时，才允许构造显式 `REQUEST_MODE_BASELINE_FALLBACK` 请求：

1. 当前 Ours Decision 已完成安全清理，且不存在活动 Planner action、未确认 cleanup 或未确认 Stop。
2. 失败原因是 `fresh_input_reentry_eligible(full_currency)` 为真，且本次失败至少包含 `raw_cost_changed`；不得以查询失败、Candidate 拒绝、Epoch、Geometry、参数、Planner 配置、Fence、Source 缺失或身份不一致触发。
3. 使用失败前同一正式 Candidate identity、同一 session/batch 资格和最新可捕获正式 Map；不能复用旧联合快照，也不能接受 stale Planner 结果。
4. 重新执行完整 `baseline_currency_eligible()`；其结果必须为真。Raw-only 变化可以满足该谓词，Occupancy 变化不能满足。
5. 本次 episode 的 Fallback 次数为 0，且 Ours 连续 refresh 已达到合同指定的单次边界；不使用“失败多次”作为无界模糊条件。

## 2. 明确拒绝条件

任何一个以下条件成立，必须保持 `NO_VALID_DECISION` 或既有安全停止路径：

- `INDETERMINATE`、Occupancy/Map Epoch/Geometry/Candidate/Endpoint/参数/Planner/Fence/Source 任一不合格；
- active action、cleanup 或 Stop 状态不明；
- 无完整正式 Candidate 或无法构造最新 Joint Snapshot；
- Fallback 已使用过一次；
- 不是由可恢复正式输入变化引起；
- Fallback 请求不是显式 request mode，或其 query budget 不是现有合同的 `0`；
- Baseline DP 输出完成后再次观察到不允许的输入变化。

## 3. 输出和统计

Fallback 必须独立记录：`FALLBACK_REQUESTED`、`BASELINE_CURRENCY_ELIGIBLE`、`FALLBACK_SELECTED`、`FALLBACK_REJECTED`、`FALLBACK_DISPATCHED` 或对应拒绝原因。结果不得标记为 `ONLINE_SELECTED`，不得计入 Ours Phase 1/Phase 2 查询参与或风险—敏感性精化。

正常 Ours 仍必须优先执行；Fallback 成功不代表 Ours 连续性问题已被修复。正式报告必须同时给出 Ours attempt、Fallback attempt、触发原因、资格结果、DP 结果、目标派发和后续 Navigation 状态。

## 4. 循环和边界

- 单个 episode 最多一次 Fallback。
- Fallback 失败不得再次自动 Fallback，也不得增加 Input Refresh count、wall-time、Planner query 或 DP budget。
- Fallback 成功后不得自动宣称恢复为 Ours；下一个 Ours Decision 必须重新走正式 Candidate、Joint Snapshot 和完整 Currency。
- Heuristic 与 Ours 继续共用同一底层安全资格函数。

## 5. 必须先通过的验证

- Raw-only stale：允许进入 Baseline 资格，零 Planner 查询，形成明确 `FALLBACK_SELECTED`。
- Occupancy、Epoch、Geometry、Candidate 或 Planner identity 变化：拒绝。
- stale Planner query result：不得采用。
- active action/cleanup 不确定：拒绝。
- Fallback 后再次请求：拒绝，证明单次边界。
- Ours、Fallback 模式标签、预算和结果统计互不混淆。

上述为下一阶段代码和确定性测试的最小范围；真实 Bookstore 验证仍需另行授权并重新执行全部运行门禁。
