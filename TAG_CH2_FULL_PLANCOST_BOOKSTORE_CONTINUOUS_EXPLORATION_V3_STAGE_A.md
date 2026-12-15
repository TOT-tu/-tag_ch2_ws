# TAG_CH2 FULL_PLANCOST Bookstore V3 — Stage A 修复与验证记录

## 状态

`IN_PROGRESS`：阶段 A 源码修复和门禁测试完成，阶段 B 的一次真实 Bookstore S0 连续 Episode 尚未执行。

本报告不把离线或合成测试当作真实机器人探索证据，也不修改论文正文、历史实验数据或原始证据。

## 版本与范围

- Algorithm 基线：`f5766e7001ba1e65d643e52392b5d02791007197`
- Explorer 基线：`517a5b79d186f64155fef1e3431c7194bbaa6631`
- 开发分支：`feature/ch2-bookstore-continuous-exploration-v3`
- 目标生产策略：`FULL_PLANCOST_DA_DIRECTION_V1`
- 本阶段未启动 Gazebo、Explorer Start、Nav2 真实查询或新的科研 Episode。

## 86162 根因复核

上一轮原始证据显示，Decision 2–4 的查询完成后触发了最终 Currency 检查，原因是正式地图/Costmap 内容更新被旧的严格单快照规则整体拒绝；该拒绝缺少足够细的最终观测记录。Decision 5–6 同时包含普通 Planner 失败，旧实现将其整体降为 `PARTIAL_MATRIX_NO_ESTIMATE`，导致 Explorer 没有可继续使用的决策结果。

本阶段没有把所有变化统称为 Currency 失败：

- 结构性身份、坐标系、epoch、端点、Planner 配置、无效路径、未确认 Action 终态或 Cleanup 仍然拒绝；
- 只有 `FULL_PLANCOST_*` 且观测明确为 Raw Costmap 内容更新时，才允许滚动矩阵语义；
- 普通 Planner 失败仍然是未知边，不被伪装成物理不可达；
- 可信 `NO_VALID_PATH` 仅在错误码 208、Action 终态 `ABORTED`、身份/终态/Cleanup 全部满足时记为不可达。

## 实现映射

1. `tag_ch2_online_admission.*`：新增保守的 `ROLLING_PLANNER_MATRIX` 资格边界。Raw-only 内容更新可作为 `ONLINE_ESTIMATE`，Occupancy、身份、epoch、geometry、candidate、endpoint、参数、Planner/source/fence/age/result 变化均不放行。
2. `tag_ch2_real_decision_oracle.*` 与 `tag_ch2_query_lifecycle.*`：传递滚动资格；补充 Query Currency 和原始 Action/Planner 诊断；修正 208 无路径分类，区分普通失败、错误码 0、Cleanup/身份异常。
3. `tag_ch2_decision_cycle.*`：增加 `STRICT_SINGLE_SNAPSHOT` / `ROLLING_PLANNER_MATRIX` 语义；部分矩阵将未知边屏蔽为不可用而非不可达，保持 `K_eff` 不变，仅在选中序列全部由已准入边组成时输出 `PARTIAL_MATRIX_USABLE`，否则输出 `PARTIAL_MATRIX_UNUSABLE`。
4. `tag_ch2_decision_ros_bridge.*` 与 `tag_ch2_online_decision_node.cpp`：输出滚动矩阵和部分矩阵诊断字段。
5. `frontier_explorer_node.cpp`：仅对明确 `PARTIAL_MATRIX_UNUSABLE:*` 的 FULL_PLANCOST 结果请求一次显式 Baseline fallback；普通失败不被泛化为 Baseline。生产入口测试使用真实的 `tag_ch2_refinement` + `tag_ch2_selection_strategy=FULL_PLANCOST_*` 参数组合。

## 强制测试矩阵

| 类别 | 实际验证 | 结果 |
|---|---|---|
| 宿主 Algorithm CTest | 18/18 | `PASS` |
| Jazzy Debug Algorithm CTest | 18/18 | `PASS` |
| Jazzy Debug ROS Adapter CTest | 26/26（含 deterministic chain、JSON、Currency、Planner 分类） | `PASS` |
| Explorer 控制/连续入口 CTest | 43/43 | `PASS` |
| 208 trusted no-path / ordinary failure / code-0 untrusted / identity-cleanup cases | `test_tag_ch2_real_decision_oracle` | `PASS` |
| Raw-only rolling admission / occupancy、身份等硬拒绝 | `test_tag_ch2_online_admission` | `PASS` |
| Full rolling matrix / partial usable / partial unusable | `test_tag_ch2_decision_cycle` | `PASS` |
| Full PLANCOST unusable partial → explicit baseline fallback | `test_control_service_and_idle` | `PASS` |
| 外部历史 C4 fixture | 本阶段未作为生产修复证据使用 | `BLOCKED/NOT_RUN` |

Jazzy 构建使用 Debug 模式、Algorithm/Explorer 源码身份覆盖值分别对应上述基线 SHA；真实部署前必须改为阶段提交后的精确 SHA，并重新执行 G0/G1 身份门禁。

## 阶段结论

阶段 A 的源码修复、生产入口测试和必要回归已完成，未产生新的科研数据。当前可以进入 G0–G8 预启动门禁；只有所有门禁通过后，才允许发送本轮唯一 Explorer Start 并执行一次连续 Bookstore S0 Episode。阶段 B 失败时不得自动重启或补跑。

## 交付完整性自审

- `RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：本阶段使用的 Algorithm/Explorer 生产源码、测试和阶段报告均在对应仓库；ROS/Jazzy、Nav2、Gazebo 和 Docker 镜像属于已记录的外部环境依赖；大型原始日志继续保留在仓库外。
- `ACCEPTANCE_EVIDENCE_INTEGRITY: PARTIAL`：阶段 A 的源码和合成/生产链测试证据完整；阶段 B 尚未执行，因此真实 Bookstore 连续探索、G0–G8 现场证据和完整探索结论仍未验证。
- 测试证据类型：核心/Adapter/Explorer 测试为 `STRUCTURED_TEST_RESULT`；本报告为 `REPORT_SUMMARY`。Jazzy 构建日志保留在本机临时构建目录，真实运行前将重新生成并核对精确提交 SHA。
- 阶段恢复提交：将在本报告对应的阶段 A Algorithm 与 Explorer 提交后补录完整 SHA；当前工作树仍未交付阶段提交。
