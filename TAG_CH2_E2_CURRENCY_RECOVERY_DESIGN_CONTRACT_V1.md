# TAG_CH2-E2 Currency Recovery Design Contract V1

状态：`DESIGN_ONLY`，本文件不授权修改生产逻辑、真实 ROS 运行或新的 Bookstore episode。

## 唯一推荐路线

推荐路线 A 的受限版本：在严格 Currency 不变的前提下，实施“稳定正式输入获取屏障”。这不是把 200 ms 改成另一个固定值，也不是增加 refresh 次数；目标是在一次 refresh 尝试内，用明确的输入代际和双重 CURRENT 检查获取一个可证明的正式 Candidate + Map 联合快照。若屏障在现有 deadline 内不能建立，必须返回原有拒绝/耗尽状态。

选择理由：74003 已证明原始 Costmap 内容真实变化，且当前代码已经拒绝使用失效 Planner 结果；74003 没有证据证明旧快照复用或错误接受 STALE。A 保留安全资格、Ours 语义、Planner 预算和 Heuristic/Ours 公平性，改动范围小于 C 的数学资格扩展，也不会把 B 的 Baseline 结果混入 Ours。

## 三路线比较

| 指标 | A：稳定输入时序/获取屏障 | B：现有 Baseline Fallback | C：决策相关 Currency |
|---|---|---|---|
| 是否改变安全资格 | 否；仍要求完整 CURRENT | 不改变规则，但选择另一显式模式 | 会扩展资格，需要新充分条件 |
| 是否改变选择策略 | 否 | 是，从 Ours 转 Baseline/零查询 | 可能改变有效候选集合 |
| 是否改变查询预算 | 否 | Baseline 请求将 query budget 置 0 | 需重新定义预算边界 |
| 是否需要跨仓修改 | 可能需要 Algorithm Oracle/Explorer 入口小改 | 当前接口已存在，通常无需算法改动 | 很可能跨 Algorithm/Explorer |
| 是否需要新证据 | 需要确定性输入代际/屏障 trace | 需要证明触发条件与公平比较 | 必须有路径、竞争关系、变化相关性证据 |
| 能否离线确定性验证 | 可以 | 可以做模式准入/拒绝验证 | 74003 现有数据不足 |
| 对 Heuristic/Ours 公平性 | 共同保留严格 Currency | 高风险；必须单独标记 Baseline | 必须对两者共用同一资格机制 |
| 预计改动范围 | 小：`acquire_refreeze` 及其输入代际证据，必要时 Explorer refresh 调度 | 中：现有 pending/request path 的独立验收 | 大：数学、记录、测试、跨仓接口 |
| 主要失败模式 | 稳定窗口仍不存在，按 deadline 安全拒绝 | 被误当成 Ours 成功或掩盖活性问题 | 误判变化与首目标无关而接受失效结果 |

## 最小修改合同

### 目标入口与范围

候选实现位置仅限：

1. `src/tag_ch2_ros_adapter/src/tag_ch2_real_decision_oracle.cpp::RealRosDecisionOracle::acquire_refreeze`：为一次 refresh 记录 `refreeze_input_generation`、Candidate batch identity、Map content versions；在构造联合快照后执行现有严格 CURRENT 检查，并在发布 pending bundle 前再次确认输入代际未改变。
2. `src/tag_ch2_ros_adapter/src/tag_ch2_online_decision_node.cpp::ros_receive_cost/ros_receive_candidates` 及相关诊断：只补充可核查的输入代际/接收顺序记录，不改变 `receive_version` 或 `content_version` 语义。
3. 如离线验证证明固定调度确实导致无效重复，才可审查 `/home/robot/frontier_exploration_ros2/src/frontier_explorer_node.cpp::receiveTagCh2DecisionResult` 的 refresh 调度；不得先改 200 ms 参数。

### 当前行为

- Costmap 每次接收先递增 `cost_receive`；仅在内容不同才递增 `cost_content`。
- Full Currency 以 frozen/current content version、epoch、geometry、candidate identity、参数和 planner identity 判定 CURRENT/STALE。
- `acquire_refreeze` 等待新正式 Candidate batch，使用最新仿真时间 capture Map，构造新 Joint Snapshot，并要求构造后 CURRENT 才发布。
- Explorer 收到 typed recoverable result 后累计 refresh failure；200 ms wall timer 只负责再次进入调度，六次或 8 s 后停止。

### 目标行为

- 一次 refresh 成功只能在“新正式 Candidate + 对应最新 Map snapshot + 两次代际一致性检查”全部成立时返回 ACQUIRED。
- 任何地图/候选在屏障期间再次变化都只能导致本次尝试重建或安全拒绝，不能接受旧查询结果。
- 成功后下一次 Decision 必须携带新 batch、new freeze identity 和完整 CURRENT 证据。

### 保持不变的安全条件

- 不放宽 raw cost、occupancy、epoch、geometry、candidate、参数或 planner 变化的严格资格。
- 不使用 STALE Planner 结果，不用 changed-cell ratio、空间距离或直线走廊代替真实 Planner 证据。
- 不增加 refresh 次数、wall-time budget、Planner query budget、DP budget 或 Ours Phase 1/2 语义。
- Heuristic 与 Ours 共用同一 Currency 安全资格；Baseline 仍是显式独立模式。

### 输出与失败路径

允许输出：`CURRENT`、原有 `STALE/RESTART_REQUIRED`、`ACQUIRED`、`DEADLINE_EXPIRED`、`NO_NEW_FORMAL_BATCH`、`INVALID_JOINT_SNAPSHOT`。屏障失败继续走既有 refresh 计数和安全停止路径，不自动 fallback。

### 必须通过的确定性验证

- 相同内容、不同 receive version：不产生 content change，也不触发 STALE。
- 单栅格内容变化：严格产生 STALE。
- 74003 D5—D9：复现连续版本关系、反向变化统计和 Planner 前阻断。
- 新 batch + 稳定 map：获取新联合快照并得到 CURRENT；这只能先作为 model-level/生产单元测试，不能冒充真实 ROS。
- 新 batch + 再次 map change：不得返回 ACQUIRED；保持可解释拒绝。
- 旧 batch、旧 epoch、geometry mismatch、candidate rejection：分别拒绝。
- 负例必须证明 stale query result 不会被提交或采用。

开发后是否需要真实 ROS：需要，但必须另行授权；真实运行前必须重新完成 G0—G8、身份登记和唯一 Start 门禁。本任务不授权该运行。

## 不采用 C 的原因

74003 的 Raw pair 能证明变化真实、连续 pair 之间存在大量共同和反向变化，但没有记录变化区域与真实 Planner path、候选竞争关系及首目标翻转充分条件。因此只能标记 `DECISION_RELEVANCE_NOT_PROVABLE_FROM_74003`，不能提出阈值放行。

## 不采用 B 作为当前修复

当前 Ours YAML 将 baseline fallback capability 配置为 enabled，但 74003 没有 `FALLBACK_SELECTED`：refresh 结果不会自动设置 baseline pending；Baseline request 仍是显式 request mode，并把 query budget 设为 0。自动连续失败后 fallback 会改变方法口径，不能作为本轮 Currency 连续性的修复。
