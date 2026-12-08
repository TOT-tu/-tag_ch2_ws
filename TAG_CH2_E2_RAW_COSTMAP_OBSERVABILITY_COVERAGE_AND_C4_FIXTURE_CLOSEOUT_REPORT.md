# TAG_CH2-E2 Raw Costmap Observability Coverage and C4 Fixture Closeout

状态：`COMPLETE_PENDING_GPT_REVIEW`

## 1. 固定身份

| 项目 | 值 |
|---|---|
| Algorithm source/build SHA | `83817323dda548acc4a1866dd5aae6ac1eb7a1b4` |
| Algorithm branch | `main` |
| Explorer source/embedded SHA | `ec26b870c93dc75aa5c8e33da1f51a1a8bfa81e5` |
| Build image | `autonomous-exploration-benchmark:jazzy-harmonic`, `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59` |
| Build | Jazzy Debug; `NDEBUG` not defined |
| ROS domain | `NOT_SET` in isolated CTest container |

## 2. 完成内容

### A：Oracle 前初始 Currency 观测

`OnlineDecisionNode` 在初始 Currency 检查点前初始化并复用 Episode Observer/Budget；使用当前检查返回的 `FullCurrencyObservation` 及其 immutable frozen/current CostRecord，不重复读取地图、不重算 Currency。初始失败事件包含 stage、attempt sequence、terminal/retry classification、版本和配对状态；准备期重复检查按冻结身份/版本/阶段去重。A-T11 通过：Oracle 尚未创建时，真实生产 OnlineDecisionNode 路径仍保存 `INITIAL_CURRENCY_PREPARATION_RETRY` 完整 pair/event。

### B：Event 写入失败与无覆盖

Pair/Event 使用临时文件、flush、长度检查和 `create_hard_link` 排他提交；目标冲突不覆盖。Event open/write/flush/close 四种确定性故障注入均实际计数，Pair 成功而 Event 失败时不产生完整 Event，不改变 Decision。`pair_write_failure`、`event_write_failure`、`filename_conflicts` 均进入统计/trace。

### C：历史 C4 Fixture

历史 fixture 来源和 Manifest 只读核验通过。正确只读 Docker 挂载后，两个先前失败的 C4 测试 `2/2 PASS`；没有修改 fixture、测试断言或历史数据。

## 3. 实际测试矩阵

| 测试 | 结果 | 类型 |
|---|---:|---|
| ROS adapter CTest | `27/27 PASS` | Debug Jazzy synthetic/contract regression |
| Path refinement CTest | `16/16 PASS` | Debug regression |
| Explorer CTest | `11/11 PASS` | Frozen Explorer source regression |
| Raw observer contract | PASS | concurrency, budget, collision, fault injection |
| Initial Currency production chain | PASS | deterministic ROS/Fake Action |
| Observer enabled/disabled A/B | PASS | same input, business semantics equal |
| C4 fixture pair | `2/2 PASS` | read-only historical fixture |

完整命令为：

```text
colcon build --build-base build --install-base install --packages-up-to tag_ch2_ros_adapter frontier_exploration_ros2 tag_ch2_path_refinement --cmake-args -DCMAKE_BUILD_TYPE=Debug -DTAG_CH2_BUILD_SOURCE_REVISION_OVERRIDE=83817323dda548acc4a1866dd5aae6ac1eb7a1b4 -DFRONTIER_EXPLORATION_SOURCE_REVISION_OVERRIDE=ec26b870c93dc75aa5c8e33da1f51a1a8bfa81e5
ctest --test-dir build/tag_ch2_ros_adapter --output-on-failure
ctest --test-dir build/tag_ch2_path_refinement --output-on-failure
ctest --test-dir build/frontier_exploration_ros2 --output-on-failure
```

## 4. A/B 与运行边界

最终同输入 A/B：Decision 业务字段 normalized equal；enabled 产生 1 个初始 Currency 完整 pair/event，disabled 产生 0 个 pair。允许差异仅为诊断文件、计数和时间。

本轮真实运行计数全部为 0：Bookstore Start、Gazebo Start、Production Explorer Start、ComputePathToPose、NavigateToPose、Formal Episode。Fake Action 只属于确定性测试，不能作为真实 ROS 证据。

## 5. 研究边界与 readiness

Currency 数学、资格、版本规则、Fresh Input、预算、DP、Risk、Sensitivity、Phase 1/2、Planner Admission、Working Matrix、Fallback、Preemption、Nav2 和 SLAM 均未修改。下一阶段 readiness 为：`OFFLINE_GATES_PASS`、`REAL_BOOKSTORE_NOT_YET_VERIFIED`、`CURRENCY_DESIGN_UNCHANGED`、`NEW_REAL_START_NOT_AUTHORIZED`。

## 6. 交付自审

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：本轮源码、测试、报告和小型证据均纳入 Algorithm Git；Docker/ROS/历史 raw fixture 作为明确外部依赖记录。历史用户 5 个未跟踪文件保持不变。

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`：每个已声明 PASS 均对应当前 `8381732…` 源码/Debug 构建和实际断言；合成证据未冒充真实 Bookstore；未完成的真实运行仍明确为 NOT_RUN/NOT_VERIFIED。

详细逐 Gate 记录见 [`TAG_CH2_INITIAL_CURRENCY_OBSERVABILITY_TEST_MATRIX.csv`](TAG_CH2_INITIAL_CURRENCY_OBSERVABILITY_TEST_MATRIX.csv) 及结果 JSON。本轮完成后停止，等待 GPT 独立审查，不自动启动下一轮。
