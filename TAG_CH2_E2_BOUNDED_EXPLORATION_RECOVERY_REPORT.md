# TAG_CH2-E2-BOUNDED-EXPLORATION-RECOVERY

## 状态

`INCOMPLETE`。本阶段未达到在线恢复验证或完整探索完成，未授予论文统计资格。

## 已完成的生产修改

Explorer 仓库已提交并推送：

- `8306e9aeb9ee39a1838b31f9eac9629e57f19fa2`：可恢复失败进入定时等待后重新请求决策，同一导航机会上限 4 次，恢复期间不直接派发导航目标。
- `b6e5bab10c858f77da6c43eda9bf034821b716d4`：更新生产回归断言，验证 4 次有界请求且不因批次变化重置机会计数。

恢复分类仅允许结构化原因中明确出现 `INITIAL_CURRENCY_NOT_CURRENT`、`PREPARATION_TIMEOUT`、`DECISION_CURRENCY_CHECK` 或 `RAW_COST` 且 `query_cleanup_confirmed=true` 的结果；未知失败、身份异常和清理未确认仍安全停止。恢复定时器在 Stop 时取消。

## 构建与回归

使用 `autonomous-exploration-benchmark:jazzy-harmonic` 完成 Debug 构建，三个包均编译成功，`NDEBUG` 未定义。实际测试：

- Explorer `test_control_service_and_idle`：修复断言后 PASS。
- Explorer 其余 7 项：PASS。
- ROS adapter 受影响的 `planner_action_executor`、`real_decision_oracle`、`real_refreeze`、`real_decision_probe_support`：4/4 PASS。

T1—T5 的完整生产路径专项测试尚未全部实现；不能以现有 CTest 替代这些要求。

## 真实运行

本轮恢复运行未发送 Explorer Start。Bookstore runner 在启动阶段再次出现 benchmark 进程组残留/生命周期初始化不稳定，未形成 `environment_readiness.json`，已杀死容器内残留并删除容器。原始 attempt 目录保存在：

`/home/robot/TAG_CH2_E2_BOUNDED_EXPLORATION_RECOVERY_20261129/attempt_recovery_01`

因此：

- `RECOVERY_ONLINE_SUPPORT=NOT_VERIFIED`；
- `FULL_EXPLORATION=NOT_COMPLETED`；
- 本轮正式 Explorer Start 数：0；
- 没有新的 ComputePathToPose 或 NavigateToPose 证据。

前序 attempt_02 的两次精化导航仍只作为历史证据，不能替代本阶段恢复验证。

## 尚未完成

1. RealRosDecisionOracle/在线节点的初始冻结 5 秒有界重捕获尚未实现；当前首次失败仍可能在节点前置检查处直接返回。
2. T1—T5 生产调用链反例测试尚未补齐。
3. 需要先修复并验证 benchmark 进程组和 lifecycle 启动清理，再获得新的真实运行授权窗口。
4. 地图、轨迹和 raw Costmap 周期性采集尚未补齐。

本报告不宣称 `COMPLETE`，不授予完整探索资格，不进入其他对照实验。
