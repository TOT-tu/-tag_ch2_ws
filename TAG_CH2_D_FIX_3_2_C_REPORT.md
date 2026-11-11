# TAG_CH2 D-Fix-3.2-C 阶段报告

## 1. 范围、源码与运行边界

开发基准为算法仓库 `5be5124dfb02e87658d9a59ed02ec80792273d5e`；探索器仓库仅以
`43c2d60b926190d615670d38f7d765124f42b037` 的只读源码参与 Debug 构建，未修改。

本阶段新增 `tag_ch2_real_decision_probe` 与 launch 文件，构成一次性、只读的真实
ROS 决策验证入口。它只会输出 `DecisionResult` 与审计 JSON，绝不发送
`NavigateToPose`，不接管探索器导航。

本机核查时没有运行中的 bookstore、探索器、ROS 话题发布器或 Nav2 Action 服务端。
因此没有启动真实 `ComputePathToPose`，也没有伪造 ROS 输入或 Action 结果；本阶段
真实闭环是**部分验证完成**。

## 2. C1--C5：节点、冻结、线程、预算和清理

`tag_ch2_real_decision_probe` 显式使用 `SingleThreadedExecutor`。ROS
线程独占：订阅回调、冻结准备、`RealRosDecisionOracle::ros_tick()`、Action 客户端与
停止/清理推进。冻结后仅创建一个决策工作线程运行：

```text
run_decision_cycle(RealRosDecisionOracle, DecisionCycleConfig, decision_id=1)
```

工作线程不直接操作 `PlannerActionExecutor`。节点状态为
`WAITING_FOR_INPUT -> PREPARING_FREEZE -> FROZEN_READY -> DECISION_RUNNING ->
ACTION_DRAINING -> EVIDENCE_FINALIZED -> EXIT`；一次进程运行只有一个 `run_id` 和一个
逻辑决策。

冻结前，ROS 回调更新唯一的 map/candidate Store；创建 Oracle 后，所有消息经
`ros_receive_occupancy()`、`ros_receive_cost()`、`ros_receive_candidates()` 写入其
互斥保护域。仿真时间回拨经 `ros_notify_time_reset()` 清空当前地图流、提升 epoch，
故旧冻结会以 currency 失效而不能复用。

启动条件为有效正式候选、双地图捕获、联合快照、`RosFrozenDecisionBundle`、完整
`CURRENT` currency、exact-K 可用候选池和匹配的冻结 planner 身份。地图来源声明固定为
`SourceAssociationStatus::NOT_VERIFIED`。节点固定 `B_q=1`、`B_dp=32`、
`max_refreezes=0`；实际提交唯一由执行器 `SUBMISSION_ATTEMPT` 决定，Oracle 不另设
查询预算。

`enable_real_query` 默认 `false`。关闭时，节点在成功冻结后只输出
`REAL_QUERY_DISABLED` 审计，绝不创建或提交 `ComputePathToPose`。开启时才使用既有
`make_rclcpp_planner_action_transport()`，并且请求只能由
`build_frozen_planner_query()` 得到冻结端点。首轮受控参数为
`/compute_path_to_pose`、`GridBased`、`use_start=true`。

周期期限禁止新增查询；ROS 定时器继续推进已提交 Action 的停止与 cleanup。只有工作
线程已经退出且 `ros_idle()` 为真时才 join 工作线程、释放 Oracle 并关闭 ROS。若 cleanup
未确认，既有 `CLEANUP_UNCONFIRMED` 语义保留，不能产生在线首目标或再提交 Action。

## 3. C6--C7：Admission--DP 与审计

节点复用而未改写以下路径：

```text
PlannerActionExecutor completion
  -> gate_planner_result_by_currency
  -> build_planner_observation
  -> admit_cost
  -> OracleQueryResponse
  -> apply_admitted_cost(C_work)
  -> 最终 DP
```

只有 `B3_CURRENT` 或 `ONLINE_ESTIMATE` 且携带合法在线代价时，既有 D-Fix-2 才更新
`C_work`。诊断 refined cost 不直接写矩阵。为审计而新增的只读数据包括：每条 Action 的
冻结请求端点/身份、提交与完成相对时间、Goal 接受状态、终态、Nav2 error code、路径点数、
planning time、cleanup、`at_submit/at_complete/at_use` currency 状态、Admission、诊断与
在线代价；以及 `DecisionResult` 的 `B_q/B_dp`、矩阵 revision、cost trace、最终序列。
`uint64_t` 冻结身份以 JSON 字符串写出。

为精确分离时延，`DecisionResult::dp_compute_duration` 只累计决策线程中查询选择和最终
DP 调用的墙钟时长；Oracle 诊断独立记录 Admission 时长，Action 的 transport elapsed 与
Nav2 planning time 也单独记录。这样 Action cleanup 时间不会混入 DP 统计。

## 4. C8 离线验证

环境：`autonomous-exploration-benchmark:jazzy-harmonic`
(`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`)，
`ROS_DISTRO=jazzy`。在容器 `/tmp/tag_ch2_dfix32c_final4_ws`、只读源码挂载和独立
build/install/log 目录执行：

```bash
colcon build --executor sequential --packages-up-to tag_ch2_ros_adapter \
  --cmake-args -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON \
  -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
ctest --test-dir build/tag_ch2_ros_adapter --output-on-failure
ctest --test-dir build/tag_ch2_path_refinement \
  -R 'test_tag_ch2_(decision_cycle|competition|online_decision|query_selection)' \
  --output-on-failure
```

结果：三包 Debug 构建成功；adapter CTest **8/8 PASS**（包括
`test_tag_ch2_planner_action_executor`、`test_tag_ch2_online_admission` 和
`test_tag_ch2_real_decision_oracle`）；必要 D-Fix-2 核心回归 **4/4 PASS**。两个
`compile_commands.json` 未定义 `NDEBUG`。

另以 `enable_real_query=false`、无 ROS 输入和 `prepare_timeout_s=0.10` 实际启动新节点。
它以退出码 0 结束，生成审计记录：零条地图/候选输入、
`REAL_ACTION_NOT_REQUESTED`、`enable_real_query=false`、`EVIDENCE_FINALIZED`。这证明
默认安全开关和无输入的有界准备退出；它是 `SYNTHETIC_TEST`/启动检查，不是正式候选的
真实冻结验证。

当前源码构建出的 Debug probe 二进制 SHA-256 为：

```text
f34f63348b5a150e508cdf40c8854f85192bb8f1cf3e8b8a3a416d50c2319732
```

该二进制未在 bookstore 部署运行，故不能作为真实运行二进制身份或真实 Action 证据。

## 5. bookstore 与证据等级

| 证据等级 | 状态 | 原因 |
|---|---|---|
| LEVEL-1 `REAL_ACTION_VERIFIED` | `NOT_VERIFIED` | 没有可用 bookstore/Nav2 服务端，未发送真实 Action。 |
| LEVEL-2 `REAL_ADMISSION_VERIFIED` | `NOT_VERIFIED` | 无真实 Action 结果，未发生真实在线 Admission 或 `C_work` 更新。 |
| LEVEL-3 `REAL_DECISION_CLOSED_LOOP_VERIFIED` | `NOT_VERIFIED` | 无 LEVEL-2，未取得真实最终 DP 闭环证据。 |

本报告中的构建、CTest 和默认关闭启动检查分别标记为 `SYNTHETIC_TEST` 或
`STATIC_REVIEW`；真实 ROS/Nav2/bookstore 项均为 `NOT_VERIFIED`。

## 6. 开放事项与下一阶段条件

`OI-02` 严格地图同源认证保持 OPEN，`OI-05` 不因离线链路而缩小，`OI-06` 探索器正式
导航派发端点、`OI-07` 异常 Action 收敛边界、`OI-09` 同一冻结多条有效查询也均保持 OPEN。
本阶段没有修改开放问题台账或探索器。

D-Fix-3.3 仍被真实 LEVEL-1--3 的缺失证据阻断；应先在受控 bookstore 环境依 C8-1 至
C8-4 部署检查、关闭查询预检查，再最多三次独立的单边真实查询运行。不得以本次离线
测试替代该验证。
