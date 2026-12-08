# TAG_CH2-E2-STOP-EVENT-PROPAGATION-AND-CURRENCY-INVALIDATION-CAUSE-ASSESSMENT

状态：`INCOMPLETE / CROSS_REPO_REGRESSION_PARTIAL`

三项独立结果：

- `STOP_EVENT_PROPAGATION: PARTIAL`：最小生产修复、Analyzer/Monitor 解析和关键合成测试通过；尚未完成真实 ROS 验证，且合同要求的全部 20 个场景未全部执行。
- `CURRENCY_INVALIDATION_CAUSE: PARTIALLY_IDENTIFIED`：D4—D9 的失效阶段和 raw-cost 版本变化标志可由原始 trace 直接确认，但具体空间变化、来源和 Planner 因果关系不足。
- `CURRENCY_REDESIGN_AUTHORIZATION: NOT_GRANTED`。

## 1. 范围与身份

本轮未启动 Bookstore、Gazebo、Explorer、NavigateToPose、ComputePathToPose 或 Formal Episode。Algorithm 当前基准为 `1ffad44c44ac39d0fac5bba899d48429accf690d`，历史运行源码为 `db45581382f2b6b29732f5d1fac92ff76339cd8d`；Explorer 冻结基准为 `afb52e1cac7e3374589ba6c2ae09d2201c6feade`。本轮只修改停止事件观测链、Analyzer/Monitor 和对应测试，未修改 Currency、恢复预算、DP、风险、敏感性、查询、Fallback、Preemption 或 Nav2。

## 2. 工作包 A：停止事件传播

### 2.1 实现

`FrontierExplorerCore::stop_exploration_session()` 现在在运行时状态重置前输出稳定的：

`EXPLORATION_SESSION_STOP_REQUESTED`

事件，包含完整 reason、reason_category、session_id、单调时间、source component/function、navigation opportunity、decision/batch（可用时）、两个恢复计数和当前目标/取消状态。事件输出失败不会改变停止语义，也没有加入阻塞式磁盘 I/O。

Analyzer 优先校验结构化事件的 event name、source、reason、timestamp 和当前运行 session identity；格式错误或错误 session 会拒绝。旧 `EXPLORATION_RECOVERY_EXHAUSTED` 文本仍兼容，但作为 `LEGACY_LOG_EVIDENCE`，不会升级为结构化直接观测。

Monitor 对可信异常停止事件提前结束等待，并把 `explorer_stop_reason`、`explorer_stop_event_observed`、`explorer_stop_confidence` 写入 `runtime_stop_trigger.json`。它没有绕过既有 Application Stop、Action 终态、Oracle Cleanup、Observer Flush 或进程清理路径。

### 2.2 生产入口审计

全部 `stop_exploration_session()` 入口已审计：恢复预算、Action submission uncertainty、初始化 cold idle、用户/控制 Stop、TAG_CH2 全局预算、Query Cleanup 安全阻断、Baseline Fallback 失败和 NavigateToPose 预算。自然 `FRONTIER_EXHAUSTED`/Return-to-Start 是完成链，不被误报为恢复耗尽。

## 3. 工作包 B：Currency 原始证据

原始 trace 直接支持：

- D4：Decision Currency 阶段，`occupancy_changed=true` 且 `raw_cost_changed=true`。
- D5：Phase 1/Phase 2 查询完成后，pre-submit 阶段 `raw_cost_changed=true`。
- D6：Initial Freeze 阶段 `raw_cost_changed=true`。
- D7：Phase 1 后 pre-submit 阶段 `raw_cost_changed=true`。
- D8、D9：Decision Currency 阶段 `raw_cost_changed=true`。

D4—D9 发生在不同阶段，不能统一命名为 post-query failure。D5/D7 的 Planner 查询成功和后续 stale 只证明时序线索，不证明 Planner 查询是因果根因。

生产实现 `observe_full_currency()` 以冻结与当前 map/cost/candidate 的版本、几何和身份进行比较；本轮未改变该实现。

历史目录只有两条早期 `/local_costmap/costmap` payload（sim 32.5、37.05）。两条快照各为 120×120、分辨率约 0.05、原点不同，逐元素可比较时有 5267 个变化栅格；它们不覆盖 D4—D9，也不是完整 `/map` 或 `/global_costmap/costmap_raw` 历史。因此 D4—D9 的空间变化率、变化位置、候选/路径走廊关系均为 `SPATIAL_CHANGE_NOT_VERIFIED`。

## 4. H1/H2/H3 评估

- H1 Planner 查询增加冻结暴露时间：`PARTIALLY_IDENTIFIED`。D5/D7 有查询与后续 stale 的顺序线索，但缺少跨决策可比的完整 steady 起止和地图更新事件。
- H2 Raw Costmap 本身频繁变化：`PARTIALLY_IDENTIFIED`。D4—D9 的 Currency 标志反复报告 raw-cost 变化，但更新来源和空间内容缺失。
- H3 Currency 对全局版本变化敏感：`DESIGN_REVIEW_ONLY`。当前实现按 raw-cost 版本变化使整体 Currency stale；尚不能证明变化与当前决策无关。

结论不是“Planner 查询导致探索失败”，也不是“Currency 数学已被证明错误”。当前类别是 `CURRENCY_SPATIAL_EVIDENCE_INSUFFICIENT`。

## 5. 工作包 C：下一步

只建议增加有界结构化观测：Freeze/invalidaton/result 的 identity、steady 时间、topic、几何、版本、哈希、阶段、候选 generation 和 query timing；每个主题每个 episode 最多保存有限 payload，总大小上限 2 MiB，超限保留摘要、SHA-256 和截断标志。该观测不改变资格判断和调度。

不得直接增加 Input Refresh 次数、延长墙钟、关闭 Currency 或改用未经证明的局部 Currency。下一次受控 Bookstore 或 Currency 设计修改需要 GPT 单独授权。

## 6. 测试与真实状态

### 已实际执行

- Analyzer/Monitor Python：15/15 PASS。
- Explorer Jazzy Debug 隔离构建：PASS。
- Explorer CTest：11/11 PASS。
- `tag_ch2_path_refinement` CTest：16/16 PASS。
- ROS adapter CTest：22/26 PASS；2 个 deterministic chain 因缺少 `required_source_revision` 失败，2 个历史 C4 fixture 因外部路径缺失失败。该结果不能标记完整跨仓回归 PASS。

第一次 CTest 尝试未 source 当前临时 install，产生旧安装前缀链接/参数类型错误；随后按规范重新构建并 source 当前 install，获得上述有效结果。

### 未执行/不具资格

真实 ROS、E1/E2 Preflight、真实 Bookstore、真实 stop propagation、Original/Heuristic 在线运行均为 `NOT_RUN` 或 `NOT_VERIFIED`，因为本轮合同明确将真实运行预算设为 0。

## 7. G1—G30 验收摘要

| ID | 状态 | 实际断言/观察 |
|---|---|---|
| G1 | PASS | 双仓 HEAD/冻结 SHA 核对 |
| G2 | PASS | 原始 Episode 重新读取 |
| G3 | PASS | 全部 stop 入口静态审计 |
| G4 | PASS | 生产 Stop Requested 事件已接入 |
| G5 | PARTIAL | 事件与既有 Idle 分离；无真实在线验证 |
| G6 | PASS | reason/category/timestamp 输出 |
| G7 | PASS | session identity 校验 |
| G8 | PASS | Analyzer 结构化解析与拒绝负例 |
| G9 | PASS | Monitor 合成提前终止 |
| G10 | PASS | Frontier Exhausted 与 Recovery Exhausted 分离 |
| G11 | NOT_RUN | 正常在线完成路径未运行 |
| G12 | PASS | 既有 cleanup 调用链未绕过；在线未验证 |
| G13 | PARTIAL | Explorer 11/11；Original 在线未运行 |
| G14 | NOT_RUN | Heuristic 在线未运行 |
| G15 | PASS | 未改恢复预算，原有预算测试保留 |
| G16 | PASS | D4—D9 证据资格审查 |
| G17 | PASS | 六次阶段逐项重建 |
| G18 | PASS | Raw Costmap 可用性评估 |
| G19 | PASS | 几何/内容证据分开 |
| G20 | PARTIAL | 版本标志有，候选/路径空间关系无 |
| G21 | PARTIAL | trace offset 有，完整请求/结果时钟不全 |
| G22 | PARTIAL | 仅有限历史对照，非配对 |
| G23 | PASS | 实现缺陷/安全限制/观测缺口区分 |
| G24 | PASS | 下一步设计决策已给出 |
| G25 | PASS | Jazzy Debug 构建完成 |
| G26 | FAIL | adapter 4/26 失败，原因见上 |
| G27 | NOT_RUN | 本轮无真实运行门禁 |
| G28 | PASS | 真实 Bookstore 运行 0 次 |
| G29 | PASS | 未修改原始证据；显式 Git 范围 |
| G30 | PASS | 未修改 Currency/研究算法 |

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`（本轮新增生产代码、测试和 Analyzer/Monitor 均在对应仓库内；大型原始 Episode、Docker 镜像和外部历史 fixture 不属于 Git 运行依赖）。

`ACCEPTANCE_EVIDENCE_INTEGRITY: FAIL`：G26 仍失败，且真实 ROS 验证未授权/未执行，因此本轮不能标记 COMPLETE。
