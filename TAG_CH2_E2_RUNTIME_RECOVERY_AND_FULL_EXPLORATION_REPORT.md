# TAG_CH2-E2-RUNTIME-RECOVERY-AND-FULL-EXPLORATION 报告

## 1. 状态和边界

```text
FINAL_STATUS = COMPLETE_PENDING_GPT_REVIEW
FULL_EXPLORATION = COMPLETED
FALLBACK_ONLINE_SUPPORT = VERIFIED
SOURCE_MAP_ASSOCIATION = NOT_VERIFIED
COVERAGE_REFERENCE = NOT_VERIFIED
FORMAL_THESIS_STATISTICS = NOT_AUTHORIZED
```

本轮是一次真实 ROS 诊断性技术验证，不是论文正式统计样本。完整探索指当前
Bookstore 地图中出现可信 `No more frontiers found`，完成返航并安全停止；它不证明
100% 环境覆盖、严格地图同源或策略优越性。

## 2. R1—R2：规范和生产修复

V2 权威指南已补齐 G0—G8 细则、环境对照、X11 实连、180 秒统一 readiness、
10 秒稳定复查、故障分类和诊断性复测条件。双仓 AGENTS 与共享 Skill 的恢复规则
已统一，未扩大正式科研 episode 权限。

生产修复分别冻结为：

- 算法：`c01a73c85a5c39e329e2ce49be5aeb48d46d4a34`；
- Explorer：`7cbfeb61e448bb085af2dd8f31dc418bbe0f28e1`。

算法补齐基准 DP 对 occupancy 变化的拒绝、初始冻结失败的结构化分类及节点传播；
Explorer 仅允许明确 `RECOVERABLE_RAW_COST_CHANGE` 进入一次基准降级，普通超时或
未知原因会安全阻断。导航终态后降级资格复位。

## 3. T1—T3 和构建

在既有 Jazzy 专用编译容器中，对最终冻结源码执行联合 Debug 构建，确认测试命令
未定义 `NDEBUG`。

| 要求 | 生产入口和实际断言 | 实际命令/结果 | 证据 |
|---|---|---|---|
| T1 初始失效分类 | `RealRosDecisionOracle::acquire_initial_freeze()`；raw-only、混合/未知分类断言 | `test_tag_ch2_real_decision_oracle`，25/25 PASS | 编译容器输出及生产提交 |
| T2 基准完整资格 | `run_decision_cycle()`；最终输出前 occupancy 变化必须拒绝 | `test_tag_ch2_decision_cycle`，PASS | 编译容器输出及生产提交 |
| T3 导航机会门禁 | `receiveTagCh2DecisionResult()`；非 raw 拒绝、raw-only 仅一次降级、终态复位 | `test_control_service_and_idle`，PASS | 编译容器输出及 Explorer 提交 |
| 三包 Debug 构建 | Explorer、path refinement、ROS adapter 当前源码 | `colcon build --cmake-args -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON`，PASS | 冻结部署 install |

这三项测试均触及生产入口；没有用手工资格字段或未接入辅助函数替代生产行为。

## 4. G0—G6 和部署身份

实际镜像为 `autonomous-exploration-benchmark:jazzy-harmonic`，镜像 ID 与历史成功
值 `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`
一致。当前宿主桌面为 `DISPLAY=:0`，Xauthority 为
`/run/user/1000/gdm/Xauthority`；宿主和容器均完成实际 X11 连接探测。容器
`glxinfo` 报告 Mesa llvmpipe、`Accelerated: no`，所以 GPU 渲染能力不宣称已验证；
本轮没有切换 headless/offscreen 或修改渲染模式。

使用原 `/opt/benchmark_ws/launch.sh bookstore`，首次 readiness 和 10 秒稳定复查
均通过：时钟、Scan、SLAM、OccupancyGrid、三类 Costmap、TF、Planner、Controller、
BT Navigator 和两个 Action server 持续有效。

部署身份：

- Explorer node library SHA-256：`8e5aa1537629043d4b2a0d51f89384299b713fc45670c62a6011afea866bf27f`；
- Explorer executable SHA-256：`571f59ab69cde7bc222b06be6f03fbd9d83cc1b9417d5ba1eb30e4a7aa0791cb`；
- online decision node SHA-256：`193acf5dd973a42930641d73160ddcb1a9ef7cb942b49bd2d53eaaee540ebac2`。

Start 前只有一个 Explorer；Planner/Controller 为 active；Explorer 嵌入 revision 与
算法 `required_source_revision` 一致。生效参数为 `12/4/3/32/0.4/0`，episode 查询
预算 450，Explorer `autostart=false` 且 fallback enabled。

计数：新增编译容器 0，图形/无仿真 preflight 容器 1，Bookstore 1，Explorer Start 1。

## 5. 真实探索和降级闭环

共收到 9 次决策请求，对应 8 个探索导航机会。7 个结果采用 WORKING 矩阵；19 次
`ComputePathToPose` 全部 SUCCESS，全部经 `B3_CURRENT` Admission 写入工作矩阵。
查询耗时均值 4.338 ms，范围 1.287—7.768 ms。

决策 3 在提交查询前检测到：

```text
HARD_INVALIDATION:DECISION_CURRENCY_CHECK:RECOVERABLE_RAW_COST_CHANGE
```

其清理确认、提交数为 0。决策 4 使用 `request_mode=BASELINE_FALLBACK`，输出资格为
true，`matrix_kind=BASELINE`、revision 0、Planner 提交 0，选择 source index 1。
对应 dispatch 3 的 UUID `f6f88ec34eb29124615d070b70750f38` 最终 status 4。
下一机会决策 5 恢复正常精化并提交 3 次查询。因此真实闭环满足：

```text
raw-only 失效 -> 可信清理 -> 零查询 BASELINE DP -> NavigateToPose 成功
-> 下一机会恢复正常精化
```

按 8 个导航机会统计：正常精化采用率 87.5%，正常流程基准采用率 0%，显式基准
降级采用率 12.5%。按 9 个请求统计决策失效率 11.11%；失效的决策 3 未计为有效
精化采用。最终 DP 中 7 次命中当前结果缓存，显式 fallback 的 BASELINE DP 实际
计算 1 次；现有审计没有独立 DP 墙钟字段，因此 `DP_WALL_TIME=NOT_MEASURED`，不以
Planner 查询耗时替代 DP 耗时。

## 6. 完整探索结果

Explorer 派发 8 个探索目标，7 个成功、1 个 abort；随后继续探索并自然记录
`No more frontiers found`，返航目标成功，记录 `Returned to start pose`。总计 9 个
NavigateToPose 提交：8 成功、1 abort、0 cancel，全部 UUID 均有终态。

- 仿真探索窗口：295.86 s；墙钟窗口：426.793 s；
- 轨迹样本：7397；里程计折线距离：63.553 m；
- 初始已知栅格：2808；最终已知栅格：71561；
- 已知栅格增加：68753，即 171.883 m²（0.05 m 分辨率）。

覆盖增加仅是本次 SLAM 栅格计数，不能作为参考区域覆盖率。

## 7. Stop、清理和证据

返航 Action 终态后，正式 Stop 返回 `accepted=true, state=idle`。记录中的所有
NavigateToPose 均已终态。Benchmark 进程组收到 SIGINT；由于算法、Explorer 和 bag
辅助 PGID 文件为空，剩余节点由专用运行容器的有界停止统一终止，容器已删除。
MCAP 缺少原位 metadata，离线 `ros2 bag reindex` 成功恢复：374.1 MiB、623.259 s、
101066 条消息；原始 MCAP 未改写。

私有证据仓库：

```text
TOT-tu/TAG_CH2_E2_RUNTIME_RECOVERY_AND_FULL_EXPLORATION_20261130
commit 35ab73e17f432b9ba7168777cd574b25f590c8b9
release runtime-evidence-20261130
```

Git 中含小型日志、完整决策/Currency trace、地图 PNG、完整轨迹 CSV 和结构化摘要；
当前 374.1 MiB MCAP 及历史 CONTINUE-1 的两个 MCAP 作为私有 Release 资产，身份见
`release_assets.json`。原始 Xauthority/cookie 未归档。

## 8. 验收映射和剩余边界

| requirement_id | actual_observation | scope | status | evidence_path |
|---|---|---|---|---|
| R1 | V2 G0—G8 与复测条件一致 | STATIC_REVIEW | PASS | `TAG_CH2_ROS_RUNTIME_GUIDE.md` |
| R2 | T1—T3 生产路径及 Debug 构建通过 | SYNTHETIC_TEST | PASS | 双仓生产提交 |
| R3 | X11、readiness、稳定复查及身份门禁通过 | REAL_ROS_VERIFIED | PASS | 私有证据 `current_attempt/attempt_01` |
| R4 fallback | raw-only 到零查询基准导航成功 | REAL_ROS_VERIFIED | PASS | `fallback_summary.json`、decision 3/4 traces |
| R4 full exploration | 无前沿、返航、Stop、Action 终态 | REAL_ROS_VERIFIED | PASS | `episode_summary.json`、Explorer/Stop 日志 |
| R5 | 小型证据 Git + 大型 MCAP Release | DELIVERY_EVIDENCE | PASS | 私有证据仓库与 Release |

`SOURCE_MAP_ASSOCIATION` 和 `COVERAGE_REFERENCE` 仍为 `NOT_VERIFIED`，本轮不授权
正式论文统计或其他对照实验。

```text
RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS
ACCEPTANCE_EVIDENCE_INTEGRITY: PASS
```

正式运行入口、Launch/YAML、生产源码及测试均已在双仓跟踪；仓库外只保留镜像、
部署 install、原始 ROS 证据和大型 MCAP，并已记录身份及获取位置。两个历史未跟踪
E1 文件未纳入本轮提交。
