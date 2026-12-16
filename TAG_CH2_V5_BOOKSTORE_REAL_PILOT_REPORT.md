# TAG_CH2-V5-BOOKSTORE-ROLLING-DECISION-REAL-PILOT

## 结论

本轮授权的唯一一次真实 Bookstore S0 Episode 已执行并完成清理。交付状态为：**真实 Pilot 已完成取证，但完整探索未成功**；不进行第二次 Start 或补跑。

| 验收状态 | 结果 | 证据结论 |
| --- | --- | --- |
| `V5_RUNTIME_VERIFIED` | PASS | 生产参数回读为 `FULL_PLANCOST_DA_DIRECTION_V1`，日志中的 V5 决策入口实际完成 6 次决策 |
| `ROLLING_CONTENT_RECOVERY_VERIFIED` | PASS | Decision 3 观察到 Raw-only 且几何兼容的变化；16 条 Planner 结果以 `ONLINE_ESTIMATE` 接纳，矩阵完成、DP 完成并派发目标 |
| `FULL_EXPLORATION_COMPLETED` | FAIL | 未出现 `FRONTIER_EXHAUSTED`、返航目标或 `RETURN_SUCCEEDED`；随后触发 `EXPLORATION_RECOVERY_EXHAUSTED` |

停止、IDLE 和 Cleanup 独立结果均为 PASS：应用 Stop 已确认、Oracle 为 `ORACLE_IDLE_CONFIRMED`、进程和容器清理已确认。`STOP_CONFIRMED` 不等于探索成功。

## 版本、部署与门禁

- Algorithm：分支 `feature/ch2-v5-full-plancost-rolling-decision`，SHA `9d355fab7f6d2a71eb18e594f204b4ad01c127b7`。
- Explorer：分支 `feature/ch2-v5-full-plancost-rolling-decision`，SHA `79c63e292b2ed5022b680c7233f7b2c705d1d4d4`。
- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`，实际 image ID 与冻结值一致：`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。
- 实际 ROS：Jazzy，实际 RMW `rmw_fastrtps_cpp`，`ROS_LOCALHOST_ONLY=0`，运行域 `224`。
- Debug 部署 Manifest 验证通过；算法二进制嵌入 `9d355...`，Explorer 库嵌入 `79c63...`。
- 主机 X11 `xdpyinfo` 和 `glxinfo` 预检通过；容器内 GLX 证据保存在 `attempt_01.container_glxinfo_B.txt`。
- 无 Start 预检 PASS；Persistent GetState 生命周期门禁 PASS；Bookstore readiness 稳定门禁 PASS；参数回读 84 项全部 PASS；Start 送达 1 次且仅 1 次。
- 运行前后两个源码仓库的已跟踪生产文件均无修改。五份既有未跟踪审计文档保留，未加入本次提交。

本次部署的核心 C++ 测试为 18/18 PASS，受影响的 V5、Planner Action、Action Evidence、Oracle 和 deterministic/recovery 测试通过。初次 CTest 的 Python Action Evidence 项因临时构建路径未挂载而失败；补齐同一源码和脚本挂载后原测试通过。该包装路径问题不是 V5 生产入口失败，也未在真实运行中放宽门禁。

## 运行配置

Run ID：`86207`  
Episode ID：`TAG_CH2_V5_BOOKSTORE_ROLLING_DECISION_S0_86207`  
场景/起点：`Bookstore / S0`  
算法：`FULL_PLANCOST_DA_DIRECTION_V1`  
`max_candidates=4`，`configured_K=8`，`K_eff=min(8,M)`，`distance_weight=1.0`，`sensor_range_m=0.0`，`gain_exponent=0.0`，`relative_cost_slack=0.10`，`orientation_weight=0.20`。`lightweight_raw_cost_currency_enabled=false`。

## 真实决策与 Planner 统计

| 项目 | 实际结果 |
| --- | ---: |
| 决策请求 | 6 |
| Planner 实际提交 | 37 |
| Planner 原始成功终态 | 37 |
| `B3_CURRENT` 接纳 | 18 |
| `ONLINE_ESTIMATE` 接纳 | 16 |
| `DIAGNOSTIC_ONLY`（未用于正式矩阵） | 3 |
| Planner 预提交拒绝 | 1 |
| `FULL_MATRIX_RESOLVED` | 2 次 |
| `PARTIAL_MATRIX` | 4 次 |
| Final DP 实际执行 | 2 次 |
| Baseline fallback | 0 次 |
| Raw-costmap pair 记录 | 55 个 JSON 记录，全部写出 |

Decision 1 使用 4 个 `B3_CURRENT` 结果，矩阵完整，DP 输出序列 `[1,2]`，首目标已派发。Decision 3 使用 16 个 `ONLINE_ESTIMATE`，矩阵完整，DP 输出序列 `[1,4,2,3]`，首目标已派发。两次 DP 使用的都是明确记录的 `WORKING` 矩阵；没有将 `ONLINE_ESTIMATE` 伪标记为 `B3_CURRENT`。

Decision 3 的每条接纳记录均满足：`full_currency_status=STALE`、`raw_cost_changed=true`、`geometry_incompatible=false`、`rolling_matrix_eligible=true`，最终接纳状态为 `ONLINE_ESTIMATE`。这是真实观察到的 V5 滚动内容恢复，不是离线回放。

## Currency、结构变化与失败分类

滚动观测中，Raw 变化事件共 34 个 Currency 诊断观测，其中 32 个为几何兼容的 Raw-only 变化，集中出现在 Decision 3；对应的 16 次 Planner 查询全部被 `ONLINE_ESTIMATE` 接纳。结构性不一致观测 4 次，分别发生在 Decision 2、4、5、6；这些记录的 `geometry_incompatible=true`，没有按普通内容更新放行。

重要事件链如下：

1. Decision 1 首目标完成 DP 后派发。首个异常是 NavigateToPose dispatch 1 以 Nav2 状态 6（ABORTED）结束。Benchmark 原始日志同时记录 `compute_path_to_pose` action server acknowledgement timeout、`follow_path` result 获取失败和 NavigateToPose abort。
2. 随后的 Decision 2 在查询后发现 occupancy/costmap 几何不一致（例如 costmap 从 `203x177` 变为 `203x178`，origin 也变化），结果被标记 `HARD_INVALIDATION:...STRUCTURAL_RESULT_INVALID`，矩阵保持 `PARTIAL_MATRIX`，未进入 DP。
3. Decision 3 发生 Raw-only、几何兼容变化。V5 允许普通估计继续查询，16 条结果均为 `ONLINE_ESTIMATE`，完成矩阵和 DP，并派发第二个目标。这证明地图内容变化不再自动造成完整 Decision 废弃，但不证明这些代价在最新地图下具有严格最优性。
4. Dispatch 2 期间机器人接近目标；Explorer 的安全抢占逻辑记录 `distance=0.23 m` 小于 `goal_preemption_complete_if_within_m=0.50 m`，请求取消并得到 terminal status 5（CANCELED）。随后该决策被记录为 `RECOVERABLE_RAW_COST_CHANGE`。
5. Decision 4 在 Planner 提交前因新的结构性几何不一致被有界拒绝，未提交查询。Decision 5、6 虽有 Planner 成功终态，但查询结果在接纳时检测到结构性失效，分别出现 `DIAGNOSTIC_ONLY`，没有进入正式矩阵。
6. 最终 Explorer 记录 `input_refresh_failure_count=1`、`nonrefresh_failure_count=2`，触发 `EXPLORATION_RECOVERY_EXHAUSTED:NONREFRESH_FAILURE_LIMIT`。直接停止原因是恢复预算耗尽；后续无法恢复的原因是连续的结构性地图/结果失效与一次导航动作取消，而不是把全部问题归为 Currency 失败。

因此，本轮同时证明：普通 Raw-only 更新的 V5 接纳链有效；结构性几何变化仍被拒绝；当前完整探索仍受 Nav2 首次动作异常和后续结构性 costmap 变化/恢复策略影响。

## 导航与结束状态

- `NavigateToPose` 正式目标：2 个。
- dispatch 1：目标已接纳，terminal status 6（ABORTED）。
- dispatch 2：目标已接纳，terminal status 5（CANCELED）；无导航成功目标。
- dispatch 1 终态到 dispatch 2 接纳的观测时间间隔约 2.47 s。
- `FRONTIER_EXHAUSTED`：FAIL/未观察到。
- `RETURN_SUCCEEDED`：FAIL/未发生返航派发。
- `STOP_CONFIRMED`：PASS。
- `IDLE_CONFIRMED`：PASS。
- `CLEANUP_CONFIRMED`：PASS；Oracle idle、Explorer、Algorithm、Benchmark、metrics、observer 和控制会话均完成清理，Docker 容器已移除。

## 与 86204/86206 的差异及研究含义

本轮不是旧版“Raw-only 变化即在 Planner 提交前持续拒绝”的复现。真实 Decision 3 明确允许 `ONLINE_ESTIMATE` 参与普通滚动矩阵和 DP；同时 Decision 2、4、5、6 的结构性变化仍被安全拦截。因此，V5 修复了目标接纳语义的一部分，但没有把更新地图下的规划结果变成严格当前认证结果，也没有解决所有导航与结构性地图连续变化问题。

本轮单次真实 Pilot 不能证明算法性能优越性、完整探索成功率或重复性。下一阶段若获准，应优先针对首个 `compute_path_to_pose`/NavigateToPose 异常和结构性 costmap 几何连续变化设计独立诊断或重复性测试；本任务不自动启动下一轮。

## 证据与交付

大型原始证据保留在仓库外：

`/home/robot/TAG_CH2_V5_BOOKSTORE_ROLLING_DECISION_REAL_PILOT_20261216/attempt_01`

该目录约 1.92 MB、161 个文件，包含 Explorer/Algorithm/Benchmark 原始日志、6 组 Decision JSON/Trace、55 个 Raw Costmap pair、Planner/Currency/Navigation 诊断、地图/轨迹/里程、Stop/IDLE/Cleanup、容器状态、Manifest 与运行身份。仓库内仅提交本报告、JSON 报告和证据索引；原始证据不复制进 Git。

关键证据文件 SHA 与路径见 `TAG_CH2_V5_BOOKSTORE_REAL_PILOT_EVIDENCE_INDEX.json`。机器可读总结见 `TAG_CH2_V5_BOOKSTORE_REAL_PILOT_REPORT.json`。

本次交付没有算法源码修改；Git 提交仅包含本轮报告与证据索引。提交后停止，等待独立审查。
