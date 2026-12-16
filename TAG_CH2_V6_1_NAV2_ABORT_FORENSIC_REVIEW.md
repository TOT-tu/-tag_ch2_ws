# TAG_CH2_V6_1_NAV2_ABORT_FORENSIC_REVIEW

## 1. 复核对象与证据来源

- **只读取证目录**: `/home/robot/TAG_CH2_V5_BOOKSTORE_ROLLING_DECISION_REAL_PILOT_20261216/attempt_01`
- **对应试点编号**: Run `86207` (`TAG_CH2_V5_BOOKSTORE_ROLLING_DECISION_S0_86207`, `session_id="frontier-explorer-1797398802910010294-1"`)
- **实际核查文件**:
  - `episode/decision_1.json`, `episode/decision_1_traces.json`
  - `episode/decision_2.json`, `episode/decision_2_traces.json`
  - `episode/decision_3.json`, `episode/decision_navigation_closure_summary.json`
  - `episode/frontier_explorer.log`, `episode/benchmark.log`, `episode/tag_ch2_online.log`
  - `episode/oracle_cleanup_status.json`, `episode/nav_diagnostic/observer_status.json`
- **因果判断最终结论**: `NAV2_ABORT_ROOT_CAUSE=UNRESOLVED`

---

## 2. Run 86207 关键事件时间线重构（ROS Sim/Wall 日志时间戳与决策偏移）

| 阶段 | 时间戳 / 相对偏移 | 事件主体 | 观测到的原始事实 |
|---|---|---|---|
| 启动与准备 | `1797398782.560138781` | `planner_server-5` (`global_costmap`) | `StaticLayer: Resizing costmap to 203 X 139 at 0.050000 m/pix` |
| 探索会话启动 | `1797398819.506502482` | `frontier_explorer-1` | 发布 `EXPLORATION_STARTED`（`sim_time_ns=29650000000`） |
| 决策 1 发起 | `1797398821.411275523` | `frontier_explorer-1` | `TAG_CH2 decision requested; original MRTSP dispatch is suspended` |
| 决策 1 查询 1–4 | 相对于 `freeze` 基准偏移（ns）：<br>Q1 `sub=24237367`, `comp=30192193`, `used=49476605`<br>Q2 `sub=74320374`, `comp=75939299`, `used=99811530`<br>Q3 `sub=124252407`, `comp=126188050`, `used=150247348`<br>Q4 `sub=174243539`, `comp=175786740`, `used=199361331`（末条 `completed_at_offset_ns=175786740` 即 `175.79 ms`，`used_at_offset_ns=199361331` 即 `199.36 ms`） | `tag_ch2_online_decision_node` (`decision_1_traces.json`) | M=2 共 4 条 `ComputePathToPose` 查询（`0->1, 0->2, 1->2, 2->1`），全部 `original_b3_status="SUCCESS"`、`admission_kind="B3_CURRENT"`、`action_terminal_confirmed=true`、`cleanup="NOT_REQUIRED"`、`query_cleanup_confirmed=true`（`submitted_q=4`） |
| 决策 1 接纳与派发 1 | `1797398821.672408137` | `frontier_explorer-1` | `TAG_CH2 DECISION_ACCEPTED ... batch=2 decision=1 opportunity=1 attempt=1 sequence_index=0 source_index=0 dispatch_id=1`（注：此处的 `batch=2` 为旧版 next batch id 错位现象） |
| `NavigateToPose` 接受 | `1797398821.673566823` | `frontier_explorer-1` | `dispatch_id=1 NavigateToPose goal accepted goal_uuid=fcfa2b4796e64c910f508af90c257d86` |
| Nav2 开始导航 | `1797398821.674865291` | `bt_navigator-8` | `Begin navigating from current location (-0.00, 0.00) to (2.27, 1.12)` |
| 控制器收标并轨迹跟踪 | `1797398821.696162891` – `1797398823.776517903` | `controller_server-3` | 接收目标并在 `1797398822.736424323`、`1797398823.776517903` 两次接收新路径 `Passing new path to controller.` |
| 导航期间 Costmap Resize | `1797398822.783182296` – `1797398824.449816754` | `planner_server-5` / `rviz2-1` | `global_costmap` 连续 4 次输出 `StaticLayer: Resizing costmap to 203 X 177 at 0.050000 m/pix`（紧邻此前 139 行扩展至 177 行） |
| **Nav2 内部 Planner 超时** | `1797398824.767751704` | `bt_navigator_navigate_to_pose_rclcpp_node` | `[WARN] Timed out while waiting for action server to acknowledge goal request for compute_path_to_pose` |
| **NavigateToPose ABORT** | `1797398824.790587616` – `1797398824.792176748` | `bt_navigator-8` | `Failed to get result for follow_path in node halt!` → `[navigate_to_pose] [ActionServer] Aborting handle.` → `Goal failed` |
| 导航终止与决策 2 启动（Run 86207 历史日志交错顺序） | `frontier_explorer.log:25` `1797398824.792410599`<br>`frontier_explorer.log:26` `1797398824.856410493`<br>`frontier_explorer.log:27` `1797398824.856488430` | `frontier_explorer-1` | 第 25 行先收到 `tag_ch2_refinement finished with status 6, error_code=0, error_msg=''`（`ABORTED` 终态）；第 26 行（`64.00 ms` 后）打印 `TAG_CH2 decision requested; original MRTSP dispatch is suspended`（历史代码在结果回调内同步触发下一轮 `decision_2` 请求并先行打日志）；第 27 行（紧随第 26 行 `77.9 us` 后）再打印旧派发汇总日志 `TAG_CH2 dispatch_id=1 NavigateToPose terminal_status=6 goal_uuid=fcfa2b4796e64c910f508af90c257d86` |
| 决策 2 结构失效 | `1797398825.497596643` | `tag_ch2_online` / `frontier_explorer` | `decision_2` (`batch=2`, `sub_q=11/16`) 在第 11 条查询期间遇到 Costmap 从 `203x177` (`origin_y=-1.27691`) 扩展至 `203x178` (`origin_y=-1.29194`)，触发 `geometry_incompatible=true` (`HARD_INVALIDATION:COMPLETED:FULL_PLANCOST_ROLLING_STRUCTURAL_RESULT_INVALID`)，Explorer 撤回决策 |
| 决策 3 与派发 2 | `1797398826.426152993` – `1797398838.555245375` | `frontier_explorer-1` | `decision_3` (`16/16` 完成，`matrix_revision=16`) 派发 `dispatch_id=2` (`goal_uuid=6ac04239e56c0293ea13f1df438d02d7`)；至 `1797398838.359` 因接近目标 `< 0.50 m` (`0.23 m`) 被抢占取消 (`terminal_status=5`) |
| 后续决策耗尽恢复 | `1797398838.555181236` – `1797398840.417634322` | `frontier_explorer-1` | `decision_4..6` 因 `RECOVERABLE_RAW_COST_CHANGE` 与 `FULL_PLANCOST_ROLLING_STRUCTURAL_RESULT_INVALID` 触发 `EXPLORATION_RECOVERY_EXHAUSTED:NONREFRESH_FAILURE_LIMIT` 停机 |

---

## 3. 重点边界区分：TAG_CH2 查询 vs Nav2 行为树内部查询

1. **TAG_CH2 主动发起的 `ComputePathToPose`**:
   - 在 `decision_1` 期间共发起 4 次（对应 `M=2` 有向关系），全部在 Explorer 接收决策结果（`1797398821.672408137`）**之前**完成并返回 `SUCCEEDED`，没有任何残留悬空查询。
   - 在 `dispatch_id=1` 导航执行窗口（`1797398821.674865291` 至 `1797398824.792176748`）内，**没有**任何 TAG_CH2 决策请求或 TAG_CH2 主动 Planner 查询在途。
   - 后续 `decision_2` 在 `1797398824.856+` 才启动，完全发生在 `NavigateToPose` ABORT 之后。
2. **Nav2 行为树内部发起的 `compute_path_to_pose`**:
   - `1797398824.767751704` 的报错明确源自 `bt_navigator_navigate_to_pose_rclcpp_node`，属于 Nav2 BehaviorTree 按周期重规划内部发起的 `compute_path_to_pose` Goal Ack 超时，而非 TAG_CH2 节点发起的查询失败。

---

## 4. 六个核查核心问题逐项回答

1. **首次 `NavigateToPose` 派发时是否仍有 TAG_CH2 未完成查询？**
   - **否**。`decision_1_traces.json` 证实 `decision_1` 的 4 条查询全部 `raw_action_terminal="SUCCEEDED"`、`action_terminal_confirmed=true`、`query_cleanup_confirmed=true`；Explorer 在决策完成回调内方才接受并派发 `dispatch_id=1`。
2. **导航进行期间是否开始了新的 TAG_CH2 矩阵计算？**
   - **否**。在整个 `dispatch_id=1` 执行期间（`1797398821.674` 至 `1797398824.792`），`frontier_explorer.log` 未发出任何新的 `TAG_CH2 decision requested`，直至 `dispatch_id=1` 终止（`1797398824.856`）后才请求 `decision_2`。
3. **是否存在可信的 Goal UUID、时间戳或请求身份支持？**
   - **部分存在**。`NavigateToPose` 有完整 Goal UUID（`fcfa2b4796e64c910f508af90c257d86`）及 `frontier_explorer.log` / `benchmark.log` 对齐时间戳；`decision_1_traces.json` 四条查询均记录了以单次 `freeze` 为基准的 `submitted_at_offset_ns` / `completed_at_offset_ns` / `used_at_offset_ns`（分别为 `24237367/30192193/49476605`、`74320374/75939299/99811530`、`124252407/126188050/150247348`、`174243539/175786740/199361331` ns），确认 4 条查询均于各自 `completed_at_offset_ns` 达成成功终态，但其未保存 TAG_CH2 侧发往 Planner 的独立 ROS Goal UUID 串及与 `/clock` / `benchmark.log` 的统一绝对时钟对齐锚点。另 `frontier_explorer.log:25–27` 显示：`1797398824.792410599` 收到 `status 6`，`1797398824.856410493` 打印 `TAG_CH2 decision requested`，`1797398824.856488430` 才打印旧派发 `terminal_status=6`；这是历史版本回调内同步触发下一轮请求后再打印汇总日志造成的顺序。因此，现有证据仅支持“首轮 4 条查询均有成功终态、首次导航窗口内未见新 TAG_CH2 决策请求”，**不能**宣称已排除全部底层并发或证实 Planner 资源竞争，且严禁为此补跑新真实 Episode，维持 `NAV2_ABORT_ROOT_CAUSE=UNRESOLVED`。
4. **内部 Planner 超时之前有哪些并发活动？**
   - 在 `1797398824.767751704` 超时警告前的 `2.0s` 内，`planner_server` 的 `global_costmap` 在 `1797398822.783`、`1797398823.116`、`1797398823.450`、`1797398824.449` 连续四次触发 `StaticLayer: Resizing costmap to 203 X 177`，同时 `controller_server` 于 `1797398822.736` 和 `1797398823.776` 持续跟踪新路径，SLAM/Gazebo/RViz 与 Nav2 多线程共享 CPU 与 Costmap 更新锁。
5. **现有证据是否足以确定因果关系？**
   - **不足以确定**。因为 TAG_CH2 在首次导航期间并未运行任何 `ComputePathToPose` 查询，现有证据**不支持**“TAG_CH2 并发查询资源竞争导致 Nav2 首次 ABORT”的归因；同时也没有 `planner_server` 内部互斥锁耗时或 DDS/Executor 线程栈快照来证实“Costmap Resize 必然阻塞了 Action Server Ack”。因此结论严格维持 `NAV2_ABORT_ROOT_CAUSE=UNRESOLVED`。
6. **下一次真实诊断还缺少哪些观测？**
   - 若未来获批开展真实诊断实验，建议补充只读诊断项（不改 Nav2 参数或 BT 结构）：
     - `planner_server` 与 `bt_navigator` 的 `rclcpp`/Nav2 `DEBUG` 级别 executor/callback 延时与 `global_costmap` 锁等待采样；
     - 在 `PlannerActionExecutor` 审计轨迹中记录每条查询的底层 Action `goal_uuid` 十六进制串及与 `observer_clock_anchors` 对齐的 ROS/Monotonic 时间戳；
     - 容器在导航启动前后 CPU/调度抢占快照及 DDS discovery/ack 往返延迟统计。
