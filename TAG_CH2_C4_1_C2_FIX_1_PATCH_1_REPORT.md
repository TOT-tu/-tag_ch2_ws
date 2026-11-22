# TAG_CH2-C4-1-C2-FIX-1-PATCH-1 报告

状态：`C4_1_C2_FIX_1_PATCH_1_ACCEPTANCE_READY`

本定点补丁未执行真实 `ComputePathToPose`、`NavigateToPose`，未创建新 Batch，未修改 C1/Context 或历史证据。

## 修改摘要

- `planner_environment.py` 的正式 `run_prebound_controlled_query()` 现在显式传递本次 Attempt 生成的 `pre_query_qualification.json`，并保留前后 SHA 校验。
- `tag_ch2_controlled_query_probe.cpp` 在最终 `consume_permit()` 中重新调用共享 Graph 观察和身份判定，复验 Publisher 节点、命名空间、类型、QoS、GID 及服务归属；身份变化直接返回 `STALE`，不提交 Action。
- Graph 服务状态区分 `GRAPH_SERVICE_NOT_YET_DISCOVERED` 与 `GRAPH_SERVICE_IDENTITY_MISMATCH`；服务图查询异常在无明确冲突时继续有界观察。
- `c3_c3_full_m2_action.py` 在真实 `coordinator.run()` 调用前设置 `coordinator_run_called`，异常摘要由正式主流程调用 `record_coordinator_exception()` 生成。
- 新增 `test_c4_1_c2_fix_1_patch_1.py`，通过真实 `run_prebound_controlled_query()` 及 `C3RealControlledQueryRunner.run()` 验证参数、Request SHA 和资格文件；同时覆盖正式异常摘要分支。

源码冻结提交：`bb20235ce196658018ec36a9c29ce266fdcd5d40`。

## 测试矩阵

| 测试 | 实际证据 | 结果 |
|---|---|---|
| P-T1 | `test_tag_ch2_c4_1_c2_fix_1_patch_1`：正式 Prebound 函数构造命令并检查资格文件参数 | PASS |
| P-T2 | 同测试经 `C3RealControlledQueryRunner.run()` 调用正式 Prebound；Request 字节/SHA不变，Probe调用1次 | PASS |
| P-T3 | `test_tag_ch2_graph_confirmation`：最终 gate helper 覆盖 GID切换、QoS变化、服务归属冲突；生产 `consume_permit()` 调用该 gate | PASS |
| P-T4 | 同 CTest：服务未发现、服务恢复、明确服务冲突分类；3 s/50 ms 有界策略保留 | PASS |
| P-T5 | `test_tag_ch2_c4_1_c2_fix_1_patch_1` 调用生产 `record_coordinator_exception()`，覆盖部分提交和 UNKNOWN 证据 | PASS |
| P-T6 | `test_tag_ch2_planner_action_executor`、`test_tag_ch2_planner_query_contract`、`test_tag_ch2_decision_cycle`、`test_c3_full_m2.py` | PASS |
| P-T7 | Jazzy Debug 构建及 Graph-only ROS 验证；无 Action client/executor | PASS |
| P-T8 | 更新后的 `run_c3_2_2_c3.sh` PREPARE_ONLY | PASS |

Jazzy 构建目录：`/home/robot/TAG_CH2_C4_1_C2_FIX_1_PATCH_1_BUILD_20261122_04`。

- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`
- 镜像 SHA：`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`
- ROS：`jazzy`
- Debug 编译数据库未定义 `NDEBUG`
- Adapter 受影响 CTest：5/5 PASS
- Path refinement 决策循环：1/1 PASS
- `tag_ch2_controlled_query_probe` SHA-256：`58538298dea4f745ac079fc6d666808babaf92062c54c02d757b823cb06b1ec0`
- `tag_ch2_graph_discovery_probe` SHA-256：`658dfff07f6b83b3ea2dbef99296752ed43dda032dfb02a6e3dc1f14e6a5b00b`

零 Action Graph 证据：`/home/robot/TAG_CH2_C4_1_C2_FIX_1_PATCH_1_GRAPH_20261122_03/run/zero_action_graph_result.json`，`GRAPH_CONFIRMED`、退出码 0、`action_submission_count=0`。

PREPARE_ONLY 证据：`/home/robot/TAG_CH2_C4_1_C2_FIX_1_PATCH_1_PREPARE_20261122/run/run_result.json`，Probe SHA 匹配、H0 PASS、cleanup PASS、提交数 0。

构建期间曾有一次 CTest 集成失败，原因是新增 Python CTest 未自带 `scripts/c2`/`scripts/c3` 的 `PYTHONPATH`；已将路径初始化纳入测试本身，并从同一最新源码重新 Debug 构建，最终 5/5 通过。

## 边界与交付覆盖

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

正式运行链 `run_c3_2_2_c3.sh → c3_c3_full_m2_action.py → C3RealControlledQueryRunner → run_prebound_controlled_query → 新版 Probe` 的项目自有源码、测试和部署脚本均已纳入 Git。Docker/ROS/Nav2 为外部依赖，真实地图、构建产物和原始日志留在仓库外并记录了身份及路径。旧 FIX-1 构建目录及历史证据保持不变。

真实规划 Action 能力仍为 `NOT_VERIFIED`；本阶段只证明 Prebound 参数闭环、最终 Graph 身份复验、异常摘要、Jazzy 构建、零 Action Graph 和 PREPARE_ONLY 门禁。
