# TAG_CH2_V6_1_RUNTIME_DEPENDENCY_AUDIT

## 1. 审计结论摘要

- **依赖覆盖结论**: `RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`（`R2` 试点前修订已同步检查：R04 源码修改与新增 [test_tag_ch2_v6_1_r2_prepilot_rework.cpp](file:///home/robot/tag_ch2_ws/src/tag_ch2_ros_adapter/test/test_tag_ch2_v6_1_r2_prepilot_rework.cpp) 及 `CMakeLists.txt` 注册、更新后报告均纳入跟踪提交，Explorer 仓库维持只读已交付提交 `ff99fdab3834e3d8c92b737b80cac94079f55b58`）
- **构建与测试环境**: 宿主机（纯 C++ 核心 `tag_ch2_path_refinement` 20/20，8.85s，`ndebug_matches=0` + Python E1/E2 预检 33/33，1.750s）与隔离容器镜像 `autonomous-exploration-benchmark:jazzy-harmonic`（ROS2 Jazzy + `frontier_exploration_ros2` 13/13，48.07s + `tag_ch2_path_refinement` 20/20，8.09s + `tag_ch2_ros_adapter` 23/23，12.68s，三包 `ndebug_matches=0`）。
- **真机/仿真运行状态**: 本阶段未执行任何真实 Gazebo / Nav2 / Explorer 运行；历史 Run 86207 大型原始日志目录位于仓库外（`/home/robot/TAG_CH2_V5_BOOKSTORE_ROLLING_DECISION_REAL_PILOT_20261216/`），仅作只读复核，未加入 Git。

---

## 2. V6.1 生产依赖分类

### 2.1 当前 V6.1 核心生产依赖

1. **核心规划算法库 (`tag_ch2_path_refinement`)**:
   - `tag_ch2_full_plancost.{hpp,cpp}`：输入校验、`M²` 关系枚举、`RollingDecisionValidity::classify_detail()`、4 点有效性探测、Planner 结果三态分类（`PLANNED`/`TRUSTED_UNREACHABLE`/`UNKNOWN`）、exact-K DP (`K_eff=min(K,M)`)、DA (`FRONTIER_PROXY`) + 方向联合首目标评价、Query/Episode 资源会计、`confirm_cleanup` 与 `verified_*` 身份校验。
   - `tag_ch2_decision_cycle.{hpp,cpp}` 中的 `run_full_plancost_rolling_decision()`：V6.1 唯一滚动探索编排入口，负责从 `DecisionOracle` 获取不可变单快照与观测状态，通过 `confirm_cleanup`、`before_submit`/`query`/`observe_validity` 回调驱动 `run_full_plancost()`。
   - `tag_ch2_da_etpp.{hpp,cpp}`、`tag_ch2_cost_model.{hpp,cpp}`、`tag_ch2_candidate_contract.{hpp,cpp}`：作为底层几何代价、距离优势 `DA` 统计与候选快照不变量校验依赖被 `FULL_PLANCOST` 直接调用。
2. **ROS 适配层 (`tag_ch2_ros_adapter`)**:
   - `tag_ch2_online_decision_node.cpp`：接收 `TagCh2DecisionRequest`，配置参数检查（阻断 `REQUEST_MODE_BASELINE_FALLBACK`，完整透传 `planning_horizon_` 为 `configured_K`），绑定统一 `decision_deadline` 与 `RealRosDecisionOracle`，在 `finalize_completed_request()` 发布前再次核验截止期限、Cancel 与 `Costmap` 几何变化，记录 `core_selected`/`publish_stage_rejected`/`published_full_plancost_status`/`discarded_query_count` 审计字段并调用 `populate_tag_ch2_decision_result_message()` 发布 `TagCh2DecisionResult`。
   - `tag_ch2_real_decision_oracle.{hpp,cpp}` 与 `tag_ch2_planner_action_executor.{hpp,cpp}`：负责真实 `ComputePathToPose` 请求下发（严格在预算 CAS 递减前校验 `decision_deadline`）、在途 `ros_tick` 截止取消、Goal UUID 跟踪、Cleanup `idle_cv_` 真实等待同步、CAS `episode_submitted_queries` 预算守卫以及 `verified_*` 返回字段填装。
   - `tag_ch2_decision_ros_bridge.{hpp,cpp}`：负责 `OracleCurrencyObservation` → `RollingDecisionValidity` 映射、`resolve_online_candidate()` 一致性解析、类型化 `TagCh2DecisionResult` 消息填充（禁止 `reason.find`）及解析失败后对输出状态安全覆写（`SAFETY_BLOCKED` / `NO_SAFE_TARGET`）。
3. **Explorer 端 (`frontier_exploration_ros2`)**:
   - `TagCh2DecisionRequest.msg` / `TagCh2DecisionResult.msg` / `TagCh2DecisionCancel.msg`。
   - `frontier_explorer_core_candidate_export.cpp` & `frontier_explorer_core_dispatch.cpp`：维护 `tag_ch2_last_exported_batch_id_`、发送请求、在 `handle_tag_ch2_decision_result()` 按 `full_plancost_status`（含 `FULL_STATUS_RESOURCE_EXHAUSTED=7`）路由派发/有界重建/安全停机/资源耗尽停机，并强制检查 Action 终态与定时器生命周期。

### 2.2 明确解耦并移除出 V6 生产路径的旧版行为

| 旧版组件/行为 | V6.1 处置方式 | 当前是否影响 V6 生产路径 |
|---|---|---|
| `acquire_refreeze` / `activate_refreeze` | 从 `run_full_plancost_rolling_decision()` 彻底移除 | **否**（不再触发旧版严格 Currency Refreeze 循环） |
| 占位 Cleanup `[] { return true; }` | 替换为 `oracle.confirm_cleanup(deadline)` 与 `RealRosDecisionOracle::idle_cv_` | **否** |
| 伪造 `width += 1U` 与 `frame_matches = !geometry_incompatible` | 分离 `frame_incompatible` 与 `geometry_matches`，按五级优先级分类 | **否** |
| `verified = current.*` 盲目赋值 | 改为由 `PlannerActionExecutor` / `RealRosDecisionOracle` 回填真实请求回执并严格校验 | **否** |
| `reason.find` / `rfind` 决定控制流 | 从 `tag_ch2_online_decision_node` 与 `FrontierExplorerCore` 的 V6 路径彻底移除 | **否** |
| `FULL_PLANCOST` 混入旧版 Baseline Fallback | YAML（E2 & Explorer）默认设为 `false` 且源码 `is_full_plancost_strategy()` 硬阻断 | **否** |
| `query_budget` 截断 `M²` 查询数 | 独立为 `max_episode_queries` 总预算，禁止截断单轮 `M²` 矩阵关系 | **否** |

### 2.3 可复用通用基础设施与残余历史依赖

- **可复用通用组件**: `MapSnapshotStore`（双源地图接收与同步快照）、`FrontierBatchStore`（Schema-2 候选批适配器及指纹校验）、`PlannerActionExecutor`（Nav2 `ComputePathToPose` 异步执行与状态机）、`persistent_lifecycle_gate` 等验证脚本基础设施。
- **残余历史依赖（非活跃阻断项）**:
  - `tag_ch2_decision_cycle.cpp` 内仍保留 `run_decision_cycle_impl()`、`DecisionOracle` 旧 Refreeze 虚函数与部分共享观测字段结构，以保持历史回归测试和兼容工具链可编译、可验证，不参与 `run_full_plancost_rolling_decision()` 主执行路径。
  - `tag_ch2_frontier_exploration_ros2` 中的 `original_mrtsp` 路径独立保留作为对照基线；旧 `two_stage_ours`（非 `FULL_PLANCOST`）允许在非 V6 模式下独立运行历史测试。

---

## 3. 双仓接口一致性与构建来源核查

1. **ROS 接口一致性**:
   - Explorer 侧 [TagCh2DecisionResult.msg](file:///home/robot/frontier_exploration_ros2/msg/TagCh2DecisionResult.msg) 新增 `uint8 FULL_STATUS_RESOURCE_EXHAUSTED=7`（覆盖 `0..7` 全部状态），Algorithm 侧 `populate_tag_ch2_decision_result_message()` 与 Explorer 侧 `handle_tag_ch2_decision_result()` 共享同一编译期 IDL 枚举。
   - E2 生产配置 [tag_ch2_online_explorer_full_plancost_da_direction.yaml](file:///home/robot/tag_ch2_ws/scripts/e2/config/tag_ch2_online_explorer_full_plancost_da_direction.yaml) 与 Explorer 独立配置 [tag_ch2_full_plancost_da_direction_explorer.yaml](file:///home/robot/frontier_exploration_ros2/config/tag_ch2_full_plancost_da_direction_explorer.yaml) 均设置 `tag_ch2_baseline_fallback_enabled: false`。
   - Explorer 默认基线参数 [params.yaml](file:///home/robot/frontier_exploration_ros2/config/params.yaml) 将 `tag_ch2_selection_strategy` 与 `tag_ch2_decision_mode` 均对齐为 `original_mrtsp`。
2. **构建与覆盖来源核查**:
   - 隔离构建在全新的容器工作区 `/tmp/tag_ch2_r2_debug_ws` 内从零编译安装三包（`frontier_exploration_ros2`、`tag_ch2_path_refinement`、`tag_ch2_ros_adapter`），仅继承系统 `/opt/ros/jazzy` 基础环境与两仓实时源码挂载，并在 `ctest` 前显式 `source "$ws/install/setup.bash"`，不存在宿主机旧 `install/` 或容器预装 `/opt/benchmark_ws/install/frontier_exploration_ros2` 覆盖污染。
   - 两仓本次所有新增代码、配置、测试（含 `test_tag_ch2_v6_1_r1_ros_rework.cpp` 与 `test_tag_ch2_v6_1_r2_prepilot_rework.cpp`）与更新后报告均纳入 Git 显式跟踪提交；仓库内 5 份已有未跟踪历史审计文档保持原状不删除不纳入提交。
   - 静态参数门禁仅验证离线配置与反例契约（S0 `FULL_PLANCOST_DA_DIRECTION_V1` 返回 `PASS_STATIC`、`actual_ros_parameter_readback=NOT_RUN`），不视作真实 ROS 运行准入通过；`NAV2_ABORT_ROOT_CAUSE=UNRESOLVED`、`REAL_*_EXECUTED=NO`。

---

## 4. 后续获批开展真实运行前的前置检查清单

在后续用户明确授权真实 Bookstore（起点 S0）或消融实验之前，必须先完成以下检查：

1. 重建正式仿真镜像/挂载工作区时，确认同时同步两个仓库 `feature/ch2-v6-clean-rolling-exploration` 最新对应提交的源码并重新执行全量容器内 `colcon build`。
2. 检查启动配置 `ACTUAL_RMW` 与 `CONFIGURED_RMW` 一致性，确认 Persistent Lifecycle Gate 模式生效且 G0–G8 门禁全部通过（遵循 `TAG_CH2_ROS_RUNTIME_GUIDE.md`）。
3. 校验运行时环境变量未开启 `tag_ch2_baseline_fallback_enabled` 且 `configured_K=8`、`max_candidates=4`、`relative_cost_slack=0.10`、`orientation_weight=0.20`、`distance_weight=1.0`。
4. 确认 Run 86207 所揭示的 `bt_navigator` 首次 `compute_path_to_pose` Ack 超时需在真实诊断许可下重点采集 Costmap resize 与 Executor 调度延迟观测（禁止未经授权修改 Nav2 参数或行为树掩盖问题）。
