# TAG_CH2-E2-HEURISTIC-OURS-BOOKSTORE-VERIFY

状态：`INCOMPLETE`

## 1. 配置与部署修复

E2 现在按算法 ID 选择显式配置：

- `HEURISTIC_DP_ONLINE` → `tag_ch2_online_explorer_heuristic.yaml` → `heuristic_dp`
- `TWO_STAGE_OURS_ONLINE` → `tag_ch2_online_explorer_ours.yaml` → `two_stage_ours`

两份 YAML 除策略字段外完全一致。E2 配置实际解析结果为：Heuristic
`query_budget=0`，Ours `query_budget=3`，两者 `max_candidates=12`、
`planning_horizon=8`、`dp_budget=32`。Explorer 源码中的正式绑定路径为
`frontier_explorer_node.cpp` 的 `HeuristicDpPolicy` /
`RiskSensitiveRefinementPolicy` 构造分支。

本轮最终算法提交为 `082641a12d9899bc9f602be6657a161d1ecde4f0`；重新构建的
TAG_CH2 节点嵌入该 SHA，Explorer 节点库嵌入
`b22ad1a905b647eac65c2733e8b9d71b92f84c39`。运行容器内重新生成的 Manifest
通过 `runtime_guards.py validate-manifest`。

## 2. 离线与部署验证

- 配置结构及非策略字段一致性：`PASS`。
- Explorer Debug CTest：10/10 `PASS`。
- Path Refinement Debug CTest：16/16 `PASS`。
- ROS Adapter Debug CTest：24/24 `PASS`。
- `NDEBUG`：未定义。
- Heuristic 无仿真 Preflight：`PASS`，`query_budget=0`，Action 提交数为 0。
- Ours 无仿真 Preflight：`PASS`，`query_budget=3`，Action 提交数为 0。

首次 ROS Adapter CTest 的 3 个失败是隔离工作区缺少历史静态测试输入；补齐
同一仓库已跟踪输入后重新执行，最终 24/24 通过。未修改测试逻辑。

## 3. Heuristic 真实运行

唯一授权的 Heuristic Bookstore 尝试：

证据目录：
`/home/robot/TAG_CH2_E2_HEURISTIC_OURS_BOOKSTORE_VERIFY_20261207/heuristic_run_r2_capture/`

`episode_request.json` 已确认真实配置为 `query_budget=0`。Benchmark 启动后，
`create` 和 `ekf_node` 进程异常退出；Nav2 持续报告缺失 `odom` TF，三个 lifecycle
服务在 180 秒稳定门禁内均不可用。因未达到 readiness：

- Explorer Start：0
- NavigateToPose：0
- ComputePathToPose：0
- Heuristic Decision：0（未进入策略调用链）
- 探索完成：`NOT_RUN`
- Ours：`NOT_RUN`（共享环境启动阻断，按合同不启动）

Runner 退出码为 1，未触发仿真重试。应用层 Explorer 未启动；Benchmark 和控制
会话完成清理，清理摘要中未启动角色标记为 `CLEANUP_IDENTITY_MISSING`，不是成功
探索证据。

关键原始证据及 SHA-256：

| 文件 | SHA-256 |
|---|---|
| `episode/benchmark.log` | `b6fabbcf2889e138d81c822401c9e342b5935eb38da84b97e8cdd63b9eed5bd4` |
| `episode/persistent_lifecycle_gate_summary.json` | `72352f07da4e0dbff417a669c093335a9b68a5788aa6dd20492beabc65a12f64` |
| `episode/process_cleanup_summary.txt` | `e16b7778a2bccb065aa894ad3c2a6e677f644cdfb03788110e60292923e39c35` |
| `outer_capture/runner_exit_status.json` | `25505fa17b994c8d79400da6a9fa30b13cd1b7db43c7973cbdbbe577dc00c6c1` |

## 4. 验收矩阵

| 项目 | 状态 | 证据 |
|---|---|---|
| Heuristic 显式策略绑定 | PASS | `scripts/e2/config/tag_ch2_online_explorer_heuristic.yaml`, offline config check |
| Ours 显式策略绑定 | PASS | `scripts/e2/config/tag_ch2_online_explorer_ours.yaml`, offline config check |
| Debug 构建/嵌入身份 | PASS | build container logs, runtime Manifest |
| 三包 CTest | PASS | Explorer 10/10, Path 16/16, Adapter 24/24 |
| Heuristic 无仿真 Preflight | PASS | `preflight_heuristic_r4/` |
| Ours 无仿真 Preflight | PASS | `preflight_ours_r4/` |
| Heuristic Bookstore 完整探索 | FAIL | readiness blocked before Start |
| Ours Bookstore 完整探索 | NOT_RUN | blocked by shared Bookstore startup |

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`（正式入口、配置和脚本均已入 Git；
Docker/ROS/Gazebo/Nav2 为已记录外部依赖）。

`ACCEPTANCE_EVIDENCE_INTEGRITY: FAIL`：Heuristic 未完成真实探索，Ours 未运行，
不能标记任务完成或进入 Corridor/正式论文实验。

真实运行次数：Bookstore 1 次（Heuristic）；Explorer Start 0；NavigateToPose 0；
ComputePathToPose 0；Ours 0；Original 0。本轮不再自动重试。
