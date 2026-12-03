# TAG_CH2-E2-BOOKSTORE-RUNNER-EXIT-CAUSE-VERIFY

状态：`EXIT_CAUSE_NOT_VERIFIED_WITH_INSTRUMENTATION`。上一轮退出首因没有足够原始记录证明；本轮补充下一次运行的诊断埋点。真实运行预算使用量为零。

## 原始证据与时间线

有效域运行 ID：`E2-ORIGINAL-READINESS-FIX1-VALID-20261203`；目录：`/home/robot/TAG_CH2_E2_ONLINE_EXPERIMENT_READINESS_CLOSEOUT_20261202/original_readiness_fix1_valid/`。

| 文件 | 字节 | SHA-256 | 完整性 |
|---|---:|---|---|
| benchmark.log | 59481 | `0d45213d085656757db94b533c2d7faf811116d4a214b5b4c79b9c81b2f8e17c` | 可读；日志结束于 launch 关闭，Runner stdout 未包含其中 |
| benchmark_process_identity.json | 139 | `bbbdeb72e25e86c4e3cd89d06eb605b943e9472dd028bc436be1c11ea6fd2b5b` | 可读 |
| process_cleanup_summary.txt | 143 | `881d3f6996ba6ae6025d7c3336aaf1cb326c8d75e907cd4112661d59df6bda15` | 可读 |
| control_session.log | 2754 | `0dd31ac29dc1e810f636e0d5cf7576fe3174c2950c7d687e3e7e503ce3001942` | 可读 |
| episode_request.json | 428 | `7ad75f6a9bd6623101bcb4c86e18ecdd08dcd458cb255bce30240c1bcf011ae7` | 可读 |

Runner 标准输出/错误原件、退出码、逐次 lifecycle 原始查询输出和本次 Docker inspect 原件：`MISSING`。不能从旧报告反向补造。旧运行没有 `environment_readiness.json`。

| 事件 | 来源及位置 | 时间 | 可信范围 |
|---|---|---|---|
| BENCHMARK_LAUNCH | benchmark.log 行 1–4 | 启动时钟未独立记录 | 进程启动可确认 |
| NAV2_LIFECYCLE_OBSERVATION | benchmark.log 行 354–376，managed nodes active | ROS 日志时间约 1796295400 | Nav2 自身激活可确认；Runner 查询值未知 |
| LAST_SUCCESSFUL_RUNNER_STAGE | benchmark_process_identity.json | 无阶段时间 | 至少创建过 Benchmark 身份；其后阶段未知 |
| FIRST_OBSERVED_FAILURE | benchmark.log 行 30–33 图形 drawable 错误 | 无独立时间 | 图形告警存在；是否致命未知 |
| RUNNER_EXIT / CLEANUP_ENTER | process_cleanup_summary.txt | 无 | cleanup 执行可确认；先后 `ORDER_NOT_INDEPENDENTLY_VERIFIED` |
| BENCHMARK_SIGNAL | benchmark.log 行 394–435 多节点 SIGINT | ROS 日志时间约 1796295603 | 信号接收可确认；发送者未知 |
| RVIZ_PROCESS_EXIT | benchmark.log 行 500，exit -11 | 无独立单调时钟 | RViz 异常终态可确认 |
| GAZEBO_PROCESS_EXIT / LAUNCH_SHUTDOWN | benchmark.log 行 501–502 | 无独立单调时钟 | Gazebo 退出及 required shutdown 可确认 |

合并日志有异步缓冲；行号只能定位原件，不能独立证明跨进程因果。历史 11 月 30 日成功目录为 `/home/robot/TAG_CH2_E2_RUNTIME_RECOVERY_AND_FULL_EXPLORATION_20261130_EVIDENCE_REPO/current_attempt/attempt_01/`，图形警告也曾出现，故不能单凭警告认定本次首因。

## Runner 控制流

`scripts/e1/run_e1_online.sh` 使用 `set -eo pipefail`。Benchmark 启动后，身份捕获或 PGID 解析可能失败；等待期若 PID 与 PGID 均消失会主动退出；两段 Nav2 lifecycle 等待可能达期限；三条最终 Active 断言任一非零会退出并触发 EXIT cleanup；只有通过后才调用 `e1_runtime_readiness.py`。readiness 自身失败也触发 cleanup。旧运行缺少 Runner stdout、阶段与退出码，无法确定实际触发的是哪条命令。`set -e` 有参与退出的可能，**本次实际参与情况未验证**。

RViz 节点并非 launch 中的 required 节点。`world.launch.py` 给 gz_sim 的 `on_exit_shutdown=true`，可解释 Gazebo 退出之后的 launch 关闭；不能证明 RViz 在 Runner cleanup 之前独立导致 Gazebo 退出。最终分类：`EXIT_CAUSE_NOT_VERIFIED`。

## 最小增强与离线验证

`run_e1_online.sh` 现在把 run ID、阶段、单调时间、命令类别、退出码、Benchmark PID/PGID/存活状态、三项 lifecycle 原始输出、cleanup 状态和触发原因追加到 `runner_exit_diagnostics.jsonl`。写入失败不会阻断原安全清理；未取消原 `set -e` 门禁。下次运行应同时将 Runner stdout/stderr 和退出码保存为独立原件，以与 JSONL 和 Benchmark log 对时。

命令：`bash -n scripts/e1/run_e1_online.sh`、`python3 scripts/e1/test_runner_exit_diagnostics.py -v`。均实际通过；五项测试对应 C1 Active、C2 Inactive/空/超时观察、C3 PID/PGID 消失、C4 失败退出码与 cleanup、C5 无真实 ROS 调用。C3 使用提取的生产判断分支；C1/C2/C4 使用生产诊断函数和最终断言片段。测试为 `SYNTHETIC_TEST`，不构成真实 ROS 验证。

T1 原件真实性 PASS；T2 控制流核查 PASS；T3 以首因未验证的诚实分类 PASS；T4 埋点及离线测试 PASS；T5 零真实运行和证据记录 PASS。`RUNTIME_DEPENDENCY_GIT_COVERAGE=PASS`（Runner、测试及报告纳入 Git）；`ACCEPTANCE_EVIDENCE_INTEGRITY=PASS`（不声称首因已确认）。原始日志仍在仓库外：`RAW_EVIDENCE_LOCAL_ONLY_NOT_INDEPENDENTLY_VERIFIED`。

## 下一次真实运行最小验证问题

单独保存 Runner stdout/stderr 与退出码，核对 `runner_exit_diagnostics.jsonl` 中最后阶段及 cleanup 时间，和 Benchmark 原件中的 SIGINT、RViz/Gazebo 退出时刻交叉确认。下一次 Bookstore 启动需要新的明确任务授权；本轮没有启动 Benchmark、Explorer，也没有提交 Action。
