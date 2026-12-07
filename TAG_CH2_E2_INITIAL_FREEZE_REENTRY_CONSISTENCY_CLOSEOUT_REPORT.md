# TAG_CH2-E2-INITIAL-FREEZE-REENTRY-CONSISTENCY-CLOSEOUT

日期：2026-12-08（Asia/Shanghai）
状态：`COMPLETE（正式交付）`

## 结论

本轮完成初始冻结输入刷新资格统一、恢复状态传递和结构化 Currency 诊断，并用确定性 ROS 链验证了：首次正式 Request 的初始 Currency 检查之后，在 `RealRosDecisionOracle::acquire_initial_freeze()` 之前注入兼容 Rolling Geometry 变化，旧冻结被作废，Algorithm 发布 `STATUS_RESTART_REQUIRED`，Explorer 通过 typed refresh 分支创建新 Batch/Decision，新的零查询 Heuristic 决策最终派发 Fake `NavigateToPose`。

未启动 Bookstore/Gazebo，未发送真实 Explorer Start，未提交真实 `NavigateToPose` 或 `ComputePathToPose`；未修改 DP、Ours 查询、统一代价、风险/敏感性、全图 Currency 版本机制、Preemption/Escape/Blocked Goal、SLAM/Nav2/Benchmark，也未实施局部 Currency。

## 源码与交付身份

| 项目 | 身份 |
|---|---|
| Algorithm 基准 | `df369430bd06cd4c77c5cff63c70e3b2f70f0960` |
| Explorer 基准/本轮使用 | `c06497eeaf681c5df32f2964df2465e3d3dcfb79` |
| Algorithm 分支 | `main` |
| Explorer 分支 | `tag-ch2-dev` |
| ROS 镜像 | `autonomous-exploration-benchmark:jazzy-harmonic`, `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59` |
| Skill | `/home/robot/.agents/skills/tag-ch2-delivery/SKILL.md` |
| Skill SHA256 | `1f5869bfe21f08498673e081fb62416ffa93b826e05d0a3b28a773772c2007f` |

## 实现摘要

1. 在 ROS Currency Bridge 增加唯一的 `fresh_input_reentry_eligible()`：要求 `STALE`、存在 occupancy/raw-cost/geometry 变化，拒绝 fence/epoch/candidate/endpoints/参数/planner/source 缺失，并对 Geometry 使用现有 frame/resolution/yaw 兼容判断。
2. `OnlineDecisionNode::process_request()` 和 `RealRosDecisionOracle::acquire_initial_freeze()` 均调用该共享资格；Baseline Fallback 仍使用原有 `baseline_currency_eligible()`，没有被放宽。
3. 增加 `RECOVERABLE_FORMAL_MAP_CHANGE`。初始冻结遇到该类型或既有 `RECOVERABLE_RAW_COST_CHANGE` 时，`run_decision_cycle()` 返回 `RESTART_REQUIRED`、`INITIAL_FREEZE_ACQUIRE`、`HARD_INVALIDATION`、空选择和 `submitted_q=0`；其它失败仍不升级为 restart。
4. `RealRosCurrencyDiagnostic` 增加 `fresh_input_reentry_eligible`、`recovery_classification`、`initial_freeze_failure_kind`，并通过既有 JSON 序列化输出。
5. 最终 ROS audit 从实际待发布 message 写入 `recoverable_raw_cost_change`；未从 reason 重新推导最终消息状态。
6. 增加仅测试目标启用的 `before_initial_freeze` 条件变量 seam。确定性链实际在初始冻结窗口注入兼容 Rolling Geometry 变化，生产构建不启用该宏。

## 验收矩阵

| ID | 生产入口/实现 | 实际断言与证据 | 状态 |
|---|---|---|---|
| P0-A | `fresh_input_reentry_eligible()`；`process_request()`；`acquire_initial_freeze()` | occupancy、兼容 Rolling Geometry、联合 map/cost 通过；frame/fence 反例拒绝；Oracle O3-O5 通过 | PASS |
| P0-B | `run_decision_cycle()`；`finalize_completed_request()`；Explorer typed result | 初始失败为 `RESTART_REQUIRED`、`INITIAL_FREEZE_ACQUIRE`、0 query；新 request/batch/decision 与 Fake NavigateToPose dispatch | PASS |
| P0-C/O1-O2 | Oracle baseline/CURRENT 与 raw-cost 保持 | `T2_baseline_initial_qualification`、`T1_raw_cost_currency_diagnostic`、Oracle 既有 CURRENT 测试 | PASS |
| O3-O5 | RealRos Oracle 初始冻结 | 返回空 freeze、正确 failure kind、诊断 eligible/classification；无 Planner send | PASS |
| O6-O8 | Bridge formal qualification | Geometry identity 反例及既有 Geometry contract；不兼容 frame 拒绝 | PASS（Bridge scope） |
| O9-O12 | Bridge/Oracle negative currency | fence/INDETERMINATE/source-missing/identity mismatch 既有断言；不升级为 refresh | PASS（现有负例 + Bridge scope） |
| O13 | `baseline_currency_eligible()` | raw-cost baseline 仍可用，occupancy baseline 仍拒绝 | PASS |
| D1-D2 | `run_decision_cycle()` | recoverable 初始失败为 restart；nonrecoverable 非 restart | PASS |
| D3-D4 | existing decision cycle/baseline tests | Heuristic/DP 与 baseline 资格未改动 | PASS |
| ROS initial-window chain | deterministic production path | 条件变量锁定首次 Currency 后的 `acquire_initial_freeze()`，结果发布、Explorer refresh、新身份、新 freeze、zero-query、Fake action 全部通过 | PASS |
| T8/T9 | Explorer `test_control_service_and_idle` existing production tests | duplicate/late result identity safety and no duplicate dispatch coverage | PASS |
| P1 audit | `OnlineDecisionNode::write_audit()` | audit 读取并断言实际 `recoverable_raw_cost_change=true` | PASS |
| no local Currency | scope boundary | 未修改全图版本机制，未增加局部判定 | PASS |

## 实际测试

使用 Jazzy Debug 容器、只读挂载两个源码仓库、独立 `/tmp` 构建工作区执行：

```text
colcon build --executor sequential --packages-up-to tag_ch2_ros_adapter \
  -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
  -DFRONTIER_EXPLORATION_SOURCE_REVISION_OVERRIDE=c06497eeaf681c5df32f2964df2465e3d3dcfb79 \
  -DTAG_CH2_EXPECTED_EXPLORER_SOURCE_REVISION=c06497eeaf681c5df32f2964df2465e3d3dcfb79
ctest --test-dir build/tag_ch2_ros_adapter \
  -R 'test_tag_ch2_(deterministic_ros_chain|real_decision_oracle|decision_ros_bridge)' --output-on-failure
ctest --test-dir build/tag_ch2_path_refinement -R test_tag_ch2_decision_cycle --output-on-failure
ctest --test-dir build/frontier_exploration_ros2 -R test_control_service_and_idle --output-on-failure
```

结果：适配器目标 `3/3 PASS`，决策循环 `1/1 PASS`，Explorer 目标 `1/1 PASS`；完整前一轮目标回归为适配器 `5/5 PASS`。`compile_commands.json` 检查未发现 `-DNDEBUG`；容器内 `rg` 不可用，但该检查命令以“未发现匹配”路径完成，不能把它描述为独立工具版本证明。构建警告为既有聚合初始化/悬垂引用警告，未造成测试失败。

证据类型：`SYNTHETIC_TEST`、`STRUCTURED_TEST_RESULT`。Fake ROS transport、Fake NavigateToPose 和确定性 topic/service 是合成证据，不是 `REAL_ROS_VERIFIED`。

## Git 依赖覆盖与边界

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`。本轮生产源码、测试和报告均位于 Algorithm 仓库；Explorer 使用已冻结且已核对的基准 SHA，本轮未修改 Explorer。ROS/Jazzy、Nav2 消息、Docker 镜像属于已记录外部依赖。既有用户未跟踪文件（E1 报告/结果及 Currency evidence 调试日志）未纳入本轮范围、未删除、未覆盖。

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`。本轮声明均对应当前源码、当前容器构建和实际断言；合成链未被描述为真实 Bookstore 运行。

## 后续资格

本轮代码和离线/确定性 ROS 证据已完成，但这不授予真实 Bookstore 运行权限。下一阶段如需真实运行，仍须重新执行 `TAG_CH2_ROS_RUNTIME_GUIDE.md` 的适用 G0-G8 门禁、身份/权限/原始证据检查，并按新任务合同确认 Start、Action 与重试额度。
