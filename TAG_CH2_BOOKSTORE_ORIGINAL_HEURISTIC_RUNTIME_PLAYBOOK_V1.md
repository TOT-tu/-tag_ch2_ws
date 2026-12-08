# Bookstore Original / Heuristic runtime playbook V1

本文是复现参考，不是新的真实运行授权。执行前必须有当前任务合同，并重新核对双仓 SHA、镜像、Manifest、Domain、目录 UID/GID、X11 和配置差异。

## 固定链路

1. 读取双仓 `AGENTS.md`、`TAG_CH2_ROS_RUNTIME_GUIDE.md`、当前合同和 `tag-ch2-delivery`；登记唯一 Run ID 与独立证据目录。
2. 使用已验证 Jazzy Debug 构建，确认未定义 `NDEBUG`；编译与运行容器分离，核对实际安装包、Launch、YAML 和 Manifest。
3. G0—G2 预检：镜像/X11/挂载/Domain/进程零点检查；Capture→E2→E1 `--preflight` 必须确认 E1 被调用且无 Bookstore、Start、Action。
4. 独立启动 Bookstore，完成 Persistent lifecycle readiness 和稳定复查；禁止 CLI lifecycle gate。
5. `autostart=false` 启动唯一 Explorer、Collector 和被动 Observer。Original 传 `--skip-tag-ch2`，不得启动 online decision node；Heuristic 启动正式 Algorithm 节点并核对 `query_budget=0`。
6. 在唯一 Explorer Start 之前，E1 必须通过 `scripts/e1/prestart_parameter_gate.py`：正式 ROS 参数服务、节点身份、类型、值、源码 revision、Run ID 和单调时钟顺序全部 PASS。结果保存 `prestart_parameter_readback.json` 与 `prestart_start_gate_audit.json`；失败时 Start 必须为 0，并执行安全清理。
7. 仅合同授权时发送一次 Start；持续关联 Episode/Session/Decision/Dispatch/Nav2 Goal UUID、Currency、抢占原因、Action 终态及时间域。
8. 成功判据统一为 `FRONTIER_EXHAUSTED` + Return-to-Start 可信 `SUCCEEDED` + Application Stop + 必要 cleanup；近目标主动 `CANCELED` 不直接归类为普通导航失败。
9. 先应用层 Stop、Action 闭合、Oracle/Observer flush，再按本次 PID/PGID/start_ticks 定向清理；保存原始日志和 SHA，禁止全局 kill/prune。

## 两模式差异

| 项目 | Original MRTSP baseline | Heuristic DP online |
|---|---|---|
| Algorithm ID | `ORIGINAL_MRTSP` | `HEURISTIC_DP_ONLINE` |
| Explorer mode | `original_mrtsp` | `tag_ch2_refinement` |
| Selection | `mrtsp_solver=dp` | `tag_ch2_selection_strategy=heuristic_dp` |
| TAG_CH2 online node | 不启动；`NOT_APPLICABLE` | 启动并正式回读 |
| Query budget | `NOT_APPLICABLE` | `0` |
| DP budget / alpha | MRTSP 原有配置 / N/A | `32 / 0.4` |
| Candidates / horizon | `12 / 8` | `12 / 8` |

两种模式共同使用 `use_sim_time=true`、`autostart=false`、persistent gate、统一 preemption/escape/blocked-goal/return-to-start 配置。历史成功配置、当前推荐配置和实际运行参数必须分开记录；不得把修复后的 Start 门禁描述成历史 Episode 当时已执行。
