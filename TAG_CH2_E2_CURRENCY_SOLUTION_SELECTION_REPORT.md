# TAG_CH2-E2 Currency Continuity Solution Selection

状态：`ROUTE_B_PREFERRED_FOR_BOUNDED_RECOVERY`

本轮只进行源码核查、生产测试复用和 74003 有界离线资格验证。没有启动新的 Bookstore、Gazebo、Explorer Start、NavigateToPose 或 ComputePathToPose；没有修改生产源码、Currency 规则、Input Refresh 预算或 Ours 算法。

## 1. 身份和范围

- Algorithm 当前 HEAD：`6348a157eb9076ca3ac699f8d340094bf2c5b08c`
- 74003 实际运行 Algorithm SHA：`8c1f57eff046accefe2321fe0d74b020f8158887`
- Explorer：`ec26b870c93dc75aa5c8e33da1f51a1a8bfa81e5`
- 证据：`TAG_CH2_E2_OURS_BOOKSTORE_CURRENCY_CONTINUITY_74003_EVIDENCE/attempt_01`

冻结不变量仍为 `M=12,K=8,Bq=3,Bdp=32,alpha=0.4,max_refreezes=0,Input Refresh count=6,wall-time=8.0s`。

## 2. Route A 的实际入口判定

`perform_refreeze()` 在调用 `acquire_refreeze()` 前执行：

```text
context.refreeze_count >= context.max_refreezes
```

当前 Ours 配置 `max_refreezes=0`，因此 74003 中出现 `MAX_REFREEZES_REACHED` 时，`RealRosDecisionOracle::acquire_refreeze()` 不会被调用。这确认原 Route A 不能覆盖 D3、D5、D6、D8、D9 的主要 Decision 内 Refreeze 路径。

跨 Decision 路径则已经具备：接收正式 Candidate batch、捕获最新 Map、构建 Joint Snapshot、Preparation 重试和完整 CURRENT 检查。检查到的具体入口为 `tag_ch2_online_decision_node.cpp::handle_request/process_request`。74003 没有提供“相同输入更新序列下当前实现错过合法稳定窗口，而仅调整 Preparation 状态转移即可成功”的证据。

因此本轮结论为：`ROUTE_A_NO_DEMONSTRATED_LIVENESS_GAIN`。不继续增加屏障、日志或抽象层，也不修改 `max_refreezes`。

## 3. Route B 有界资格验证

生产 `baseline_currency_eligible()` 的完整条件被逐项复用：非 `INDETERMINATE`，且 Occupancy、Epoch、Geometry、Candidate、Endpoint、Explorer 参数、本地参数、Planner 配置、Source 和 Fence 均未变化。Raw Costmap 变化本身不被该 Baseline 资格函数排除；这不是把“Occupancy 未变化”简化成充分条件。

74003 的 Raw-only stale 记录如下：

| Decision | Raw-only stale | Occupancy changed | Baseline Currency eligibility | Dispatch |
|---:|---|---|---|---|
| D5 | 否 | 是 | `NOT_ELIGIBLE` | `NOT_VERIFIED` |
| D6 | 是 | 否 | `ELIGIBLE` | `NOT_VERIFIED` |
| D7 | 是 | 否 | `ELIGIBLE` | `NOT_VERIFIED` |
| D8 | 是 | 否 | `ELIGIBLE` | `NOT_VERIFIED` |
| D9 | 是 | 否 | `ELIGIBLE` | `NOT_VERIFIED` |
| D10 | 是 | 否 | `ELIGIBLE` | `NOT_VERIFIED` |

结论是 `ELIGIBILITY_VERIFIED_DISPATCH_NOT_VERIFIED`：历史运行是 Ours request mode，未实际派发 Baseline fallback；仅能证明 D6—D10 的对应 stale 观察满足现有 Baseline 资格，不能补造完整候选、DP 或目标派发结果。

## 4. 最终选择

| 方案 | 是否保持安全 | 是否证明活性改善 | 74003 适用性 | 下一步 |
|---|---|---|---|---|
| Route A | 是 | 否 | 主要路径在 `perform_refreeze` 门禁前结束；跨 Decision 未发现遗漏窗口 | 淘汰，不继续开发 |
| Route B | 是，沿用现有完整资格和零查询显式模式 | 资格层面支持有界恢复；历史派发未验证 | D6—D10 Raw-only stale 类别适用；D5 不适用 | 进入独立 Fallback 触发合同，仍需另行授权实现 |
| Route C | 可保持安全，但尚无必要性证据 | 未验证 | 只有 A/B 都不能提供安全有界恢复时才进入 | 暂不进入 |

`PREFERRED_NEXT_ROUTE: ROUTE_B_PREFERRED_FOR_BOUNDED_RECOVERY`

`WHY_THIS_ROUTE:` D6—D10 的 Raw-only stale 观察满足生产 Baseline 资格谓词，且已有显式零查询 Baseline 结果路径；这能形成有界恢复候选，而不接受 stale Planner 结果。

`WHY_NOT_THE_OTHERS:` Route A 未证明相同输入下的合法 Decision 数量或失败率改善；Route C 的决策相关 Currency 改造在现有安全 Baseline 尚可覆盖一类失效的情况下尚未被证明必要。

`MINIMUM_NEXT_IMPLEMENTATION:` 只实施独立、显式、有限次、可审计的 Baseline fallback 触发合同；不在本轮自动启用。

## 5. 关键限制

Fallback 不得被记为 Ours 的风险—敏感性精化结果。正式实验必须分别统计 Ours、Fallback、触发原因、资格拒绝原因和派发结果；Fallback 不能绕过 Occupancy、Epoch、Geometry、Candidate、参数、Planner 或其它现有安全条件，也不能与 Input Refresh 无限循环。

本轮交付完成后停止，不自动进入 Bookstore 实验。
