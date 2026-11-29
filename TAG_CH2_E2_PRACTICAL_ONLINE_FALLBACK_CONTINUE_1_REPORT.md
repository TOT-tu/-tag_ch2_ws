# TAG_CH2-E2-PRACTICAL-ONLINE-FALLBACK-CONTINUE-1

## 状态

`PARTIAL_PENDING_GPT_REVIEW`。本轮完成基准降级生产路径、离线回归及受控真实运行，但未取得真实 `BASELINE_FALLBACK_SELECTED` 结果或完整探索完成事件；不得授予论文统计资格。

## 源码与构建

- 算法提交：`196408b5391781a76fa96dd5420e645bf5f407e2`。
- Explorer 提交：`e358556e939c5ffdf40930efc1dd15adceae3d81`。
- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`；容器内 ROS 2 Jazzy。
- 本轮使用一个持续编译/运行容器；三包 Debug 构建成功，`compile_commands.json` 未发现 `-DNDEBUG`。
- `test_tag_ch2_decision_cycle`（含 T1/T2）PASS；ROS adapter 4 项受影响 CTest PASS；Explorer `test_control_service_and_idle` PASS。

## 本轮实现

1. `DecisionCycleConfig::baseline_fallback` 进入独立零查询基准 DP 路径；仅容忍 raw Costmap 内容变化，地图 epoch、候选/来源/端点、几何、参数及规划器身份异常仍拒绝；输出矩阵标记为 `BASELINE`。
2. Explorer 请求模式和导航机会状态绑定，每个机会最多一次精化降级；实际目标执行前检查地图范围及 Costmap 阻塞。
3. 修复结构化 `recoverable_raw_cost_change` 被 `HARD_INVALIDATION:*` 包装后无法触发恢复的问题，并修复查询提交前 raw-only 失效被错误归类为普通 `ACTION_FAILURE` 的分类路径。

## 真实运行矩阵

| 尝试 | Readiness | Explorer Start | 结果 |
|---|---|---:|---|
| attempt_01 | PASS | 1（accepted） | 两次 NavigateToPose 成功；raw-only 恢复标志前缀门禁缺陷，未进入 fallback；安全 Stop |
| attempt_02 | PASS | 0 | 清理残留导致重复运行实例，未发送 Start；日志保留 |
| attempt_03 | PASS | 1（accepted） | 两次 NavigateToPose 成功；查询前 raw Costmap 失效最终为 `ACTION_FAILURE:COMPLETED`，修复前未进入 fallback；安全 Stop |

合同上限已用尽：Benchmark 启动 3 次，正式 Explorer Start 2 次。未再重试。

attempt_03 的生产审计实际包含 `decision_3` 的 `raw_cost_changed=true`、`PREPARATION_TIMEOUT` 和 `decision_4` 的 `PRE_SUBMIT_CURRENCY` raw-only 变化；对应完整 JSON、trace、readiness、Stop 及 bag 原件位于仓库外：

`/home/robot/TAG_CH2_E2_PRACTICAL_ONLINE_FALLBACK_CONTINUE_1_ARTIFACTS/`

原始文件 SHA-256 清单在该目录 `SHA256SUMS.txt`。原始 MCAP 不提交 Git。

## 验收边界

- C1：离线独立基准 DP 路径 PASS；真实 fallback 结果 `NOT_VERIFIED`。
- C2：目标阻塞检查及每机会门禁已实现并通过离线回归；真实跨机会 fallback `NOT_VERIFIED`。
- C3：T1/T2 实际生产路径测试 PASS；T3 的真实连续两机会 fallback 证据 `NOT_VERIFIED`。
- C4：readiness、双节点身份和真实 NavigateToPose 闭环 PASS（attempt_01/03）；完整探索完成 FAIL/NOT_COMPLETED。
- `SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`、`FULL_EXPLORATION=NOT_COMPLETED`、`FORMAL_THESIS_STATISTICS=NOT_AUTHORIZED`。

下一次真实运行必须在新的用户授权窗口中复用最终两仓 SHA，并重点确认修复后的查询前 raw-only 失败能发布 `BASELINE_FALLBACK`；本轮不自动进入后续阶段。
