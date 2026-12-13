# TAG_CH2-BOOKSTORE-S1-FULL-EXPLORATION-AND-S1-DATA-CLOSEOUT-V1

状态：**INCOMPLETE**。

Corridor 派生修正已完成；Bookstore 唯一正式环境启动一次，但在 Explorer Start 前的 G4 稳定 Readiness 阻断。合同禁止第二次 Bookstore 补跑，因此没有把失败 Episode 或空数据写成 PASS。

## 结果

- Corridor：Run 93007=`FULL_EXPLORATION_INCOMPLETE`，Run 94001=`FULL_EXPLORATION_RETURN_COMPLETED`；入选集合保持 6+4，计划关系 77+165=242。
- Bookstore 生产入口 `PLAN_ONLY`：PASS；Gazebo、Explorer、NavigateToPose、ComputePathToPose 均为 0。
- Bookstore 正式运行：Gazebo 1 次，Explorer Start 0 次，Candidate 0，成功 C1 0，选中 Problem 0。
- 首个阻断：`G4_STABLE_READINESS_FAILED`。真实证据记录 `PLANNER_STATE_NOT_ACTIVE`、`CONTROLLER_STATE_NOT_ACTIVE`、`BT_NAVIGATOR_STATE_NOT_ACTIVE`、Occupancy/Raw Costmap/Global Costmap/Local Costmap 消息为 0、TF 不可用、`CLOCK_NOT_ADVANCING`。
- 最终跨场景清单：Corridor 10 个，Bookstore 0 个，总计划关系 242；不具备两场景完整 C2/C3 输入资格。
- 正式 C2 Context：0；正式 C3 查询：0。

## 身份

| 项目 | 实际值 |
| --- | --- |
| Algorithm 运行时 HEAD | `4d574d5d7b0639401e522236541f14e8cf9393b0` |
| Explorer | `11bf6c2a542d05c924d1902e1e72588f9932ece2` |
| Configuration ID | `064180437270187daf19f0b12d9c6ce5e9c2faa071622ab565cc5b4fc4e64e01` |
| Bookstore World SHA | `ff40af6491f64be438fbf6d40298d981ef7a5f5ffb7f4489aeee00d885121498` |
| Launcher SHA | `d778d15102a94e80cb383b02a8583aa56609885c829bf8d012fc178d77358088` |
| Raw Bookstore evidence | `/home/robot/TAG_CH2_BOOKSTORE_S1_FULL_EXPLORATION_AND_COHORT_CLOSEOUT_20261214_RUN95002` |
| Plan-only evidence | `/home/robot/TAG_CH2_BOOKSTORE_S1_FULL_EXPLORATION_AND_COHORT_CLOSEOUT_20261214_PREFLIGHT_95001` |

大型 benchmark/ROS 日志保留仓库外，SHA 与路径见 [RAW_EVIDENCE_INDEX.json](RAW_EVIDENCE_INDEX.json)。

## 验收与测试

- 离线专项测试：27/27 PASS；覆盖真实 Corridor 资格复算、权威 C1 Manifest、非空阶段边界、缺失 Manifest 反例和生产模式边界。
- Corridor 统一 Manifest：`CORRIDOR_S1_COHORT_CORRECTION_PASS`。
- Bookstore 生产入口：`BOOKSTORE_S1_RUNTIME_ENTRYPOINT_PASS`（仅 Plan-only 门禁）。
- Bookstore 完整探索与 C1 数据：`INCOMPLETE`，首个阻断为 G4 readiness，不是 Currency 或 Explorer Start 失败。
- `RUNTIME_DEPENDENCY_GIT_COVERAGE`：`PASS`。正式入口、后处理、Bookstore 模式适配、专项测试和报告均已纳入本次 Algorithm 提交；World、Docker 镜像、Jazzy 安装和大型原始日志作为已记录外部依赖保留仓库外。
- `ACCEPTANCE_EVIDENCE_INTEGRITY`：`INCOMPLETE`；Bookstore 强制真实探索、C1 和两场景 cohort 条件未满足。

本轮已停止；不自动补跑 Bookstore/Corridor，不创建 C2/C3，不修改 Ours。
