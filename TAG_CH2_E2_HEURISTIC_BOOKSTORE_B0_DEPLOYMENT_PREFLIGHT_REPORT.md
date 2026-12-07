# TAG_CH2-E2-HEURISTIC-BOOKSTORE-B0-DEPLOYMENT-PREFLIGHT

状态：`COMPLETE_PENDING_GPT_REVIEW`

本阶段仅执行 B0 部署预检；未启动 Bookstore/Gazebo、Explorer、Nav2 或任何真实 Action。

## 身份与环境

| 项目 | 本轮实值 |
|---|---|
| Algorithm source SHA | `b23e2bb377f5574ac4cc849f8bb7830254e36744` |
| Explorer source SHA | `cecd7b18b7c63215dabb4aa6f70f1bc81e2e29af` |
| Algorithm branch / upstream | `main` / 同 SHA |
| Explorer branch / upstream | `tag-ch2-dev` / 同 SHA |
| Docker image | `autonomous-exploration-benchmark:jazzy-harmonic` |
| Docker image ID | `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59` |
| ROS | Jazzy |
| ACTUAL_RMW | `rmw_fastrtps_cpp`，来自容器内 `rclpy` 实际查询 |
| Docker runtime/network/shm | `runc` / `bridge` / 1 GiB |
| build | Debug，`BUILD_TESTING=ON` |
| ROS domain / localhost | `239` / `0`，仅用于本次无仿真容器 |

算法仓库既有未跟踪 E1 文件和历史调试日志均保留，未纳入本任务。

## 构建与身份

使用只读挂载的两仓源码，在镜像内独立 `/home/robot/TAG_CH2_E2_HEURISTIC_BOOKSTORE_B0_20261207_BUILD` 对应容器工作区构建：

```text
colcon build --executor sequential --packages-up-to tag_ch2_ros_adapter
  -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON
  -DTAG_CH2_BUILD_SOURCE_REVISION_OVERRIDE=b23e2bb377f5574ac4cc849f8bb7830254e36744
  -DFRONTIER_EXPLORATION_SOURCE_REVISION_OVERRIDE=cecd7b18b7c63215dabb4aa6f70f1bc81e2e29af
```

结果：`frontier_exploration_ros2`、`tag_ch2_path_refinement`、`tag_ch2_ros_adapter` 均构建成功。source 当前 install overlay 后，CTest 为：核心 `16/16 PASS`、adapter `25/25 PASS`、Explorer `10/10 PASS`。首次测试失败的确定性链缺少当前 overlay，两个历史 fixture 未挂载；按现有成功配置补齐 overlay 和只读 fixture 后，同一源码/构建流程重跑通过，未修改源码。

正式产物：

- `frontier_explorer`
- `libfrontier_exploration_ros2_node.so`
- `tag_ch2_online_decision_node`

正式 `tag_ch2_online_decision_node` 编译命令嵌入 Algorithm SHA，未包含 `TAG_CH2_ONLINE_DECISION_TEST_SEAM`，且生产目标未定义 `NDEBUG`。测试目标单独包含该 seam，身份隔离检查通过。

## Heuristic 配置

`HEURISTIC_DP_ONLINE` 的 JSON 参数全部匹配合同：`tag_ch2_refinement`、query budget `0`、`max_candidates=12`、horizon `8`、DP budget `32`、`phase1_alpha=0.4`、`use_sim_time=true`。YAML 静态检查通过：`autostart=false`、control service、decision mode、heuristic strategy、candidate export、baseline fallback 和 return-to-start 均正确。

`tag_ch2_legacy_decision_path_enabled` 未在 YAML 覆盖；正式 Explorer 参数声明和默认值均为 `false`，因此记为 `PASS_BY_PRODUCTION_DEFAULT`。本轮没有启动 Explorer，故 `RUNTIME_PARAMETER_READBACK=NOT_RUN_BY_CONTRACT`；B0 Preflight 不证明 YAML 已加载到真实运行时。

## Manifest

Manifest 由 `scripts/e1/create_deployment_manifest.py` 生成，使用容器内运行路径 `/workspace/b0build/install`，包含正式 Explorer executable、Node Library 和 TAG_CH2 executable。随后由 `scripts/e1/runtime_guards.py validate-manifest` 验证，实际输出：`MANIFEST_VALID`。

Manifest、关键产物 SHA-256、源码/构建身份分别见外部证据目录：

`/home/robot/TAG_CH2_E2_HEURISTIC_BOOKSTORE_B0_20261207_EVIDENCE/`

## Capture→E2→E1 无仿真 Preflight

实际成功调用链为：

```text
capture_e2_runner.py
  -> scripts/e2/run_e2_experiment.sh --preflight
  -> scripts/e1/run_e1_online.sh --preflight
```

本轮唯一有效预检身份为 `TAG_CH2-E2-HEURISTIC-BOOKSTORE-B0-PREFLIGHT-20261207`，使用 `--algorithm-id HEURISTIC_DP_ONLINE`、`--scene bookstore`、`--lifecycle-gate-mode persistent`、`--require-runtime-fingerprint`。原始 Capture 输出记录：外层退出码 `0`、E2/E1 runner code `0`、`e1_invoked=true`、`e1_exit_code=0`、`preflight_result=PASS`、`status=PASS`。E1 Preflight 没有传入 heuristic 专用 `--params-file`，符合当前入口语义。

直接读取的结果还确认：`episode_request.status=PREFLIGHT_ONLY`、算法 ID 正确、`runtime_started=false`、`real_action_submission_count=0`。预检结束后进程计数为 Gazebo 0、Explorer 0、TAG_CH2 node 0，匹配容器为空。未发送 Explorer Start、ComputePathToPose 或 NavigateToPose Action。

## B0 验收矩阵

| ID | production_entrypoint / implementation | test command / actual assertion | observation / evidence | status |
|---|---|---|---|---|
| B0-G1 | 两仓 Git checkout | `git rev-parse`, `git status`, upstream 对照 | 两 SHA 与远端一致；既有未跟踪文件保留 | PASS |
| B0-G2 | Jazzy Debug 三包构建 | 容器内 `colcon build`, 三包 CTest | 构建成功；16/16、25/25、10/10 | PASS |
| B0-G3 | `tag_ch2_online_decision_node` CMake target | compile_commands 生产/测试目标对照 | 正式目标无测试 seam、无 NDEBUG；测试目标 seam 独立 | PASS |
| B0-G4 | E2 JSON、Heuristic YAML、Explorer 默认参数 | 结构化配置检查 | 所有合同值通过；legacy 默认 false；无 runtime readback | PASS |
| B0-G5 | `create_deployment_manifest.py` | 正式生成并检查 executable/library 角色及摘要 | 产物路径和 SHA 正确，正式 TAG_CH2 executable 正确 | PASS |
| B0-G6 | `runtime_guards.py validate-manifest` | 容器内验证命令 | 输出 `MANIFEST_VALID` | PASS |
| B0-G7 | Capture→E2→E1 preflight 链 | 唯一有效预检命令，非单独 E2/E1 | `e1_invoked=true`，E1 exit 0 | PASS |
| B0-G8 | E2/E1 输出状态 | 读取四类生产 JSON 并核对字段 | PREFLIGHT_ONLY、PASS、退出码/身份一致 | PASS |
| B0-G9 | 禁止真实运行边界 | 进程/容器计数与请求字段 | Gazebo 0、Explorer Start 0、Action 0、formal episode 0 | PASS |
| B0-G10 | 阶段证据和后续部署身份 | 文件可读性、owner、SHA、Manifest 映射 | Capture evidence export PASS；证据可核查 | PASS |

## 真实 ROS 门禁边界

按合同，真实 ROS G0—G8 中 Benchmark/Gazebo、稳定 readiness、Explorer、Start、真实 Action、探索监测和应用 Stop/清理均为 `NOT_RUN_BY_CONTRACT`。本轮只产生无仿真部署预检证据，不扩大 B1 权限。

构建日志中早期 Docker 生成的部分文件为 root-owned 但可读；Capture 新生成的运行证据已导出为 host UID/GID 1000。该权限差异已保留并记录，未覆盖原始日志。

## 交付自审

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`。正式入口、构建脚本、配置和验证器均为仓库已有 Git 内容；Docker、外部历史 fixture 和仓库外 build/install/log 作为已记录外部复现条件保留。

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`。本轮验收读取了实际生产链输出；没有手工伪造 preflight PASS、Manifest PASS、运行资格或 Action 状态。

下一阶段 B1 可复用的部署路径为：

`/home/robot/TAG_CH2_E2_HEURISTIC_BOOKSTORE_B0_20261207_BUILD/install`

但 B1 仍须按当前任务合同重新执行运行前 G0—G8，并进行真实参数回读；本报告不授权自动进入 B1。
