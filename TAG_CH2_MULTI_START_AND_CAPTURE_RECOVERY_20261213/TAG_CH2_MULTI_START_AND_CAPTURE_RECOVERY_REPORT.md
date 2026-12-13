# TAG_CH2-MULTI-START-LIBRARY-AND-FULL-CAPTURE-RUNTIME-RECOVERY-V1

## 状态

`INCOMPLETE`。本轮代码、离线测试、静态起点库、Bookstore 预启动恢复和 Corridor C1 生产采集均形成证据；但 Corridor 真实运行未产生 `RETURN_SUCCEEDED`，因此不满足完整探索验收链，不得标记 `COMPLETE`。

## 真实运行结论

- Bookstore：唯一实际 Gazebo 环境启动 1 次；稳定 readiness PASS；Explorer Start、NavigateToPose、C2、C3 均为 0，满足预启动边界。
- Corridor：唯一实际 Gazebo 环境启动 1 次，Explorer Start 1 次；公共 Explorer 使用 `original_mrtsp`，实际派发 5 个目标，5/5 进入终态；观察到 `FRONTIER_EXHAUSTED`。
- Corridor 未观察到 `RETURN_SUCCEEDED`。部署参数文件中的 `return_to_start_on_complete=false` 使 Explorer 在耗尽前沿后不发返航目标；runner 到 900 秒安全截止后执行 Stop/Cleanup。该事实保留为本轮失败项，不通过报告重写。
- Stop PASS，清理记录中 exporter、Explorer、benchmark 均退出；Stop 后无非终态导航目标。
- C1 生产事件索引记录 13 个唯一事件，成功冻结 10 个 C1，拒绝 3 个零候选事件；生产权威序列与外部观察序列一致。Exporter 的 ComputePathToPose 和 NavigateToPose 提交均为 0。
- 本轮是 `COMMON_EXPLORER` 采集，不验证 Ours 方法参与；不得把 C1 采集结果解释为方法性能证据。

## 静态多起点库

Bookstore 和 Corridor 各提出 6 个点，均读取实际 world 几何和机器人 footprint；各有 4 个静态几何 PASS。静态 PASS 不提升为 runtime、dispatch 或 full-exploration PASS。完整 JSON、CSV、几何、连通性和 PNG 见本目录。

## 测试与交付审计

离线 Python/C++ 专项测试通过；Jazzy Debug 构建和新增生产采样测试通过。完整 CTest 中保留的历史 deterministic currency 与旧 C4 fixture 失败按原因登记，未被重新解释为本任务 PASS。测试矩阵见 `TAG_CH2_MULTI_START_TEST_MATRIX.json`。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：正式新增入口、Launcher、C1 runner、生产 Exporter、采样状态机、静态库工具和专项测试均纳入本次提交；Gazebo world、Docker 镜像、ROS 构建产物和大型原始日志留在仓库外，并记录 SHA/路径。

`ACCEPTANCE_EVIDENCE_INTEGRITY: FAIL`：因为 `RETURN_SUCCEEDED` 和完整探索链未满足。其余证据按 `REAL_ROS_VERIFIED`、`SYNTHETIC_TEST` 或 `STATIC_REVIEW` 分层记录。

## 原始证据

大型原始证据根目录：`/home/robot/TAG_CH2_MULTI_START_AND_FULL_CAPTURE_RECOVERY_20261213`。交付目录只包含小型结构化摘要、事件索引、起点库和图；审查者可从 `TAG_CH2_CORRIDOR_S1_FULL_EXPLORATION_RESULT.json` 回到原始运行目录。

本轮不自动启动下一轮 Bookstore、Corridor 或论文正式实验；等待独立审查。
