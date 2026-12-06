# TAG_CH2-E2-V2-R1 根因优先级与修改建议

状态：`PARTIAL_COMPLETE_EVIDENCE_LIMITED`

## P0：手动 Original 与自动 P01 运行基线未证实同构

**新增最高优先级审查项。** 实际冻结镜像的 RViz 兼容入口启动的是
`roadmap_explorer/roadmap_exploration_server`，而 P01 启动的是部署目录中的
`frontier_explorer`。镜像 `frontier_exploration_ros2/config.yaml` 与 P01
YAML 还在 preemption、escape、settle 和 DP horizon 等参数上不同。因而手动
Original 与自动 P01 不能直接视为同一基准。P01 Dispatch 4 的 preemption
反事实因缺少候选快照和替代目标证据仍为 `NOT_VERIFIABLE`，不能据此断言
preemption 是停滞根因。

证据：`TAG_CH2_E2_MANUAL_ORIGINAL_VS_AUTOMATED_P01_PARITY_AUDIT.md`、
`manual_vs_automated_runtime_parameter_diff.csv`、
`P01_DISPATCH4_PREEMPTION_COUNTERFACTUAL_FEASIBILITY.md`。

处置：在新的公平性合同和安全状态机测试前，不静默恢复 preemption、escape
或 horizon=8；保留长时导航的 `ROOT_CAUSE_NOT_VERIFIED` 分类。

## P0：先补证据，不立即改算法

**问题：按 Goal UUID 的控制链证据不完整。**  
模块：E2 observer/运行证据导出；输入：P01/4、P02/6、P03/8、P03/10 长时 Goal。  
行为：有 Navigate feedback 和终态，但缺少同一 UUID 绑定的 odometry、cmd_vel、controller/progress、costmap 诊断。  
影响：三模式均可能；无法判定 105 是否共同控制器根因。  
分类：`SUPPORTED_FAILURE_MECHANISM` / `NOT_VERIFIED`。  
建议：增加按 Goal UUID 和 sim-time 窗口绑定的原始证据；不改 Nav2 参数，不改目标权重。

## P1：目标候选快照不可复验

**问题：候选完整池和排序中间值未随 Pilot 保存。**  
模块：Explorer candidate export 与 TAG decision audit；输入：P02 图3、P03 每次 decision。  
行为：可见 selected source index 和部分 matrix trace，但无法回答右上角候选是否属于同一池，也无法精确统计首目标翻转。  
分类：`CONFIRMED_EVIDENCE_GAP`（不是已证实算法缺陷）。  
建议：保存过滤前/后候选、source index、代表 Pose、gain/cost/validity、baseline/working DP 序列。

## P2：P03 查询后失效与 fallback

**问题：P03 真实运行中出现 `POST_QUERY_CURRENCY_CHECK:RECOVERABLE_RAW_COST_CHANGE`。**  
模块：TAG decision cycle currency gate；输入：查询后的 raw Costmap 内容变化。  
行为：工作矩阵结果不能继续作为当前决策依据，随后 baseline fallback；这解释了部分在线精化未持续，不证明查询本身改善导航。  
分类：`CONFIRMED_RUNTIME_BEHAVIOR`，不是未经审查的缺陷。  
建议：先保留并量化发生率；若需修复，单独审查 currency/Admission 合同。

## P3：目标构造/局部导航可行性

P01/4、P02/6、P03/8 都在具体 dispatch pose 上长时运行，其中 P01 无 TAG 查询也失败。  
分类：`POSSIBLE_ALTERNATIVE_EXPLANATION`。  
可能涉及目标靠近障碍、末端 yaw、局部避障或 Progress Checker，但当前证据不足以选择其中之一。任何 Nav2 参数或选择权重修改都应在补证据后进行。

## 核心问题回答

Q1：三模式共享 Explorer 搜索/过滤/Action/完成链，选择入口不同。  
Q2：源码显示前沿提取、基础过滤和完成判断共享；TAG 在选择前插入 decision gate。  
Q3：P02 右上角候选原因 `NOT_RECONSTRUCTIBLE`，缺少历史候选池。  
Q4：P03 绕路无法闭合为目标选择或局部避障单一原因。  
Q5：Original 也长时失败，说明共享 Nav2/目标可行性机制是优先调查方向。  
Q6：P02/6 与 P03/8 的 105 现象相同，但共同根因 `ROOT_CAUSE_NOT_VERIFIED`。  
Q7：精确首目标翻转次数 `NOT_DETERMINED_FROM_COMPLETE_RECORD`；17 次查询/12 次更新不能替代。  
Q8：P01/P02 仅具 Explorer 完成/返航意义，无空间覆盖率资格。  
Q9：P03 至少主要消耗在 dispatch 8 长时导航及后续时间上限窗口；阶段比例未测量。  
Q10：优先补齐 Goal 绑定诊断与候选快照，再审查 currency/fallback；暂不重构 Nav2 或调权重。

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`（声明严格受证据范围限制）  
`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`（本轮仅新增离线脚本、报告和小型派生证据）
