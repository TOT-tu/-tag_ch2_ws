# TAG_CH2-E2-LIFECYCLE-QUERY-RELIABILITY-FIX

状态：`FIX_VERIFIED_IN_REAL_READINESS`

## 1. 修复内容

- `scripts/e1/persistent_lifecycle_probe.py`：安全处理 `ExternalShutdownException`、信号和重复 shutdown；状态分类为 `STOPPED_GRACEFULLY`、`TERMINATED_BY_SUPERVISOR`、`PROBE_FAILED`。
- `scripts/e1/run_e1_online.sh`：旁路探针由 `--enable-lifecycle-probe` 显式启用，默认关闭；新增 `--lifecycle-gate-mode cli|persistent`，默认仍为 `cli`。
- `scripts/e1/persistent_lifecycle_gate.py`：生产 Gate 使用一个长期 rclpy 节点、三个复用的 `GetState` 客户端、每轮唯一请求和同轮新鲜响应集合；不调用 `ChangeState`，不发送导航 Action。
- `scripts/e2/run_e2_experiment.sh`：显式传递 Gate 模式和诊断开关，避免 E2 指定 persistent 后 E1 仍运行 CLI。
- 新增 Python 状态机测试及受控 Jazzy ROS `GetState` 服务测试。

## 2. 安全判据

唯一通过状态仍为 Planner、Controller、BT Navigator 同一轮均返回 `ACTIVE(3)`。服务未发现、超时、异常、Inactive、Unconfigured 和旧轮响应均不能通过。初始等待保持 180 秒，最终确认保持 30 秒；Gate 通过后仍独立执行 `e1_runtime_readiness.py` 和 10 秒稳定复查。

## 3. 本次真实验证

- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`，ID `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。
- 算法运行源码 SHA：`13cae26e8ebc45e7d006f28023046ae39bdfaa66`。
- Explorer SHA：`7cbfeb61e448bb085af2dd8f31dc418bbe0f28e1`。
- Gate 模式：`persistent`；旁路诊断探针：关闭。
- 真实 Bookstore 启动：1 次；Benchmark 重启：0；Explorer Start：0；ComputePath/Navigate Action：0。
- Gate：`PASS`。共 12 轮（初始 11、最终确认 1），首次三节点新鲜 Active 时间为 `1796371761.1805003`；Benchmark 启动事件为 `1796371743.85976`，实际差值约 `17.321 s`。初始轮真实记录了服务未发现、请求超时、Inactive，未被缓存为成功。
- `environment_readiness.json`：`PASS`；`environment_readiness_stable.json`：`PASS`；clock、TF、OccupancyGrid、costmap、ComputePathToPose 和 NavigateToPose service readiness 均通过。
- `readiness_only_result.json`：`READY_NO_START`，Action 提交数 0。
- 清理：`process_cleanup_summary.txt` 记录全部项目进程终止，`start_request_state=NOT_SENT`。

真实原始证据已上传私有仓库：
`lifecycle_query_reliability_fix_20261204/`，其中 `persistent_lifecycle_probe.*` 明确标记 `NOT_PRODUCED`，因为本次 `enable_lifecycle_probe=false`。

## 4. 根因边界

本轮验证了持久 Gate 能在同一长期节点内进行新鲜、同轮、可追溯的生命周期确认，并复现历史早期服务未发现/Inactive 后最终 Active 的过程。它支持短生命周期 CLI 的发现/请求窗口不稳定这一机制，但不能把 DDS、服务线程调度或资源竞争中的任一项写成唯一根因。`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`、`COVERAGE_REFERENCE=NOT_VERIFIED`、`DATASET_ADMISSION=NOT_GRANTED`、`FORMAL_THESIS_STATISTICS=NOT_AUTHORIZED`。

## 5. 交付自审

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`。正式入口、Gate、探针、E1/E2 脚本和测试均已纳入算法仓库；镜像、ROS/Nav2 系统库和真实原始证据目录作为外部依赖记录并上传证据仓库。

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`。所有声明均对应当前源码、实际入口、实际测试断言和本轮证据；没有以诊断探针结果替代生产 Gate，也没有改变 Readiness 或 Action 门禁。

建议：下一阶段如需比较重复性，应另行授权新的运行次数；本轮不自动重试、不进入 Pilot 或正式科研 Episode。
