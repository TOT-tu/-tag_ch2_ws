# TAG_CH2_V6_1_PRODUCTION_REBUILD_FIX_REPORT

## 1. 任务目标与结论摘要

- **阶段标识**: `TAG_CH2_V6_1_R2_PREPILOT_REWORK`（含初始 V6.1、`R1` 与 `R2` 试点前全链路截止期限及闭环重建返工）
- **开发分支**: `feature/ch2-v6-clean-rolling-exploration`
- **基准提交（R2 起点 / R1 基线 / 初始 V6）**:
  - Algorithm (`/home/robot/tag_ch2_ws`): R2 起点 `79d0c9d5191a5c67600d466ab76c68faf4f0f872`（R1 起点 `3ea4f3f4e227010b540c42eca55e2977af4c8950`，V6 基线 `baec3e64d8fc60858d5df8edcccaa8d419d04b22`）
  - Explorer (`/home/robot/frontier_exploration_ros2`): 已交付提交 `ff99fdab3834e3d8c92b737b80cac94079f55b58`（本阶段只读未改，R1 起点 `7dc7ea2b19574bdda62c33837bd9a1dca0aa9a87`，V6 基线 `812757efbc79af5e1ede90ccce2f382302d0fc47`）
- **Explorer 最终交付提交 SHA**: `ff99fdab3834e3d8c92b737b80cac94079f55b58`
- **总体结论**:
  - 在 R1 8 项返工（`R01–R08`）基础上，已完成 V6.1 R2 试点前两项核心修复：
    1. **R04 统一单调 `decision_deadline` 全链路贯彻**: 先在未改 R1 基线 `79d0c9d5` 复现缺陷（`REPRO1_SERVER_LATE_READY: sent=1 counter=1 query_submitted=1 b3_status=1` 与 `REPRO2_INFLIGHT_DEADLINE: sent=1 cancels_at_120ms_past_60ms_deadline=0 total_cancels_after_500ms_wait=1`），随后将同一单调 `decision_deadline` 贯穿 `DecisionCycleConfig` / `DecisionOracle::decision_deadline()`、`RealRosDecisionOracle` 队列等待/服务器就绪检查（严格位于 episode 预算 CAS 递减与 `send_goal` 之前）、在途 `ros_tick()` 无锁触发 `executor_->request_stop()`、`confirm_cleanup()`（未确认即转 `SAFETY_BLOCKED` 并阻断后续查询），以及 `OnlineDecisionNode::finalize_completed_request()` 发布前最后门禁（拦截超期、Cancel、`Costmap` 几何变化，仅放行纯内容更新，并在决策与 trace 双审计 JSON 记录 `core_selected`、`publish_stage_rejected`、`published_full_plancost_status`、`discarded_query_count`）。
    2. **R03 / B07 真实 `FrontierExplorerCore <-> OnlineDecisionNode` 闭环两轮重建验收**: 消除第 2 轮 `BundleSetup` 注入捷径，使真实 `FrontierExplorerCore` 经 `to_ros_message()` 导出 `batch_1` 并向 `OnlineDecisionNode` 发起 `decision_id=1`，第 11 次查询后触发 `FULL_STATUS_MAP_REBUILD_REQUIRED` 回传 Explorer（0 派发、批次失效、定时重建、旧回调失效），更新地图与重排候选后由真实 Explorer 导出 `batch_2` 与 `decision_id=2` 完成 `16/16` 矩阵（`K_eff=4`，累计 `27` 次查询）并仅派发第 2 轮首目标；双审计与 trace JSON 回读对账通过，并附带旧 `batch_id` 与篡改目标坐标反例验证。
  - 已完成 88 项强制验收（`A01–F12`）、R1（`R01–R08`）与 R2 增补回归：Python E1/E2 预检单元测试 `33/33 OK`、宿主机 Core Debug（`20/20`，`ndebug_matches=0`）、隔离 Jazzy Docker Debug 三包全量构建与回归（`frontier_exploration_ros2` `13/13`、`tag_ch2_path_refinement` `20/20`、`tag_ch2_ros_adapter` `23/23`，含 `TIMEOUT 30` `test_tag_ch2_v6_1_r2_prepilot_rework` 运行 `3.98s`，各包 `ndebug_matches=0`）。
  - 本阶段**未执行**任何真实 Gazebo、Explorer Start、`ComputePathToPose` 或 `NavigateToPose` 运行（`REAL_*_EXECUTED = NO`）；`NAV2_ABORT_ROOT_CAUSE=UNRESOLVED`；静态 S0 `validate()` 结果为 `PASS_STATIC`、`actual_ros_parameter_readback=NOT_RUN`。
- **交付门禁自检**:
  - `RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`
  - `ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`
  - `SKILL_SOURCE_PATH`: `/home/robot/tag_ch2_ws/.agents/skills/tag-ch2-delivery/SKILL.md`
  - `SKILL_SOURCE_SHA256`: `1f5869bfe21f08498673e081fb62416ffa93b826e05d0a3b28a773772c2007f2`
  - `SKILL_ACTIVE_PATH`: `/home/robot/tag_ch2_ws/.agents/skills/tag-ch2-delivery/SKILL.md`
  - `SKILL_ACTIVE_SHA256`: `1f5869bfe21f08498673e081fb62416ffa93b826e05d0a3b28a773772c2007f2`
  - `SKILL_POLICY_MARKER_FOUND`: `TAG_CH2_ROS_RUNTIME_POLICY_V2, TAG_CH2_BOUNDED_RECOVERY_POLICY_V1, TAG_CH2_DELIVERY_EVIDENCE_POLICY_V1, TAG_CH2_ACCEPTANCE_INTEGRITY_POLICY_V1`
  - `SKILL_CONTENT_MATCH`: `true`
  - `SKILL_RUNTIME_ACTIVATION`: `VERIFIED_READ_IN_SESSION`

---

## 2. 修改前后生产调用图对比

### 2.1 修复前（V6 遗留耦合路径）

```text
Explorer (candidate_export: batch_id=tag_ch2_next_batch_id_ 错位+1)
  │
  ▼ TagCh2DecisionRequest
tag_ch2_online_decision_node
  ├─ full_plancost_mode_ 允许 REQUEST_MODE_BASELINE_FALLBACK
  ├─ planning_horizon_ 未稳定传递 configured_K=8
  ▼
run_full_plancost_rolling_decision()
  ├─ validity_probe: width += 1U, frame_matches = !geometry_incompatible (将尺寸变化误判为 frame 不兼容)
  ├─ rebuild_input: 调用旧版 oracle.acquire_refreeze() + activate_refreeze() (隐式带入旧版 Currency 限制)
  ├─ query_callback: 直接赋值 verified = current.* (伪验证，未绑定实际 Planner 返回身份)
  ├─ cleanup_callback: [] { return true; } (无条件返回 true 占位)
  └─ run_full_plancost(): 未在重建循环内按新候选重新枚举 M² 关系；未区分单轮矩阵计数与 Episode 预算
  │
  ▼ finalize_completed_request
reason.find(...) 推导 full_plancost_status（可能与核心决策状态或 ROS 候选解析矛盾）
  │
  ▼ TagCh2DecisionResult
FrontierExplorerCore::handle_tag_ch2_decision_result()
  ├─ reason.find(...) 路由恢复/失败分支
  ├─ PARTIAL_MATRIX_UNUSABLE 可能在配置未隔离时触发旧版 Baseline Fallback
  └─ 重建触发前未统一清理旧快照与未确认 Action 门禁
```

### 2.2 修复后（V6.1 独立单快照闭环路径）

```text
Explorer (candidate_export: 记录 tag_ch2_last_exported_batch_id_, 对齐单快照 batch_id)
  │  (cancel_request_in_progress / goal_state != IDLE 门禁保护)
  ▼ TagCh2DecisionRequest (batch_id, session_id, decision_id, source_indices, parameter_fingerprint)
tag_ch2_online_decision_node
  ├─ full_plancost_mode_ 显式拒绝 REQUEST_MODE_BASELINE_FALLBACK
  ├─ 完整保留 planning_horizon_ (configured_K=8)
  ▼
run_full_plancost_rolling_decision(oracle, config, decision_id)
  ├─ 独立初始冻结单快照（仅允许同源同快照，禁止旧版 acquire_refreeze/activate_refreeze）
  ├─ validity_probe: OracleCurrencyObservation -> RollingDecisionValidity::classify_detail()
  │     ├─ 明确分离 frame_incompatible vs occupancy/costmap geometry vs content version
  │     └─ 在 初始 / pre-submit / post-query / pre-DP 四点探测有效性
  ├─ query_callback -> RealRosDecisionOracle:
  │     ├─ CAS 检查 episode_submitted_queries 剩余预算 -> RESOURCE_EXHAUSTED
  │     ├─ 绑定底层 PlannerActionExecutor 返回的 verified_session_id/batch_id/query_id/endpoints/frame
  │     └─ 结构性失效/身份错位/Cleanup超时分别映射独立终态，不降级为普通 Planner 失败
  ├─ cleanup_callback -> RealRosDecisionOracle::confirm_cleanup(deadline)
  │     └─ idle_cv_ 等待真实活跃/撤销 Action 确认 IDLE，超时或不确定 -> SAFETY_BLOCKED
  └─ run_full_plancost():
        ├─ 几何变化在离线循环内触发废弃旧矩阵并重新枚举 M² 有向关系 + 重算 K_eff=min(K, M)
        └─ 生产主控在 MAP_REBUILD_REQUIRED 退出前确保旧查询 Cleanup 已确认
  │
  ▼ populate_tag_ch2_decision_result_message()
类型化映射 FullPlancostDecisionStatus -> TagCh2DecisionResult (无 reason.find)
  ├─ 校验 selected_first 与 selected_sequence 同快照一致解析 (resolve_online_candidate)
  └─ 若 ROS 目标解析或端点合同失败，强制覆盖对外状态为 SAFETY_BLOCKED / NO_SAFE_TARGET
  │
  ▼ TagCh2DecisionResult
FrontierExplorerCore::handle_tag_ch2_decision_result()
  ├─ 严格校验 is_full_plancost_strategy() 下禁用 Baseline Fallback & 仅按全枚举 full_plancost_status 路由
  ├─ 校验 session_id/decision_id/batch_id/source_index/sequence_index/endpoint/frame/cross-pool 一致性
  ├─ FULL_STATUS_MAP_REBUILD_REQUIRED + query_cleanup_confirmed: 清空旧快照/批次 -> 启动有界重建定时器
  ├─ FULL_STATUS_RESOURCE_EXHAUSTED -> 独立停机原因 PLANNER_RESOURCE_EXHAUSTED
  └─ FULL_STATUS_SAFETY_BLOCKED / !query_cleanup_confirmed -> 立即安全停止，禁止重发或派发
```

---

## 3. 根因分析与架构决策

1. **地图变化误分类（Run 86206/86207 及 V6 遗留）**:
   - **根因**: 旧包装代码通过伪造 `width += 1U` 并设置 `frame_matches = !geometry_incompatible` 耦合“尺寸/分辨率/原点变化”与“Frame 不兼容”，导致合法的 Global Costmap 扩展或 Occupancy 维度增长被误判为 `FRAME_OR_EPOCH_INVALID` 而触发硬失效，无法进入有界重建。
   - **决策**: 在 `RollingDecisionValidity` 中新增显式 `frame_incompatible` 与 `geometry_matches` 分支，扩展 `RollingMapChangeDetail` 与 `classify_detail()`，固定五级优先级顺序：
     `SOURCE_INVALID` → `FRAME_OR_EPOCH_INVALID` → `GEOMETRY_REBUILD_REQUIRED` → `CONTENT_UPDATED` → `NO_CHANGE`。
2. **候选数量/顺序变化后未重建 M² 关系与 K 视界失真**:
   - **根因**: 重建分支未在循环内重生成 `M²` 有向关系；`query_budget`（旧选择性精化参数）与 `planning_horizon` 存在被截断或混用风险。
   - **决策**: `run_full_plancost()` 在每次有效输入迭代中强制重生成 `M*(M-1)` 候选取间关系 + `M` 条机器人出发关系（共 `M²` 条），重算 `K_eff = std::min(config.configured_K, M)`；`configured_K`（默认 `8`）跨决策和重建保持不变，禁止历史 `query_budget` 截断 `M²`。
3. **占位 Cleanup 回调与伪身份验证**:
   - **根因**: `run_full_plancost_rolling_decision()` 传入 `[] { return true; }` 作为 Cleanup 回调，且查询返回包装直接把 `current.*` 赋值给输出身份字段。
   - **决策**: 在 `DecisionOracle` 引入虚拟接口 `confirm_cleanup(deadline)` 并由 `RealRosDecisionOracle::confirm_cleanup()` 通过 `idle_cv_` 真实等待活跃与撤销中的 Planner Action 终态归位；在 `OracleQueryResponse` / `FullPlancostQueryOutcome` 引入由底层请求回执与回调绑定的 `verified_session_id` / `verified_batch_id` / `verified_decision_id` / `verified_query_id` / `verified_frame_id` / `verified_start` / `verified_goal`，在核心与 ROS 桥接层均独立校验一致性。
4. **类型化状态传递被 `reason.find(...)` 截断**:
   - **根因**: V6 在 ROS 节点和 Explorer 仍依赖 `reason` 字符串子串匹配推导状态，且在 ROS 候选解析失败时未覆写已宣布成功的对外状态字段。
   - **决策**: 将统一映射函数 `populate_tag_ch2_decision_result_message()` 与 `to_rolling_decision_validity()` 抽离至 `tag_ch2_decision_ros_bridge`，在 V6 生产路径完全移除 `reason.find`/`rfind`；补充 `TagCh2DecisionResult::FULL_STATUS_RESOURCE_EXHAUSTED=7` 枚举字段。
5. **Explorer 批次号错位（off-by-1）、交叉池风险与 Baseline 混用**:
   - **根因**: `FrontierExplorerCore` 发送请求时使用 `candidate_export_next_batch_id` 而非最近一次导出的 `tag_ch2_last_exported_batch_id_`，导致日志与实际批次出现 +1 错位（在 Run 86207 日志可见 `batch=2` 对应 `decision=1`）；生产 YAML 中曾残留 `tag_ch2_baseline_fallback_enabled: true`。
   - **决策**: 显式保存 `tag_ch2_last_exported_batch_id_`，校验待选池与结果快照一致且禁止跨池映射；将 E2 与 Explorer 生产配置全部设为 `tag_ch2_baseline_fallback_enabled: false` 并同时在代码层锁定 `if (is_full_plancost_strategy())` 永不进入旧版 Baseline Fallback。

---

## 4. 关键契约与状态机说明

### 4.1 单候选快照不可变契约

- 单次决策仅对应单一冻结快照（`session_id`, `decision_id`, `batch_id`, `source_revision`, `snapshot_epoch`, `candidate_pool`）。
- Explorer 导出候选池时冻结 `tag_ch2_last_exported_batch_id_`，`TagCh2DecisionRequest` 与返回 `TagCh2DecisionResult` 必须满足：
  `session_id` 一致 ∧ `decision_id` 等于当前在途决策 ∧ `batch_id` 等于待校验批次 ∧ `selected_source_index`/`selected_sequence_index`/`goal_endpoint`/`frame_id` 与该不可变快照中的候选完全一致 ∧ `query_cleanup_confirmed == true`。
- 任何不一致或旧决策取消后的迟到结果必须就地丢弃并拒绝派发。

### 4.2 地图变化五级分类表

| 优先级 | 触发条件 | `RollingMapChangeClassification` | 生产行为 |
|---|---|---|---|
| 1 | `source_available == false` 或地图来源缺失 | `SOURCE_INVALID` | 拒绝继续规划，输出 `MAP_REBUILD_REQUIRED` / 触发有界输入刷新恢复 |
| 2 | `frame_matches == false` 或 `epoch_matches == false` | `FRAME_OR_EPOCH_INVALID` | 判定结构性安全/坐标系失效，立即停止当前决策 (`SAFETY_BLOCKED`)，禁止继续查询或派发 |
| 3 | `geometry_matches == false`（Occupancy/Costmap 宽高、resolution、origin x/y/yaw 任一变化，即使同帧内容也变化） | `GEOMETRY_REBUILD_REQUIRED` | 在 `confirm_cleanup` 为 `true` 后放弃当前矩阵并请求/执行整盘重建；Cleanup 未确认则转 `SAFETY_BLOCKED` |
| 4 | 仅 `content_changed == true`（Occupancy 或 Raw Costmap 内容更新且几何/Frame/Epoch 不变） | `CONTENT_UPDATED` | 允许继续以滚动估计代价使用并完成本轮决策查询 |
| 5 | 上述均无变化 | `NO_CHANGE` | 正常严格当前快照继续 |

### 4.3 Action 生命周期与 Cleanup 确认合同

- 每次 Planner Action 在 `OracleQueryResponse` / `FullPlancostQueryOutcome` 中显式区分：`submitted`、`accepted`、`action_terminal_confirmed`、`cleanup_confirmed` 与结果枚举（`PLANNED` / `TRUSTED_UNREACHABLE` / `UNKNOWN`）。
- 超时、Cancel 请求发送后等待直到 `idle_cv_` 确认 `CANCELED` 终态且无活跃/残留 Goal，方确认 `cleanup_confirmed = true`；若提交不确定、Goal 接受后终态丢失、Cancel 超时或 Cleanup 未确认，`confirm_cleanup()` 返回 `false`，主流程立即阻断后续任何查询与导航派发并输出 `SAFETY_BLOCKED`。

### 4.4 Explorer 重建状态机与停机区分

- **触发条件**: 收到 `FULL_STATUS_MAP_REBUILD_REQUIRED` 且 `query_cleanup_confirmed == true`。
- **动作**: 结束旧决策 → 清除当前候选快照/在途批次（保留审计计数）→ 禁止复用旧候选或派发旧目标 → 调度有界重建定时器等待新地图与新候选重新提取 → 生成新 `decision_id` 与全量 `M²` 请求。
- **有界限制与四类终态分离**:
  1. `FRONTIER_EXHAUSTED`：仅在正常探索耗尽无可用前沿时进入（临时矩阵失败或地图重建失败不得伪装为前沿耗尽）。
  2. `EXPLORATION_RECOVERY_EXHAUSTED`：连续单轮/累计重建次数、壁钟时间或非刷新恢复次数达到上限。
  3. `PLANNER_RESOURCE_EXHAUSTED`：收到 `FULL_STATUS_RESOURCE_EXHAUSTED`，由 CAS 累计 Episode 查询预算严格界定。
  4. `SAFETY_BLOCKED`：收到 `FULL_STATUS_SAFETY_BLOCKED` 或 `query_cleanup_confirmed == false` 或身份/帧校验失败，立即停止，并在 `stop_exploration_session()` 中主动取消所有恢复定时器防止迟到激活。

### 4.5 查询资源会计（Matrix vs Episode 预算）

- `attempted_query_count`：本轮决策尝试发起的查询数。
- `actually_submitted_query_count`：实际提交至 Action Server 的查询数（Cleanup 失败立即止步，不再增加）。
- `discarded_query_count`：因中途发生 `GEOMETRY_REBUILD_REQUIRED` 等结构变化而废弃的历史矩阵查询数（如 `B07`: 11 条已执行查询 + 16 条新矩阵查询 = 总提交 `27` 次，最终有效矩阵严格等于 `16` 条）。
- `episode_cumulative_query_count`：跨重建、跨决策在 `DecisionOracle` / `RealRosDecisionOracle` 内以 CAS 单调累加的 Episode 总提交量；当剩余预算不足以执行完整重建矩阵时（如 `B17`: 已耗 11、重建需 16、Episode 上限 20）直接判定 `FULL_STATUS_RESOURCE_EXHAUSTED`，不输出半残目标。

### 4.6 Baseline Fallback 隔离与残余历史依赖

- **配置与代码双保险隔离**: 将 `scripts/e2/config/tag_ch2_online_explorer_full_plancost_da_direction.yaml` 及 `frontier_exploration_ros2/config/tag_ch2_full_plancost_da_direction_explorer.yaml` 中 `tag_ch2_baseline_fallback_enabled` 置为 `false`；同时在 `FrontierExplorerCore` 与 `tag_ch2_online_decision_node` 中按 `is_full_plancost_strategy()` 与 `full_plancost_mode_` 硬屏蔽旧版 Baseline 回退请求。
- **原作者基线保留**: `original_mrtsp` 独立入口与 `config/params.yaml`（`tag_ch2_selection_strategy: original_mrtsp` 与 `tag_ch2_decision_mode: original_mrtsp` 对齐）完整保留。
- **残余历史依赖（已知边界）**:
  - `tag_ch2_ros_adapter` 仍复用通用地图双源快照存储 `MapSnapshotStore`、`FrontierBatchStore` 和通用 `PlannerActionExecutor`（见 [TAG_CH2_V6_1_RUNTIME_DEPENDENCY_AUDIT.md](file:///home/robot/tag_ch2_ws/TAG_CH2_V6_1_RUNTIME_DEPENDENCY_AUDIT.md)）。
  - 旧版 `run_decision_cycle_impl()` 仍保留在代码库中供旧版/历史单元测试兼容，不进入 V6 生产调用路径。
  - Nav2 首次 ABORT 底层根因尚未归因（见 [TAG_CH2_V6_1_NAV2_ABORT_FORENSIC_REVIEW.md](file:///home/robot/tag_ch2_ws/TAG_CH2_V6_1_NAV2_ABORT_FORENSIC_REVIEW.md)）。

---

## 5. 双仓文件变更清单

### 5.1 Explorer 仓库 (`/home/robot/frontier_exploration_ros2`)

- [CMakeLists.txt](file:///home/robot/frontier_exploration_ros2/CMakeLists.txt)：链接 typesupport，注册 `test_tag_ch2_v6_1_explorer_acceptance`
- [msg/TagCh2DecisionResult.msg](file:///home/robot/frontier_exploration_ros2/msg/TagCh2DecisionResult.msg)：新增 `uint8 FULL_STATUS_RESOURCE_EXHAUSTED=7`
- [config/params.yaml](file:///home/robot/frontier_exploration_ros2/config/params.yaml)：对齐 `tag_ch2_selection_strategy: original_mrtsp`
- [config/tag_ch2_full_plancost_da_direction_explorer.yaml](file:///home/robot/frontier_exploration_ros2/config/tag_ch2_full_plancost_da_direction_explorer.yaml)：设置 `tag_ch2_baseline_fallback_enabled: false`
- [include/frontier_exploration_ros2/frontier_explorer_core.hpp](file:///home/robot/frontier_exploration_ros2/include/frontier_exploration_ros2/frontier_explorer_core.hpp)：新增 `is_full_plancost_strategy()`、`tag_ch2_last_exported_batch_id_` 与 Baseline 隔离守卫
- [src/frontier_explorer_core_candidate_export.cpp](file:///home/robot/frontier_exploration_ros2/src/frontier_explorer_core_candidate_export.cpp)：记录真实导出的 `tag_ch2_last_exported_batch_id_`
- [src/frontier_explorer_core_dispatch.cpp](file:///home/robot/frontier_exploration_ros2/src/frontier_explorer_core_dispatch.cpp)：类型化结果分支、取消 `reason.find`、强化身份/交叉池/Cleanup/Action 并发/Timer 停止门禁
- [src/frontier_explorer_node.cpp](file:///home/robot/frontier_exploration_ros2/src/frontier_explorer_node.cpp)：移除旧版基于 `reason` 字符串的决策辅助推导
- [test/test_control_service_and_idle.cpp](file:///home/robot/frontier_exploration_ros2/test/test_control_service_and_idle.cpp)：更新默认策略并把 2 条旧 Baseline 回退断言替换为 V6.1 隔离断言
- [test/test_tag_ch2_v6_1_explorer_acceptance.cpp](file:///home/robot/frontier_exploration_ros2/test/test_tag_ch2_v6_1_explorer_acceptance.cpp)：新增 `D01–D14`、`E01–E12`、`F12` 专项验收（R1 修正 `D14` 同 `batch_id` 跨池断言、`TagCh2SelectionPolicy::pending_` 取消/停机清理与 `E12` 真实取消生命周期）

### 5.2 Algorithm 仓库 (`/home/robot/tag_ch2_ws`)

- **R2 新增与修订重点（`R04` + `R03/B07`）**:
  - [tag_ch2_decision_cycle.hpp](file:///home/robot/tag_ch2_ws/src/tag_ch2_path_refinement/include/tag_ch2_path_refinement/tag_ch2_decision_cycle.hpp) & [tag_ch2_decision_cycle.cpp](file:///home/robot/tag_ch2_ws/src/tag_ch2_path_refinement/src/tag_ch2_decision_cycle.cpp)：新增 `DecisionCycleConfig::decision_deadline` 与虚方法 `DecisionOracle::decision_deadline()`，并在 `run_full_plancost_rolling_decision()` 中统一合成单调 `cycle_deadline`。
  - [tag_ch2_real_decision_oracle.hpp](file:///home/robot/tag_ch2_ws/src/tag_ch2_ros_adapter/include/tag_ch2_ros_adapter/tag_ch2_real_decision_oracle.hpp) & [tag_ch2_real_decision_oracle.cpp](file:///home/robot/tag_ch2_ws/src/tag_ch2_ros_adapter/src/tag_ch2_real_decision_oracle.cpp)：新增 `RealRosDecisionOracleConfig::decision_deadline`、`clock_now`（可控单调时钟注入）与 `QueryExchange::clean_deadline_or_stop_rejection`；在队列等待、服务器就绪检查（strictly before episode budget CAS 与 `send_goal`）、`start_next_command_ros` 与在途 `ros_tick()`（解锁后触发 `executor_->request_stop()`）全链路执行统一绝对截止期限，`TIMEOUT` 清洁撤回并返回 `PLANNER_TEMPORARY_FAILURE`，若 Cancel 未确认则阻断为 `SAFETY_BLOCKED`。
  - [tag_ch2_online_decision_node.cpp](file:///home/robot/tag_ch2_ws/src/tag_ch2_ros_adapter/src/tag_ch2_online_decision_node.cpp)：为单次决策下发统一 `unified_deadline`，新增 `TAG_CH2_ONLINE_DECISION_TEST_SEAM`（planner transport 与 publish 前确定性检查点钩子），并在 `finalize_completed_request()` 强制执行发布前截止期限、Cancel、`Costmap` 几何变化复核及双审计 JSON 字段（`core_selected`、`publish_stage_rejected`、`published_full_plancost_status`、`discarded_query_count`）。
  - [src/tag_ch2_ros_adapter/test/test_tag_ch2_v6_1_r2_prepilot_rework.cpp](file:///home/robot/tag_ch2_ws/src/tag_ch2_ros_adapter/test/test_tag_ch2_v6_1_r2_prepilot_rework.cpp)（于 [CMakeLists.txt](file:///home/robot/tag_ch2_ws/src/tag_ch2_ros_adapter/CMakeLists.txt) 注册 `TIMEOUT 30`）：覆盖 R04 可控时钟 Case 1A–1D、发布前门禁 Case 2A–2D 与 R03/B07 真实 `FrontierExplorerCore <-> OnlineDecisionNode` 两轮闭环重建与反例，Jazzy Debug CTest 提升至 `23/23`（`test #16/23` 用时 `3.98s`）。
  - **被 R2 取代的旧表述**: 原 `tag_ch2_ros_adapter` `22/22` 更新为 `23/23`；`stage` 升级为 `TAG_CH2_V6_1_R2_PREPILOT_REWORK`；R1 未覆盖的服务器晚就绪 CAS 前拦截、在途 `ros_tick` 截止取消、`finalize_completed_request` 发布门禁及第 2 轮无 `BundleSetup` 闭环已在 R2 全部实装与实测。

- **R1 新增与修订重点（`R01–R08`）**:
  - [scripts/e1/prestart_parameter_gate.py](file:///home/robot/tag_ch2_ws/scripts/e1/prestart_parameter_gate.py) 与 [test_prestart_parameter_gate.py](file:///home/robot/tag_ch2_ws/scripts/e1/test_prestart_parameter_gate.py) / [test_ch2_formal_preflight.py](file:///home/robot/tag_ch2_ws/scripts/e2/test_ch2_formal_preflight.py)：`FULL_PLANCOST_DA_DIRECTION_V1` 强制要求显式布尔 `tag_ch2_baseline_fallback_enabled: False`；S0 `validate()` 返回 `PASS_STATIC`，反例 `True`/缺省/`"false"`/`0` 均被拒绝。
  - [src/tag_ch2_ros_adapter/test/test_tag_ch2_v6_1_r1_ros_rework.cpp](file:///home/robot/tag_ch2_ws/src/tag_ch2_ros_adapter/test/test_tag_ch2_v6_1_r1_ros_rework.cpp)：新增并注册 `TIMEOUT 15` CTest（`22/22`），端到端验证 `R02` 无死锁并发生命周期、`R03` 跨重建/跨决策 `B07 (11+16=27)` 与 `B17 (limit=20)` 共享原子计数器、`R04` 决策截止期限与 `DIAGNOSTIC_ONLY` 拒收、`R05` 桥接四类身份破坏独立隔离、`R06` 在线节点无字符串路由与 `R07` 真实生成审计 JSON 样例回读（含 `decision_103.json`: `submitted_queries=0, not_submitted_query_count>=1, configured_horizon=8, effective_horizon=3`；`decision_103_traces.json`: `motion_heading_valid=true, source="REQUEST_ROBOT_POSE_HISTORY_MAP_FRAME"`；`decision_104_traces.json`: `motion_heading_valid=false, source="REQUEST_ROBOT_POSE_HISTORY_ZERO_DISPLACEMENT"`）。
  - 核心/适配/决策循环契约加固：`OracleQueryResponse` 默认 `identity_verified=false`/`contract_valid=false`、移除 `verified_edge` 回退拷贝、修正 `RealRosDecisionOracle::ros_tick()` 锁序防 `executor_->request_stop()` 死锁、传递 `motion_heading` 至 `DecisionResult` 与审计文件。
  - **被 R1 取代的旧表述**: 原 V6.1 `tag_ch2_ros_adapter` `21/21` 已更新为 `22/22`；`TAG_CH2_V6_1_ACCEPTANCE_MATRIX.json` 摘要伪代码断言已全面替换为源码逐行原生断言及 `R01–R08` 增补条目；Run 86207 四条查询偏移与 `frontier_explorer.log:25-27` 顺序已按原始日志逐纳秒勘误；**未修改历史 Git 归档提交，剩余风险仍为真实 ROS 环境尚未触发探索试点及 `NAV2_ABORT_ROOT_CAUSE=UNRESOLVED`**。

- [scripts/e2/config/tag_ch2_online_explorer_full_plancost_da_direction.yaml](file:///home/robot/tag_ch2_ws/scripts/e2/config/tag_ch2_online_explorer_full_plancost_da_direction.yaml)：设置 `tag_ch2_baseline_fallback_enabled: false`
- [src/tag_ch2_path_refinement/CMakeLists.txt](file:///home/robot/tag_ch2_ws/src/tag_ch2_path_refinement/CMakeLists.txt)：注册 `test_tag_ch2_v6_1_core_acceptance`
- [src/tag_ch2_path_refinement/include/tag_ch2_path_refinement/tag_ch2_full_plancost.hpp](file:///home/robot/tag_ch2_ws/src/tag_ch2_path_refinement/include/tag_ch2_path_refinement/tag_ch2_full_plancost.hpp) 与 [tag_ch2_full_plancost.cpp](file:///home/robot/tag_ch2_ws/src/tag_ch2_path_refinement/src/tag_ch2_full_plancost.cpp)：地图变化详情分类、四点探测、重建重枚举、资源统计、Cleanup 与身份验证
- [src/tag_ch2_path_refinement/include/tag_ch2_path_refinement/tag_ch2_decision_cycle.hpp](file:///home/robot/tag_ch2_ws/src/tag_ch2_path_refinement/include/tag_ch2_path_refinement/tag_ch2_decision_cycle.hpp) 与 [tag_ch2_decision_cycle.cpp](file:///home/robot/tag_ch2_ws/src/tag_ch2_path_refinement/src/tag_ch2_decision_cycle.cpp)：重构 `run_full_plancost_rolling_decision()` 解除 Refreeze/占位 Cleanup/假 `width+=1`
- [src/tag_ch2_path_refinement/test/test_tag_ch2_full_plancost.cpp](file:///home/robot/tag_ch2_ws/src/tag_ch2_path_refinement/test/test_tag_ch2_full_plancost.cpp)：更新 `UNKNOWN` 与 `cleanup_confirmed=false` 合同校验
- [src/tag_ch2_path_refinement/test/test_tag_ch2_v6_1_core_acceptance.cpp](file:///home/robot/tag_ch2_ws/src/tag_ch2_path_refinement/test/test_tag_ch2_v6_1_core_acceptance.cpp)：新增核心 `A01–A16`, `B01–B18`, `C-core`, `F01–F11` 验收
- [src/tag_ch2_ros_adapter/CMakeLists.txt](file:///home/robot/tag_ch2_ws/src/tag_ch2_ros_adapter/CMakeLists.txt)：注册 `test_tag_ch2_v6_1_ros_acceptance`
- [src/tag_ch2_ros_adapter/include/tag_ch2_ros_adapter/tag_ch2_online_admission.hpp](file:///home/robot/tag_ch2_ws/src/tag_ch2_ros_adapter/include/tag_ch2_ros_adapter/tag_ch2_online_admission.hpp) 与 [tag_ch2_online_admission.cpp](file:///home/robot/tag_ch2_ws/src/tag_ch2_ros_adapter/src/tag_ch2_online_admission.cpp)：分离 `frame_incompatible`、`frozen_epoch` 与占用/代价图内容版本
- [src/tag_ch2_ros_adapter/include/tag_ch2_ros_adapter/tag_ch2_decision_ros_bridge.hpp](file:///home/robot/tag_ch2_ws/src/tag_ch2_ros_adapter/include/tag_ch2_ros_adapter/tag_ch2_decision_ros_bridge.hpp)、[tag_ch2_decision_ros_bridge.cpp](file:///home/robot/tag_ch2_ws/src/tag_ch2_ros_adapter/src/tag_ch2_decision_ros_bridge.cpp) 与 [tag_ch2_real_decision_probe_support.hpp](file:///home/robot/tag_ch2_ws/src/tag_ch2_ros_adapter/include/tag_ch2_ros_adapter/tag_ch2_real_decision_probe_support.hpp)：统一 `to_rolling_decision_validity`、`resolve_online_candidate` 与无字符串查找的 `populate_tag_ch2_decision_result_message`
- [src/tag_ch2_ros_adapter/include/tag_ch2_ros_adapter/tag_ch2_real_decision_oracle.hpp](file:///home/robot/tag_ch2_ws/src/tag_ch2_ros_adapter/include/tag_ch2_ros_adapter/tag_ch2_real_decision_oracle.hpp) 与 [tag_ch2_real_decision_oracle.cpp](file:///home/robot/tag_ch2_ws/src/tag_ch2_ros_adapter/src/tag_ch2_real_decision_oracle.cpp)：实现 `confirm_cleanup`、`idle_cv_`、CAS 查询预算限制与实际查询回执身份绑定
- [src/tag_ch2_ros_adapter/src/tag_ch2_online_decision_node.cpp](file:///home/robot/tag_ch2_ws/src/tag_ch2_ros_adapter/src/tag_ch2_online_decision_node.cpp)：保留 `planning_horizon_`、拒收 Baseline 请求并委托统一结果构造
- [src/tag_ch2_ros_adapter/test/test_tag_ch2_v6_1_ros_acceptance.cpp](file:///home/robot/tag_ch2_ws/src/tag_ch2_ros_adapter/test/test_tag_ch2_v6_1_ros_acceptance.cpp)：新增 ROS 适配层 `A01–A16`, `C01–C16`, `D01/D11–D13` 专项验收
- 五份阶段交付文档：`TAG_CH2_V6_1_PRODUCTION_REBUILD_FIX_REPORT.md`、`TAG_CH2_V6_1_ACCEPTANCE_MATRIX.json`、`TAG_CH2_V6_1_TEST_AND_REGRESSION_REPORT.json`、`TAG_CH2_V6_1_NAV2_ABORT_FORENSIC_REVIEW.md`、`TAG_CH2_V6_1_RUNTIME_DEPENDENCY_AUDIT.md`
