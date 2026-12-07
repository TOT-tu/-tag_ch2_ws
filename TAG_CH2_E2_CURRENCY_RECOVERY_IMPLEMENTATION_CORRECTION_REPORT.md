# TAG_CH2-E2-CURRENCY-RECOVERY-IMPLEMENTATION-CORRECTION

状态：`INCOMPLETE / IMPLEMENTATION_GAP`

## 修改内容

Algorithm最终提交：`8b25c8e07427745aa7c785a5b3cec3eccb26a844`；Explorer最终提交：`1f96358bad2f001c8de59924c0df4abc0fd58bd2`。两仓已成功推送并完成远程回读。

Algorithm：

- `tag_ch2_decision_cycle.cpp` 将仅在无身份/端点/参数/来源异常时的 Costmap 内容或几何变化标记为类型化 `INPUT_REFRESH_REQUIRED`；旧冻结结果不再继续输出。
- 保留 `RESTART_REQUIRED` 穿过最终输出阶段，避免被覆盖为 `NO_VALID_DECISION`。
- `tag_ch2_online_decision_node.cpp` 将初始联合输入的可恢复变化发布为 `STATUS_RESTART_REQUIRED`，并保留 `recoverable_raw_cost_change` 机器字段。

Explorer：

- `frontier_explorer_core_dispatch.cpp` 删除正常 Decision Attempt 对恢复上限的旧双重限制；Attempt 仅用于审计身份，连续恢复失败计数仍有界。
- `frontier_explorer_node.cpp` 仅依据显式恢复字段和已确认清理状态重新调度正常决策，不采用旧结果或旧矩阵。
- `test_control_service_and_idle.cpp` 增加 `RestartRequiredRefreshesInputInsteadOfUsingOldGoal`，并更新正常多次决策回归。

未修改 MRTSP、前沿搜索、Preemption 判据、Escape/Blocked Goal、Nav2/SLAM、风险/敏感性/统一代价/DP数学定义。

## 核心闭环证据

| 项目 | 状态 | 证据 |
|---|---|---|
| 旧Decision失效 | PASS | `test_tag_ch2_decision_cycle` 中 raw Costmap硬失效用例 |
| 新联合快照 | NOT_VERIFIED | 需要真实跨Decision ROS输入；本轮禁止仿真 |
| 新 `C_lower` 构建 | NOT_VERIFIED | 现有跨进程新Batch闭环未覆盖 |
| 新零查询DP | PARTIAL | `test_tag_ch2_decision_cycle` 零查询路径通过，但未与Explorer同一消息链贯通 |
| 新Decision Result | PASS | `RESTART_REQUIRED` 状态保留回归通过 |
| Explorer新目标派发 | PARTIAL | Explorer恢复状态接收测试通过；未完成Algorithm→ROS→Explorer端到端测试 |

## 安全回归

- Ours Admission：PASS（`test_tag_ch2_real_decision_oracle`，STALE结果不再写入工作矩阵）。
- Planner预算：PASS（既有预算测试通过；本轮未重置预算）。
- Action Cleanup：PASS（既有受影响回归通过）。
- Stop：PASS（Explorer既有10项CTest通过）。
- 身份映射：PASS（既有source/sequence门禁测试通过）。

## 测试结果

Jazzy Debug构建成功，CMake配置为Debug，未定义 `NDEBUG`。实际通过：

- Path Refinement：16/16；
- Explorer：10/10；
- 受影响Path/Adapter专项：`test_tag_ch2_decision_cycle`、`test_tag_ch2_online_admission`、`test_tag_ch2_real_decision_oracle`、`test_preemption_flow`、`test_control_service_and_idle` 全部通过；
- `scripts/e2/test_capture_e2_runner.py`：7/7，通过容器入口立即退出证据保全（包含退出码17、stdout、stderr）。

ROS adapter完整24项中22项通过；2项历史首槽测试因依赖仓库外的固定Problem原始目录缺失而失败：
`/home/robot/TAG_CH2_C1_FIXED_PROBLEM_VERIFY_20261115/real_bookstore_resume_02/problem_2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478/problem_manifest.json`。
这两项不属于本轮源码回归，未伪造夹具或标记PASS。

T1—T9完整端到端矩阵尚未全部实现：当前只有输入失效/状态保留、正常多次Attempt、Ours过期Admission和容器失败保全有直接回归；跨Algorithm消息链的新Batch/C_lower/新DP/派发闭环仍为 `NOT_IMPLEMENTED` 或 `NOT_VERIFIED`。

## 运行边界

`Bookstore=0`，`Corridor=0`，`Real Explorer Start=0`，`Real NavigateToPose=0`，`Real ComputePathToPose=0`，`REAL_EXPLORATION_NOT_EXECUTED`。

证据和构建工作区位于仓库外：`/home/robot/TAG_CH2_E2_CURRENCY_RECOVERY_FIX_20261207/` 及本轮Jazzy容器临时工作区。旧E1未跟踪文件保持不变。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

`ACCEPTANCE_EVIDENCE_INTEGRITY: FAIL`：强制T1—T9闭环尚未全部具备当前源码对应的实际断言，不能标记离线修复完成，也不得进入真实运行。

Git交付：Algorithm `origin/main=8b25c8e07427745aa7c785a5b3cec3eccb26a844`；Explorer `origin/tag-ch2-dev=1f96358bad2f001c8de59924c0df4abc0fd58bd2`。
