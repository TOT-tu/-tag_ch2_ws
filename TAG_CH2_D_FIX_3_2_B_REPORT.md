# TAG_CH2 D-Fix-3.2-B 阶段报告

## 1. 范围与新增接口

基准为算法仓库 `4fb39a3c785d964ddef6f42c6093e6aa5da683d0`。探索器只读参与
Jazzy 构建，保持 `43c2d60b926190d615670d38f7d765124f42b037`，未修改。

新增：

- `tag_ch2_real_decision_oracle.hpp/.cpp`：`RealRosDecisionOracle`，实现
  `DecisionOracle` 的 `now()`、初始冻结、保守 refreeze、currency、风险和查询接口；
- `test_tag_ch2_real_decision_oracle.cpp`：Fake Action Transport 驱动的完整集成测试；
- B3 冻结请求构造支持显式传入 `action_name`、`planner_id`、`use_start`，
  `build_frozen_planner_query()` 使用冻结的 planner 配置，而非默认值；
- `valid_query_response()` 的最小合同修订：允许具有 occupancy-only 使用时证据、
  且无硬失效的 `SUCCESS + ONLINE_ESTIMATE`，仍保留原始 B3 `SUCCESS`。

未修改风险评分、exact-K DP、D-Fix-1 Admission 规则、探索器或真实 Nav2 配置。

## 2. ROS 与决策线程所有权

`RealRosDecisionOracle` 将职责分开：

- ROS 上下文唯一调用 `ros_tick()`，并独占 `PlannerActionExecutor::start()`、
  `tick()`、`request_stop()` 和执行器回调；类记录首个 ROS 线程 ID，拒绝第二个
  上下文驱动执行器。
- 决策工作线程仅执行 `run_decision_cycle()` 和同步 `submit_query()`；它向受互斥
  保护的命令队列写入请求，并以 condition variable 有界等待结果。
- Action 完成信息经单次结果通道返回；worker 超时会请求停止而不直接操作执行器。
  ROS 上下文继续 tick 到终态或 cleanup deadline；关闭也会解除等待，避免无限阻塞。
- 地图和候选 Store 的观察、冻结 currency/风险读取及 Oracle 的 ROS 数据入口由
  `data_mutex_` 保护；没有在持锁期间等待 Action。

集成测试用一个决策工作线程与一个受控 ROS pump 线程模型执行，不启动 rclcpp
执行器、真实 Nav2 或 `NavigateToPose`。

## 3. 冻结、身份、预算与 Admission

初始冻结持有 `RosFrozenDecisionBundle` 的原始 `JointDecisionSnapshot` 指针。首次
使用前 `observe_full_currency()` 必须为 `CURRENT`；硬失效或 `INDETERMINATE` 不会
提供 `DecisionFreezeInput`。本阶段 `acquire_refreeze()` 保守返回空值。

查询仅从 held bundle 经 `build_frozen_planner_query()` 构造，保留冻结端点和完整
planner 身份。冻结 Action endpoint 与 Transport endpoint 不一致时，在发送前返回
`NOT_SUBMITTED`；不会产生 `SUBMISSION_ATTEMPT`。

执行器的 `SUBMISSION_ATTEMPT` 是唯一的实际提交事实。Oracle 不持有独立 `B_q`，
也不调用 `DecisionContext::record_query_submitted()`；D-Fix-2 在收到
`OracleQueryResponse.query_submitted` 后按既有逻辑记账。`SUBMISSION_UNCERTAIN` 仍被
保守报告为已提交，等待 cleanup，并不返回在线有效代价。

对一次完成查询，Oracle 保存 `at_submit`、`at_complete` 和实际 Admission 前的
`at_use` 三份 `FullCurrencyObservation`，使用：

```text
PlannerActionExecutor completion
  -> gate_planner_result_by_currency()
  -> build_planner_observation()
  -> admit_cost()
  -> OracleQueryResponse
  -> run_decision_cycle() / apply_admitted_cost()
```

诊断 refined cost 不会直接写入 `C_work`。只有 D-Fix-1 返回 `B3_CURRENT` 或
`ONLINE_ESTIMATE` 且提供在线代价时才更新工作矩阵。严格来源认证继续为
`NOT_VERIFIED`。

## 4. B1–B6 合成集成测试

全部测试调用真实 `run_decision_cycle(RealRosDecisionOracle, ...)`：

| 场景 | 结果与主要证据 |
|---|---|
| B1 正常 Action 成功 | PASS：1 次发送，冻结 `NonDefaultGrid`/`use_start=false` 实际传入请求；`B3_CURRENT`；非零绕行代价使 `cost_before != cost_after`，`matrix_revision=1`，DP 重算并得到 `ONLINE_SELECTED`。 |
| B2 occupancy 单独变化 | PASS：`at_submit`/`at_complete` 为 CURRENT；使用前更新 occupancy；原始 B3 保持 SUCCESS，Admission 为 `ONLINE_ESTIMATE`，工作矩阵合法更新。 |
| B3 raw Costmap 变化 | PASS：硬失效；无 `cost_update_trace`，最终无可派发首目标，停止原因为 `HARD_INVALIDATION`。 |
| B4 planner/endpoint 不一致 | PASS：发送次数 0、`submitted_q=0`，发送前安全拒绝。 |
| B5 cleanup 未确认 | PASS：1 次提交、1 次取消、预算不退还；`QUERY_CLEANUP_UNCONFIRMED` / `CLEANUP_UNCONFIRMED`，没有首目标或后续查询。 |
| B6 同一逻辑周期预算 | PASS：occupancy 更新未创建新 decision/freeze；`submitted_q=1`、`phase1_used=1`、`refreeze_count=0`。 |

原有 `STALE + ONLINE_ESTIMATE` 回归继续由 `test_tag_ch2_decision_cycle` 通过；新增
B2 覆盖合法的 `SUCCESS + ONLINE_ESTIMATE` 合同。

## 5. 构建与回归证据

环境为 `autonomous-exploration-benchmark:jazzy-harmonic`，镜像 ID
`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`，
`ROS_DISTRO=jazzy`。在容器 `/tmp` 独立目录、只读源码挂载下构建：

```bash
colcon build --packages-select frontier_exploration_ros2 \
  tag_ch2_path_refinement tag_ch2_ros_adapter \
  --cmake-args -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON \
  -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
```

`compile_commands.json` 中的 `test_tag_ch2_real_decision_oracle.cpp`、
`test_tag_ch2_decision_cycle.cpp`、`test_tag_ch2_online_admission.cpp` 均含 `-g`，
且未定义 `NDEBUG`。

- RealRosDecisionOracle B1–B6：6/6 PASS；
- ROS adapter CTest：8/8 PASS；
- 受影响核心回归：`competition`、`online_decision`、`query_selection`、
  `decision_cycle`，4/4 PASS。

证据等级为 `SYNTHETIC_TEST` 与 `STATIC_REVIEW`。真实 Nav2 Action、真实 planner
内部配置/Costmap 一致性、bookstore 单边闭环和真实规划代价进入 `C_work` 均为
`NOT_VERIFIED`，留待 D-Fix-3.2-C。OI-02、OI-05、OI-06、OI-07、OI-09 未关闭。
