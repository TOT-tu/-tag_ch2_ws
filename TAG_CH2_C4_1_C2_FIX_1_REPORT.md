# TAG_CH2-C4-1-C2-FIX-1 报告

状态：`C4_1_C2_FIX_1_IMPLEMENTATION_AND_ZERO_ACTION_GATE_PASS`

本阶段修复了受控查询 Probe 的 ROS graph 发现竞态，并修正了 C3 完整 M² 入口在异常退出时的执行摘要。未发送 `ComputePathToPose` 或 `NavigateToPose`，未创建新的真实 Batch，历史证据未修改。

## 修改与身份

- Graph 确认逻辑：`tag_ch2_graph_confirmation.hpp/.cpp`，在 `start_controlled()` 前执行；3 s steady-clock 总期限、50 ms 观察间隔、两个稳定观察且至少相隔 100 ms。
- `tag_ch2_controlled_query_probe.cpp`：读取并校验 Python 预查询资格文件中的唯一地图 Publisher（节点、命名空间、类型、QoS、GID），并核验三个服务的数量和拥有者。graph 查询异常按“尚未发现”处理，失败不会进入 Action 生命周期；原有 `consume_permit()` 即时复验、Planner ACTIVE 和 H0 检查保留。
- `tag_ch2_graph_discovery_probe.cpp`：零 Action 真实 ROS 入口，仅使用共享 graph 确认辅助，不创建 Action client、`PlannerActionExecutor` 或 goal。
- `planner_environment.py`：正式 Probe 显式接收资格文件，并校验 Probe 运行前后资格文件 SHA 不变。
- `c3_c3_full_m2_action.py`：增加 `coordinator_invoked`、`action_submission_count`、`submission_evidence_status`、`partial_execution_observed`；证据不可用时为 `UNKNOWN`/`null`，不臆报零提交。
- `run_c3_2_2_c3.sh`：绑定源码提交 `29bee75f844ad3bbd2dcb5f8b9d4be41c087519d`、新版部署目录及 Probe SHA。

新版 Jazzy Debug 构建：`autonomous-exploration-benchmark:jazzy-harmonic`，镜像 SHA `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`，ROS `jazzy`。构建证据目录：`/home/robot/TAG_CH2_C4_1_C2_FIX_1_BUILD_20261122_02`；Probe SHA-256：`da8d7d08208409b4c675503af95063bd9f68240bc347c9b24512442aa2ad0918`；graph-only Probe SHA-256：`fe6679446942e78a7b39db1a2d88791b314c9b394acec04d5d02270b1c1cb950`。`compile_commands.json` 未发现 `-DNDEBUG`。

## 测试矩阵

| 测试 | 实际命令/证据 | 结果 |
|---|---|---|
| F-T1 | `test_tag_ch2_graph_confirmation`，唯一正确来源两次稳定观察 | PASS |
| F-T2 | 同上，空/空/正确/正确观察序列 | PASS |
| F-T3 | 同上，持续无 Publisher 有界超时 | PASS |
| F-T4 | 同上，重复来源、节点/GID/服务身份不匹配 | PASS |
| F-T5 | 同上，确认后来源消失重置稳定性 | PASS |
| F-T6 | `test_tag_ch2_graph_confirmation` + `test_tag_ch2_planner_action_executor`、`test_tag_ch2_planner_query_contract`；即时门禁源码保持 | PASS |
| F-T7 | `python3 scripts/c3/tests/test_c4_1_c2_fix_1.py`，四种异常摘要场景 | PASS |
| F-T8 | `python3 scripts/c3/tests/test_c3_full_m2.py`（历史 M=2 问题/Context），T1–T6 全部 PASS；历史证据库存未改 | PASS |
| F-T9 | Jazzy Debug 构建；adapter 4 项受影响 CTest、path refinement `test_tag_ch2_decision_cycle` | PASS |
| F-T10 | `c4_1_c2_zero_action_graph.py` + 安装版 `tag_ch2_graph_discovery_probe`，ROS Domain 194 | PASS；`GRAPH_CONFIRMED`，`action_submission_count=0`，退出码 0 |
| F-T11 | `scripts/c3/run_c3_2_2_c3.sh --problem … --output …`（默认 PREPARE_ONLY） | PASS；`probe_sha256` 匹配，`h0_preflight=PASS`，提交数 0，cleanup PASS |

专项 CTest 结果：4/4（`test_tag_ch2_planner_query_contract`、`test_tag_ch2_planner_action_executor`、`test_tag_ch2_graph_confirmation`、`test_tag_ch2_c4_1_c2_fix_1`）；核心决策循环 1/1。零 Action 证据：`/home/robot/TAG_CH2_C4_1_C2_FIX_1_GRAPH_20261122_04/run/zero_action_graph_result.json`。PREPARE_ONLY 证据：`/home/robot/TAG_CH2_C4_1_C2_FIX_1_PREPARE_20261122_02/run/run_result.json`。

## 边界与结论

零 Action 真实验证的首次尝试暴露了一个发现时序边界：Jazzy 在服务节点尚未完成图发现时，`get_service_names_and_types_by_node` 可能抛出无错误码的运行时异常。该异常已在生产 Probe 和 graph-only Probe 中按“尚未发现”处理，并由后续有界观察继续；未绕过身份检查。第二次独立 Domain 运行取得 `GRAPH_CONFIRMED`，因此最终 F-T10 只采用第二次运行证据。

本阶段没有验证新版 Probe 的真实规划 Action 成功，也没有证明 9 条 M=3 查询恢复；真实 Nav2 查询能力仍属 `NOT_VERIFIED`。本阶段仅证明实现、离线回归、Jazzy 构建、被动 ROS graph 身份确认和新版 PREPARE_ONLY 零提交门禁通过。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

正式入口及项目自有依赖（C++ graph helper、Probe、零 Action 入口、Python 环境传递/摘要逻辑、测试和部署脚本）均已纳入本仓库提交。Docker 镜像、ROS/Nav2 系统包、真实地图/原始运行日志和构建产物留在仓库外，并在上文记录了镜像身份及复现路径；不存在仅位于仓库外的必要项目自有脚本。

历史原始证据 `/home/robot/TAG_CH2_C4_1_C2_REAL_M3_VERIFY_20261122.BodIVW` 保持只读，未修改。
