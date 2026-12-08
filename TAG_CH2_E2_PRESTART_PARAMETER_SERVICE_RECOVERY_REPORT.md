# TAG_CH2-E2-OURS-PRESTART-PARAMETER-SERVICE-RECOVERY

状态：`INCOMPLETE（源码修复、强制测试、Debug 构建、真实 Readiness 与唯一 Pilot 已完成；完整 Pilot 验收未完成）`

## 结果摘要

本任务修复了正式入口的参数契约问题，并完成真实 G0–G5 Readiness。真实 C++ 参数服务验证确认：`max_refreezes` 未声明时，单项查询返回 0，原 32 项批量查询返回 0，去除该项的 31 项批量查询返回 31，逐项查询 31 项全部正确。修复后正式参数回读为 75 项，Readback、Audit、Persistent lifecycle 和稳定 Readiness 均 PASS。

唯一确认的正式 Start 为 `TAG_CH2-E2-OURS-PILOT-CONTINUATION-20261208-01`。运行实际进入 Ours 决策链，但在 `TIME_LIMIT_REACHED` 时未完成自然前沿耗尽和成功返航；Stop 与 Cleanup 全部确认。因此本次不是完整探索成功，也不是论文统计样本，未启动第二次正式 Episode。

## 身份与构建

| 项目 | 值 |
|---|---|
| Algorithm source | `db45581382f2b6b29732f5d1fac92ff76339cd8d` |
| Explorer source | `afb52e1cac7e3374589ba6c2ae09d2201c6feade` |
| Image | `autonomous-exploration-benchmark:jazzy-harmonic` / `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59` |
| Algorithm executable SHA256 | `dcb8c9d890e1db49b8188c16963c441b8f55ea09c1e9c63309452e435d254675` |
| Explorer executable SHA256 | `1ee8d9d2e44233c813d258380f21ffaf85b2940b3f63e3ea7c333f3f5fcd70fe` |
| Explorer node library SHA256 | `a0cfef2dacbfefd126ca1160574d00d92d2d2b974835572a6f361ecf5db18406` |
| Deployment manifest SHA256 | `1b56b8d6333f1512d318007578bde097b38c8c6f845d06940bac9a002250c477` |

## 修复与测试

- 移除 Launch 中不存在的 `max_refreezes` override；保留 C++ 固定 `decision_config_.max_refreezes=0U`。
- 修复 prestart gate 三种 argparse 模式的参数边界。
- Audit 现在验证详细 parameter results、节点集合、规格数量、名称、类型、值、状态、Run/Source ID、hash 和时间字段。
- 新增实际 C++ 服务回读测试、CLI 三模式测试及 summary-only 反例测试。
- 离线 gate/CLI/Runner/E2 preflight/Persistent contract/Capture 测试全部 PASS；Jazzy 容器 fake-ROS 三模式全部 PASS。
- Debug CTest：path refinement 16/16 PASS，Explorer 11/11 PASS；ROS adapter 24/26，其中 2 个为既有外部历史 fixture 缺失，不涉及本修复。

## 真实门禁与 Pilot

`continuation_preflight_01` 的 E2→E1 无 Gazebo Preflight PASS；`continuation_readiness_01` 的参数回读、Audit、Persistent lifecycle、稳定 Readiness PASS，未发送 Start。正式 Pilot 的 Start 前门禁 PASS，Start 响应为 accepted。

证据目录：`/home/robot/TAG_CH2_E2_PRESTART_PARAMETER_RECOVERY_EVIDENCE/continuation_episode_01/`。

- Bookstore 1 次，确认 Start 1 次；本任务无第二次 Start。
- Ours participation：`PASS`，9 个正式 decision request 均来自 `TWO_STAGE_OURS_ONLINE`。
- 查询：统计 10 次 Planner query submission；决策 1/2/3/5/7 出现 Phase 1，决策 3/5/7 还出现 Phase 2；决策 3 和 5 的 `selection_basis=RISK_SENSITIVITY`。
- 风险/敏感性：风险字段有效；Phase 2 的 Risk×Sensitivity 选择证据出现。部分决策在 Currency 失效前未完成 Phase 2，保留部分状态。
- 矩阵：decision 1 使用 Working revision 2，decision 3 使用 Working revision 3；最终 DP 采用 Working Matrix，未采用 Baseline。
- Planner：真实 ComputePathToPose 终态已进入原始 trace；汇总 10 次提交、9 次可信 admission。
- Navigation：2 个 NavigateToPose 目标均出现真实终态 5（CANCELED），运动观测和取消证据已保存；未出现成功返航。
- Currency：出现 `POST_QUERY_CURRENCY_CHECK`、`DECISION_CURRENCY_CHECK` 和 `INITIAL_FREEZE` 的 stale/refresh 证据；部分恢复达到 `MAX_REFREEZES_REACHED`，不能统称为单一 Currency 失败。
- 终止：`TIME_LIMIT_REACHED`，`episode_complete=false`，`RETURN_SUCCEEDED` 未发生。`application_stop=CONFIRMED`、Oracle idle、全部清理角色 CONFIRMED。

## 首个异常与结论

首个影响连续探索的异常是已接受的第二个导航目标随后进入 CANCELED，紧接着出现 `POST_QUERY_CURRENCY_CHECK:INPUT_REFRESH_REQUIRED` 和恢复链；后续多个 decision 在 Currency 检查/重新冻结预算处终止，Explorer 高层日志未再产生新的有效目标链，最终由有界时间门禁停止。原始证据同时显示 Planner 和 Ours trace 有效，因此不能将其概括为单一参数或 Currency 故障。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`  
`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`  
`CORE_READINESS_EVIDENCE_COMPLETE: PASS`  
`FULL_DIAGNOSTIC_EVIDENCE_COMPLETE: PASS（大型原始日志保留在仓库外）`  
`SKILL_SOURCE_PATH: /home/robot/.agents/skills/tag-ch2-delivery/SKILL.md`  
`SKILL_SOURCE_SHA256: 1f5869bfe21f08498673e081fb62416ffa93b826e05d0a3b28a773772c2007f2`

本报告不把单次未完成 Pilot 当作算法优越性证据；不自动启动下一轮或正式论文实验。
