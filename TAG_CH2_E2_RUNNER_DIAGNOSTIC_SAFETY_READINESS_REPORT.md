# TAG_CH2-E2-RUNNER-DIAGNOSTIC-SAFETY-AND-READINESS-VERIFY

状态：`PARTIAL_READY_WITH_EVIDENCE`

## 1. 修复与离线验收

`run_e1_online.sh` 的诊断函数现在使用安全的 `${BENCHMARK_PID:-}`/`${BENCHMARK_PGID:-}`读取，并在 cleanup 入口先保存原退出码、关闭 `errexit` 影响，再执行非关键记录。新增 PID 与已登记 PGID 分别存活字段及墙钟时间。`run_e2_experiment.sh` 在 timeout 外层记录实际 Runner 状态；`capture_e2_runner.py` 独立保存 stdout、stderr、退出码、超时状态、Run ID 和文件摘要。

| 项目 | 结果 | 证据 |
|---|---|---|
| C1 未定义 PID/启动前失败 | PASS | `scripts/e1/test_runner_exit_diagnostics.py`，生产 cleanup 片段，`set -euo pipefail` |
| C2 lifecycle 失败 | PASS | inactive/空/timeout 三种生产最终断言输入 |
| C3 Benchmark PID/PGID 提前退出 | PASS | 生产提前退出分支及 `BENCHMARK_EXIT_BEFORE_READINESS` |
| C4 Readiness/失败退出码与 cleanup | PASS | 生产 cleanup 退出码保持测试 |
| C5 stdout/stderr/0/37/timeout | PASS | `scripts/e2/test_capture_e2_runner.py` |
| C6 完整 cleanup 路径 | PASS | production cleanup extraction，未替换为打印桩 |
| C7 私有证据仓库链路 | PASS | probe 提交 `f1bf462a53f941430e91139433111e9cc6ff2541`，远程 SHA 一致，read-back SHA `c1db254bea46ce3d4bedac1e73e70b5c2bdfcc84cbb75baa2010c897529482be` |
| C8 安全边界 | PASS | 全部离线测试无 ROS/Gazebo/Action；真实运行计数单独记录 |

命令：`bash -n scripts/e1/run_e1_online.sh scripts/e2/run_e2_experiment.sh`；`python3 scripts/e1/test_runner_exit_diagnostics.py -v`（6/6）；`python3 scripts/e2/test_capture_e2_runner.py -v`（3/3）。

## 2. 唯一真实 Readiness

运行 ID：`E2-RUNNER-DIAGNOSTIC-SAFETY-READINESS-20261203`。证据目录：

`/home/robot/TAG_CH2_E2_RUNNER_DIAGNOSTIC_SAFETY_READINESS_20261203_RUN4/run04`

使用镜像 `autonomous-exploration-benchmark:jazzy-harmonic`，ID `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`，bridge、1 GiB shm、ROS_DOMAIN_ID=221、ROS_LOCALHOST_ONLY=0、DISPLAY=:0、只读 Xauthority、QT_X11_NO_MITSHM=1。算法源码 SHA 为 `bc69a6606ce753749fdc69ae995f892d5a01dd04`，Explorer SHA 为 `7cbfeb61e448bb085af2dd8f31dc418bbe0f28e1`。

`environment_readiness.json` 和 `environment_readiness_stable.json` 均为 `PASS`。两次均确认 `/clock` 推进、OccupancyGrid、global/local costmap、map/odom/base TF、SLAM、Planner、Controller、BT Navigator、ComputePathToPose 和 NavigateToPose 服务可用；两次提交计数均为零。

Original Explorer 运行日志实际记录：`autostart=false`、`solver='dp'`、`dp_candidate_limit=12`、`dp_planning_horizon=4`，Control 服务数量为 1。`readiness_only_result.json` 明确 `explorer_start_sent=false`、`action_submission_count=0`。本次没有 Tag CH2 在线节点。

外层采集：`runner_exit_status.json` 记录 `e2_exit_code=0`、`outer_exit_code=0`、`timeout_triggered=false`；E2 生成的 `runner_invocation_status.json` 在本次运行版本中尚未存在，因此结果 JSON 将 Runner 退出码标记为通过外层 E2 状态传递确认。后续版本已补齐该文件。

## 3. 关键证据 SHA-256

| 文件 | SHA-256 |
|---|---|
| benchmark.log | `08a51d10bbbd1f2bff6d3233a02e161ddc2f36018ca77b6bb267a50d4dceccf4` |
| environment_readiness.json | `55897596210deebdbd1668e5be9ec0512319ab579831e509552494757c2f52dd` |
| environment_readiness_stable.json | `acdde5547352d78118d6700496d18468ed78135ba450e9947ee0c96b5bdcc245` |
| runner_stdout.log | `e90e665831d2ae7417bf6de42a3eb5446f0848029ed69dcdd75c0ab9625b0b50` |
| runner_stderr.log | `03508f79109168cb47e93e8a4d9c0180338da28c06e88090860812831f3f8fb0` |
| runner_exit_status.json | `3af4ff634d789b1020f5e1ce8a1b836985a6037f5e975c8faf6e84c2563d0212` |
| runner_exit_diagnostics.jsonl | `60a6ddd86b2d01558eb986bdb05196a5ad6dc7c1076c8c3b945e9b041684d22b` |
| process_cleanup_summary.txt | `f28560fbc1fa1ced7f7f677cfb92c6d5175126778743d1b18c19092543a7c1a1` |

原始大型日志和运行目录仍在本地证据路径，尚未上传到私有证据仓库；因此状态为 `PARTIAL_READY_WITH_EVIDENCE`，不是 `READY_FOR_BOOKSTORE_PILOT`。证据仓库已完成写入、推送和远程 read-back probe，但本轮完整运行证据还需按授权上传后才能达到 GPT 独立可审查条件。

## 4. 边界

`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`；`COVERAGE_REFERENCE=NOT_VERIFIED`；`DATASET_ADMISSION=NOT_GRANTED`；`FORMAL_THESIS_STATISTICS=NOT_AUTHORIZED`。不得由 readiness 结果推导科研数据资格，也不自动进入三模式 Pilot。

## 5. 2026-12-04 离线收尾勘误与证据状态补充

此前“原始大型日志和运行目录尚未上传到私有证据仓库”的表述是历史报告生成时的暂态记录，不能继续作为当前证据状态。经离线核对，运行证据已上传至私有证据仓库
`TOT-tu/TAG_CH2_E2_RUNTIME_RECOVERY_AND_FULL_EXPLORATION_20261130`，证据提交为
`dac280b6cd178064d637a0b41ca0a625dc4b9dba`，远程 read-back 已核对；上传内容及清单中的文件 SHA 与本地原始文件一致。原历史段落保留不改，本节作为当前状态更正。

本次核对未修改原始运行结果、日志或大型证据。原始 RUN4 产生于补齐 `runner_invocation_status.json` 之前，因此
`E1_DIRECT_EXIT_CODE=NOT_MEASURED_IN_RUN4`（外层 `e2_exit_code=0`、`outer_exit_code=0` 不能替代该字段）；Docker 容器删除状态也没有独立、可追溯的删除证据，保持 `DOCKER_DELETION=NOT_INDEPENDENTLY_VERIFIED`。Episode ID 传播修复已落入当前 runner：优先读取 `episode_request.json` 的 `episode_id`，缺失或非法时回退输出目录名；历史 RUN4 的 JSONL 因此仍记录为 `episode`，不回写历史文件。

当前状态仍为 `PARTIAL_READY_WITH_EVIDENCE`，不是 `READY_FOR_BOOKSTORE_PILOT`。边界保持：`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`、`COVERAGE_REFERENCE=NOT_VERIFIED`、`DATASET_ADMISSION=NOT_GRANTED`、`FORMAL_THESIS_STATISTICS=NOT_AUTHORIZED`。

## 6. PRE-PILOT-OFFLINE-CLOSEOUT 离线验收矩阵

本轮没有启动 Docker、Gazebo、ROS、Explorer，也没有提交 ComputePathToPose/NavigateToPose；真实运行计数均为 0。

| 测试 | 实际命令/证据 | 结果 |
|---|---|---|
| T1 证据状态与 SHA/manifest | 私有证据仓库 `dac280b6cd178064d637a0b41ca0a625dc4b9dba` 远程 read-back、原始清单 | PASS |
| T2 Runner 退出码与 Episode ID | `python3 scripts/e1/test_runner_exit_diagnostics.py -v`（7/7，含 `test_episode_id_propagation_and_fallback`）；历史 RUN4 保留 `NOT_MEASURED` | PASS |
| T3 lifecycle 诊断分类 | `python3 scripts/e1/test_lifecycle_query_diagnostics.py -v`（4/4）；生产 helper 实际生成 JSONL | PASS |
| T4 gate/cleanup/timeout 不变 | `python3 scripts/e1/test_runner_exit_diagnostics.py -v`（7/7）；`bash -n` | PASS |
| T5 V2 指南一致性 | `TAG_CH2_ROS_RUNTIME_GUIDE.md` 静态核对，保留历史215并补充当前221、G0—G8和 RViz -11 边界 | PASS |

P3 在不增加 ROS CLI 调用次数的前提下，将既有三节点查询包装为 `run_lifecycle_query`，写入
`nav2_lifecycle_queries.jsonl`：每条记录含 phase/iteration、墙钟与单调时间、相对 Benchmark elapsed、剩余 deadline、
有界 stdout/stderr、退出码、耗时、timeout、active 及 `ACTIVE_CONFIRMED`、`STATE_NOT_ACTIVE`、`QUERY_TIMEOUT`、
`QUERY_NONZERO_EXIT`、`EMPTY_RESPONSE`、`MALFORMED_RESPONSE` 分类；另写 `nav2_lifecycle_summary.json` 记录 Benchmark 启动和首次三者全 Active 时间。诊断写入失败不会改变 readiness 或 cleanup 结果，180 秒初始和30秒最终期限及原 Active 正则均未改变。

`E1_DIRECT_EXIT_CODE=NOT_MEASURED_IN_RUN4` 与 `DOCKER_DELETION=NOT_INDEPENDENTLY_VERIFIED` 保持真实状态。当前结论仍是
`PARTIAL_COMPLETE`，不授予 Bookstore Pilot 或任何正式科研 episode 权限。
