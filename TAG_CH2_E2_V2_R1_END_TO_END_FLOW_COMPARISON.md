# TAG_CH2-E2-PILOT-V2-R1：三模式端到端流程对照（离线审计）

状态：`COMPLETE_PENDING_GPT_REVIEW`  
类型：`STATIC_REVIEW + REAL_ROS_VERIFIED`（仅复核既有V2-R1证据；本轮运行次数为0）

## 身份与证据

本审计只读取 Algorithm `d27b60254f8a8f9c621d53537e07da785064ab68`、Explorer
`5c62a42d695e2d299880198d0218644b0c80c78e` 和 Evidence `445863ddff9ac84e8a49cde486cc577d4a01651e` 对应的原始目录。每个模式的 `episode_request.json`、`frontier_explorer.log`、`decision_navigation_closure_summary.json`、`runtime_stop_trigger.json` 均实际存在；其 SHA-256 见 Evidence 仓库的 `source_sha256_manifest.json`。

## 共同生产链

Explorer `FrontierExplorerCore::try_send_next_goal()`（`src/frontier_explorer_core_dispatch.cpp`）先检查生命周期/地图/位姿，再调用 `get_frontier_snapshot()`，随后调用 `filter_frontiers_for_suppression()`。正常模式在 `tag_ch2_decision_mode != tag_ch2_refinement` 时调用 `select_frontier()`/`select_frontier_sequence()`，最后进入 `send_frontier_goal()`；TAG 模式把过滤后的完整池交给 `request_tag_ch2_decision`，收到结果后进入 `accept_tag_ch2_decision()` 和共享 `build_dispatch_goal_pose()`/NavigateToPose。

## 三条实际链

| 环节 | Original MRTSP | Heuristic DP (`Bq=0`) | Ours (`Bq=3`) |
|---|---|---|---|
| 输入/前沿 | Explorer 地图、Costmap、TF；正常 snapshot 与 suppression | 同一 Explorer snapshot/过滤入口 | 同一 Explorer snapshot/过滤入口 |
| 选择入口 | `select_frontier` → `mrtsp`/DP | TAG candidate export → decision cycle；零查询 Baseline 矩阵 | candidate export → 风险/敏感性 → 两阶段查询 → working matrix/DP |
| 运行记录 | `Sending frontier goal (mrtsp)`；无 TAG decision | `FALLBACK_SELECTED`；`query_budget=0`，Planner=0 | `ONLINE_SELECTED`、`FALLBACK_SELECTED`、`NO_QUERY_CANDIDATE`；17 Planner submissions、12 matrix updates |
| 目标构造 | Explorer `send_frontier_goal()` 最终构造 dispatch pose | TAG 结果经 `accept_tag_ch2_decision()` 后走统一构造器 | 同左；查询后工作矩阵只影响 TAG 决策结果，不接管 NavigateToPose 生命周期 |
| 导航 | NavigateToPose | NavigateToPose | NavigateToPose |
| 完成/返航 | `FRONTIER_EXHAUSTED` → `handle_exploration_complete()` → return-to-start | 同一完成链 | 本次为 `TIME_LIMIT_REACHED`；未进入正式返航成功 |

## 实际计数

| 模式 | NavigateToPose | Planner | 矩阵更新 | 结束原因 | 返航 |
|---|---:|---:|---:|---|---|
| P01 | 8 | 0 | 0 | `FRONTIER_EXHAUSTED` | `RETURN_SUCCEEDED` |
| P02 | 9 | 0 | 0 | `FRONTIER_EXHAUSTED` | `RETURN_SUCCEEDED` |
| P03 | 10 | 17 | 12 | `TIME_LIMIT_REACHED` | 未完成 |

P02 的 `FALLBACK_SELECTED` 不是零查询 DP 本身：summary 中同时存在正常 `QUERY_BUDGET_EXHAUSTED` 选择和显式 `BASELINE_FALLBACK_SELECTED` 恢复请求。两者在日志中可区分，不能合并为一种算法。

## 参数核对

三份 `episode_request.json` 的在线配置均为 `max_candidates=12`、`planning_horizon=4`；P02 `query_budget=0`，P03 `query_budget=3`。Explorer 默认声明的 `dp_solver_candidate_limit=15`、`dp_planning_horizon=10`（`src/frontier_explorer_node.cpp`）属于 Explorer MRTSP 参数；TAG 模式在源码中将过滤后的池交给 TAG 决策，实际 P02/P03 记录的生效配置是请求文件中的 M=12、H=4。不能把 Explorer 默认15/10写成 TAG 选择实际值。

## 证据边界

原始目标 dispatch 坐标、frontier reference、frontier size 和 UUID 可由日志逐条恢复；候选池完整成员、裁剪前数量、每个候选信息增益及最终地图栅格快照没有随本批次完整保存，相关字段在后续报告中标为 `NOT_RECONSTRUCTIBLE`。因此本文件证明的是生产调用链和实际目标/终态链，不声称完成历史候选全集重放。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`  
`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`  
本轮 Bookstore/Gazebo/Explorer Start/NavigateToPose/ComputePathToPose 次数：0。
