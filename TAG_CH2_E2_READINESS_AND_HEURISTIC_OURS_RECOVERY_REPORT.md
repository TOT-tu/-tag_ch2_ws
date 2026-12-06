# TAG_CH2-E2-BENCHMARK-READINESS-RECOVERY-AND-TAG-PREEMPTION-CHECK

## 状态

`BLOCKED / BENCHMARK_READINESS_FAILURE`

本轮完成了失败根因核查、Preemption静态/回归核查、正确图形运行环境的Debug重建、Manifest及固定生产Preflight，并执行了授权的唯一一次Heuristic Bookstore尝试。Gazebo和SLAM实际启动，但Runner在稳定Nav2生命周期门禁内未能同时确认三个服务，安全退出；按任务合同未启动Ours、未重试、未修改生产源码。

## A：前序失败根因

前一轮Heuristic证据目录为`/home/robot/TAG_CH2_E2_HEURISTIC_OURS_BOOKSTORE_VERIFY_20261207/heuristic_run_r2_capture/`。其`benchmark.log`包含`qt.qpa.xcb: could not connect to display`及Qt `xcb`插件初始化失败，随后Gazebo退出、实体创建超时，Nav2/TF没有有效机器人运行链。该运行容器未传入历史成功Original所使用的`DISPLAY=:0`、X11 socket和只读Xauthority挂载。因此根因是运行环境图形认证缺失，不是Heuristic策略或Preemption算法。

本轮复用了历史成功配置：镜像`autonomous-exploration-benchmark:jazzy-harmonic`，ID `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`，`DISPLAY=:0`，`/tmp/.X11-unix`，`/run/user/1000/gdm/Xauthority`只读挂载，`QT_X11_NO_MITSHM=1`，`ROS_DOMAIN_ID=221`，`ROS_LOCALHOST_ONLY=0`。宿主`xdpyinfo`成功；容器`glxinfo -B`成功，显示可访问（Mesa llvmpipe）。

## B：Preemption核查

Explorer源码`/home/robot/frontier_exploration_ros2/src/frontier_explorer_core_dispatch.cpp`在冻结SHA `b22ad1a905b647eac65c2733e8b9d71b92f84c39`下已满足本任务要求：TAG_CH2低可见增益路径先设置待处理状态并请求可信取消；旧Goal终态后由`try_send_next_goal()`重新进入统一TAG_CH2决策入口，不调用Native MRTSP。`send_selected_frontier_goal()`派发`goal_kind=tag_ch2_refinement`并携带Session/Batch/Decision/Opportunity/Attempt/索引上下文。现有`TagCh2PreemptionReentersUnifiedTagDecisionAfterTrustedCancel`等测试覆盖取消、可信终态和新决策身份。未发现足以授权源码修改的确定性缺陷。

## C：构建、身份与Preflight

- Algorithm源码SHA：`4d10051bd030b0e7d77b1e6237f902a59b0824cf`。
- Explorer源码SHA：`b22ad1a905b647eac65c2733e8b9d71b92f84c39`。
- Jazzy Debug构建目录（容器内）：`/tmp/tagch2_e2_recovery_build_20261207`。
- 三包构建：`frontier_exploration_ros2`、`tag_ch2_path_refinement`、`tag_ch2_ros_adapter`成功；三个CMakeCache均为`Debug`，compile_commands未发现`-DNDEBUG`。
- Explorer CTest：10/10 PASS。
- Path refinement CTest：16/16 PASS。
- ROS adapter：22/24 PASS；两个失败为历史`test_tag_ch2_c4_3_c2_a_first_slot_gate*`依赖不存在的外部Problem fixture，不涉及本轮运行链，故不能报告adapter全量PASS。
- Manifest：`/home/robot/TAG_CH2_E2_READINESS_HEURISTIC_OURS_RECOVERY_20261207/preflight/deployment_manifest.json`；容器内`runtime_guards.py validate-manifest`输出`MANIFEST_VALID`。
- 固定E2→E1无仿真Preflight：命令使用Explorer SHA作为`--source-revision`，返回码0；episode请求确认Heuristic `query_budget=0`、`max_candidates=12`、`planning_horizon=8`、`dp_budget=32`。

## D：Heuristic真实运行

实际命令（容器内）：

```text
bash scripts/e2/run_e2_experiment.sh --real-execution-authorized \
  --algorithm-id HEURISTIC_DP_ONLINE \
  --episode-id E2_RECOVERY_HEURISTIC_RUN_20261207 \
  --output /workspace/evidence/heuristic_run_r1 \
  --configuration scripts/e2/e2_pilot_configuration.json \
  --scene bookstore --source-revision b22ad1a905b647eac65c2733e8b9d71b92f84c39 \
  --deployment-manifest /workspace/evidence/preflight/deployment_manifest.json \
  --duration-s 600 --wall-time-safety-limit-s 1200 --lifecycle-gate-mode cli
```

Gazebo、SLAM和Nav2进程均实际启动，且本轮未出现X11错误。生命周期日志中服务曾报告`active [3]`，但CLI查询在启动阶段多次超时，180秒初始门禁结束时三个节点未形成可稳定同时确认的证据：`nav2_lifecycle_summary.json`的`first_all_active_monotonic_ns`为`null`。因此Runner退出码为1，未发送Explorer Start、NavigateToPose或ComputePathToPose；`episode_request.json`仍记录初始Action计数为0。应用层未进入探索阶段，Ours未启动。

清理摘要为`process_cleanup_summary.txt`：benchmark进程已确认终止、控制会话已确认清理，Explorer/Tag节点身份清理项因它们尚未进入正式启动阶段而为`CLEANUP_IDENTITY_MISSING`；这不是重新启动依据。

关键证据及SHA-256：

| 文件 | SHA-256 |
|---|---|
| `preflight/deployment_manifest.json` | `6a3da053e06c128ba426484e8cd9ea8ff00fe6a6beb796042661a59a086667f0` |
| `heuristic_run_r1/episode_request.json` | `90366cf0204af384c4aabe9ce942efe3224855124b1bb37589eaf9f744e3f563` |
| `heuristic_run_r1/nav2_lifecycle_summary.json` | `3b283fc63b6745aad3952254fd7f73031d6a0971d5a383bda1fef2ecd340ed72` |
| `heuristic_run_r1/process_cleanup_summary.txt` | `e16b7778a2bccb065aa894ad3c2a6e677f644cdfb03788110e60292923e39c35` |
| `heuristic_run_r1/benchmark.log` | `b6a61ee0f26b72e32d6c6cf651ac85a012a99446c1af8de9715ba5964a7c1895` |

`runner_exit_diagnostics.jsonl`由容器root创建、当前宿主用户不可读，按规范记为`INACCESSIBLE`，不以已有文件名或摘要替代其内容。

## E：计数与边界

| 项目 | 本轮实际次数 |
|---|---:|
| Docker编译容器 | 1 |
| Docker预检容器 | 4（含一次参数路径错误和一次源码挂载修正；均无Gazebo） |
| Bookstore | 1 |
| Explorer Start控制服务 | 0（未通过readiness，不发送Start） |
| NavigateToPose | 0 |
| ComputePathToPose | 0 |
| Ours | 0 |
| 自动重试 | 0 |

本轮没有修改Algorithm或Explorer源码、配置或测试；仅新增本阶段报告和结构化结果。历史Original证据未修改。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：本轮正式入口均为仓库已有脚本；运行时镜像、外部ROS/Benchmark资源及容器内Debug安装包属于外部依赖，路径、SHA和复现条件已记录。`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`仅适用于本轮已完成的静态/构建/Preflight声明，不改变真实Heuristic/Ours未完成状态。

## 结论

当前任务状态为`BLOCKED / BENCHMARK_READINESS_FAILURE`。需要后续任务专门处理CLI生命周期查询在Bridge网络及仿真负载下的稳定性证据，或由GPT审查后授权新的受控恢复；本轮不得自动进入Ours、Corridor或正式论文Episode。
