# TAG_CH2-E2 Raw Costmap Observer P0 Fix and D8 Spatial Cause Analysis

状态：`INCOMPLETE（外部回归 fixture gap；D8 决策相关性未验证）`

本报告对应任务 `TAG_CH2-E2-RAW-COSTMAP-OBSERVER-P0-FIX-AND-D8-SPATIAL-CAUSE-ANALYSIS`。本轮完成了生产观察器 P0 修复、Debug 构建、确定性 ROS/A-B 证据、并发压力测试、历史 D8 原始 costmap 空间分析和交付文件整理。按照任务合同，本轮没有启动新的 Bookstore、Gazebo、Explorer、NavigateToPose、ComputePathToPose 或正式科研 episode；真实运行计数均为 0。

## 1. 固定身份与范围

| 项目 | 身份 |
|---|---|
| Algorithm repository | `/home/robot/tag_ch2_ws` |
| Algorithm branch / 修复提交 | `main` / `c696f7deb39ff4b6eb10b5beb60e68c120a6a7be` |
| Explorer repository | `/home/robot/frontier_exploration_ros2` |
| Explorer SHA | `ec26b870c93dc75aa5c8e33da1f51a1a8bfa81e5` |
| build image | `autonomous-exploration-benchmark:jazzy-harmonic` (`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`) |
| build mode | `Debug`, `NDEBUG` 未定义 |
| historical D8 Pilot | `E2-OURS-SPATIAL-PILOT-20261208-01`, actual Pilot SHA `8e87eee31f2216167ba43609c637153f64c65b3f` |

P0 修复没有改变 Currency 安全语义、版本规则、Fresh Input Re-entry、刷新/重冻结限制、风险/敏感性公式、两阶段策略、Working Matrix、DP、Planner Admission、fallback、抢占或 Nav2 参数。

## 2. P0 修复结论

1. Decision 线程只计算 O(1) metadata/size estimate 并入队；序列化、SHA-256、文件 I/O 和原子 rename 均在 worker 中执行。
2. 事件序号在 observer 锁内分配；文件名包含 run/session 摘要、decision、batch、freeze 和 observation event identity。目标文件已存在时拒绝覆盖并记录 `filename_conflicts`。
3. Episode 预算由共享 `RawCostmapPairObserverEpisodeBudget` 管理，生产节点复用同一 observer/budget；observer 重建不会重置 2 MiB 预算。
4. Pair 使用同一次 Currency observation 携带的 immutable frozen/current `CostRecord`，不再在记录诊断事件时二次调用 `maps->observe()`。
5. Pair/event 采用临时文件、flush、长度校验和 rename；失败不会写出 `COMPLETE` pair。
6. stats、队列长度、保留字节和 event sequence 均受锁保护；事件序号在 enqueue 时确定。

详细审计见 [`TAG_CH2_RAW_COSTMAP_OBSERVER_CONCURRENCY_AUDIT.md`](TAG_CH2_RAW_COSTMAP_OBSERVER_CONCURRENCY_AUDIT.md)。

## 3. 验收矩阵

| 条件 | 状态 | 证据 |
|---|---|---|
| A1 唯一文件身份、冲突拒绝 | PASS | observer 专项测试、multi-decision CSV |
| A2 Decision 线程无 full serialization/hash/I/O | PASS | 实现审计、性能压力测试 |
| A3 stats/sequence 并发安全 | PASS_WITH_LIMITATION | 4 线程 × 4 事件通过；TSan `NOT_RUN` |
| A4 Episode 预算跨 observer 持久 | PASS | 两个 observer 共用预算，第三次 enqueue 被拒绝 |
| A5 同一 Currency immutable pair | PASS | online admission / real oracle 测试与实现审计 |
| A6 临时文件、长度、失败不 COMPLETE | PASS_WITH_LIMITATION | 实现路径和正常写入覆盖；独立故障注入未配置 |
| A7 payload/event metadata 与 identity | PASS | JSON 解析、AB 证据 |
| A8 bounded performance | PASS_WITH_LIMITATION | enqueue median 1 us，P95 11 us，max 21 us；独立序列化/I/O 分项未单独仪器化 |
| B1 Debug build/manifest | PASS | 容器构建与 CMake cache 检查 |
| B2 算法 ROS adapter 回归 | PASS_WITH_EXTERNAL_FIXTURE_GAP | `25/27` 通过；2 个既有 C4 fixture 测试因外部 `real_bookstore_resume_02` 目录缺失失败 |
| B3 path refinement 回归 | PASS | `16/16` |
| B4 Explorer 回归 | PASS | `11/11` |
| C1 enabled/disabled A-B 语义等价 | PASS | `TAG_CH2_RAW_COSTMAP_OBSERVER_AB_RESULT.json` |
| C2 enabled 产生 pair、disabled 不产生 | PASS | enabled 1 pair/2044 B；disabled 0 |
| C3 不修改真实算法行为 | PASS | decision/currency/planner/admission/matrix/DP/cleanup normalized semantics 相等 |
| D1 历史 D8 payload 身份 | PASS | payload/event SHA、geometry、38→39 |
| D2 空间变化统计/可视化 | PASS | 98 cells，CSV、三张真实 payload 图 |
| D3 D8 与决策路径/corridor 关联 | NOT_VERIFIED | 历史 evidence 没有同身份 path/corridor，禁止用 D1/D2 替代 |

TSan 未运行，原因是当前已验证 Jazzy workspace 没有预配置 TSan 构建；并发压力测试实际运行，但不宣称 TSan 级别证明。

## 4. 历史 D8 空间结论

分析对象严格是历史真实 `D8 / Batch 11 / Freeze 8`，cost version `38→39`，map epoch `0→0`，geometry `map / 312×298 / 0.05 m`。payload 为 186166 bytes，SHA-256 为 `62a4d3f996f0d512ac237159cbb32458b96b7e881ffc26e349588363fdbe11ac`；event JSON SHA-256 为 `1b0cbe1e6b91b0f799a5c6ed473abb75d080704d33977e91a5238bcca02eeef2`。

共有 `98/92976 = 0.00105403545` 个 cell 改变，cell bbox 为 `x=93..172,y=106..139`，world bbox 约为 `x=-1.691889..2.258111 m,y=3.987157..5.637157 m`，delta 范围 `-56..+56`。其中 4 个变化为 `255→253`，保留为 unknown-involved，不按普通代价解释。

结论是 `SPATIAL_CHANGE_CONFIRMED`，但 `DECISION_RELEVANCE_NOT_VERIFIED`：没有同身份的 planner path/candidate corridor，不能据此断言 Currency 过严，也不能断言该空间变化实际改变了 D8 的查询或选点。

## 5. Heuristic/Ours 机制比较

历史 Heuristic 证据：13 decisions、9 goals、0 additional planner queries、2 eligible refresh、自然 frontier exhausted 并成功 return。历史 Ours Pilot：8 decisions、2 goals、6 invalidations、6 refresh，最终为 `EXPLORATION_RECOVERY_EXHAUSTED:INPUT_REFRESH_COUNT_LIMIT`，不是自然完成。两者共享 Snapshot/Currency/admission/fallback/cleanup 主流程；主要差异是查询预算/selection strategy。Heuristic 的零查询 DP 不能被重新解释成 Ours 的 baseline fallback 或两阶段方法证据。由于环境轨迹、入口时序和 Explorer 行为不同，该比较是机制/现象审计，不是性能优越性证明。

## 6. 运行与交付边界

- 本轮真实 Bookstore/Gazebo/Explorer/Action/Formal Episode：`0`。
- 本轮只执行了容器内构建、CTest、Fake ROS 确定性 A/B 和历史 evidence 只读分析。
- 最终容器 CTest 的两个失败项为既有 `test_tag_ch2_c4_3_c2_a_first_slot_gate_patch*`，共同原因是外部 fixture `/home/robot/TAG_CH2_C1_FIXED_PROBLEM_VERIFY_20261115/real_bookstore_resume_02` 不存在；未修改测试口径，相关项保留为外部 fixture gap。
- 历史 Pilot 的完整 raw evidence 保留在仓库外；本仓库只提交小型报告、索引、CSV/JSON 和实现/测试修复。
- 下一次 Ours 真实诊断仍为 `NOT_READY_FOR_AUTOMATIC_START`，必须由新合同授权，不得自动续跑。

## 7. 交付文件

- 观察器并发审计、multi-decision CSV、A/B JSON、性能 CSV。
- D8 空间分析、98-cell CSV、空间 evidence JSON。
- Heuristic/Ours 对比 CSV 与机制审计。
- 下一轮 readiness 门禁。
- 本报告及对应 RESULT JSON。

## 8. 交付自审门禁

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`。本轮生产代码、专项测试和小型报告/CSV/JSON 均已纳入当前 Algorithm 仓库提交；容器镜像、ROS/Jazzy/Nav2 系统依赖和历史真实 raw payload 按外部身份记录保留，不是项目自有 Git 运行文件。未提交的 5 个既有用户文件与本轮无关，保持原样。

`ACCEPTANCE_EVIDENCE_INTEGRITY: FAIL`。原因不是观察器专项断言失败，而是最终 Algorithm ROS adapter CTest 中两个既有 C4 fixture 测试未通过：测试期望的 `problem_manifest.json` 位于 fixture 根目录，但当前外部目录只存在其 problem 子目录；本轮没有篡改 fixture 或测试口径。另有 TSan 未运行、D8 decision relevance 未验证，因此不能宣称全任务正式 COMPLETE。源码修复和确定性/并发证据已提交，待补齐外部 fixture 后再做独立验收。
