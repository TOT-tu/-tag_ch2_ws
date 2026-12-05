# TAG_CH2-E2-NAV-STALL-OBSERVER-BOOKSTORE-READINESS-VERIFY

## 状态

`INCOMPLETE`（G2 部署身份门禁阻断；未启动 Bookstore，未获得真实 readiness 结论）

本轮遵守一次容器预算。生产入口在启动 Benchmark 前由 `runtime_guards.py validate-manifest` 阻断，因此没有把旧部署二进制冒充当前算法源码，也没有重试真实 Bookstore。

## 运行计数

| 项目 | 实际值 |
|---|---:|
| 容器启动 | 1 |
| Bookstore 启动 | 0 |
| Explorer 进程启动 | 0 |
| Explorer Start 请求 | 0 |
| NavigateToPose | 0 |
| ComputePathToPose | 0 |
| 正式 episode | 0 |
| 自动重试 | 0 |

## G0—G8 结果

- G0：`PASS`。算法 HEAD 为 `c56c1b22cccd1a67e84001bdb9c977631aa15c94`，Explorer HEAD 为 `87e32da84764c55a178aee89950564b0849d0463`；镜像 ID、部署清单及实际部署二进制摘要均已记录。
- G1：宿主机 `DISPLAY=:0`、Xauthority、X11 socket 与 `xdpyinfo` 预检通过；容器内未安装 `xdpyinfo`，已记录为容器工具缺失，未据此声称容器图形通过。
- G2：`FAIL/BLOCKED`。正式入口输出 `RUNTIME_GUARD_FAILED: algorithm source revision mismatch`。部署清单及 `/tmp/p01_deploy_host3/install` 的算法身份为 `fc51fd52718491e12b1fa45e21930020af087b25`，当前只读算法 HEAD 为 `c56c1b22cccd1a67e84001bdb9c977631aa15c94`，观察器实现提交为 `576350282c0171e69e0ccaaaad6e5a2fcffc92ea`。现有安装不能证明与本轮源码同源。
- G3–G7：`NOT_RUN`（G2 规则要求停止）。
- G8：`PASS`。唯一容器已停止并移除；本轮没有产生 Explorer、Gazebo、SLAM、Nav2 或 Observer 残留。

## 实际入口与失败证据

固定生产链为 `capture_e2_runner.py → run_e2_experiment.sh → run_e1_online.sh`。前两次入口目录错误和一次配置路径错误均发生在 Benchmark 启动前；第四次使用实际存在的 `scripts/e2/nav_stall_observer_config_v1.json` 后进入 runtime guard，仍在启动前因身份不匹配停止。具体原始输出见：

- `observer_bookstore_readiness_verify_20261206/RUN-20261206-OBS-READINESS-04/outer_capture/runner_stderr.log`
- `observer_bookstore_readiness_verify_20261206/RUNTIME_FAILURE_SUMMARY.json`
- `observer_bookstore_readiness_verify_20261206/GATE_RESULT_MATRIX.json`

默认 Observer 配置现场文件为 `scripts/e2/nav_stall_observer_config_v1.json`；配置路径错误的入口诊断未被解释为运行成功。

## Observer 与 Topic 图

Observer 未进入 G5，故 PID、start ticks、Clock/Odometry 实际记录、真实订阅数量和 freshness 均为 `NOT_RUN`。并行只读探针只在启动前/阻断窗口运行，没有有效 ROS 图；不得把空列表或错误输出解释为速度链路证据。Controller、Velocity Smoother、Collision Monitor、Robot Base 及 Action topic 的 Publisher/Subscriber/QoS 均为 `NOT_VERIFIED`。

## 身份与环境

- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`
- 镜像 ID：`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`
- ROS：Jazzy；通信域 `227`；`ROS_LOCALHOST_ONLY=0`；实际 RMW 指纹为 `rmw_fastrtps_cpp`
- 部署 Explorer binary SHA：`c39efb107edc9e7210ab4031be2993c4e1d7553fd6a4f14e11763a4284864cce`
- 部署 Explorer node library SHA：`6a75bd63db8c604b3f54da99d66d91c2e9d6ceff8e5f2046d22ffddccd0f560a`
- 部署 tag_ch2 binary SHA：`b411c463c23f5dbc0690a076049be9a537b6cab041fde3a1460af02b28f5fbeb`

上述部署清单的 Explorer revision 虽匹配 `87e32da…`，但算法 revision 不匹配，因此整体部署身份不能通过。

## 证据与 Git

结构化证据目录：`/home/robot/TAG_CH2_E2_RUNTIME_RECOVERY_AND_FULL_EXPLORATION_20261130_EVIDENCE_REPO/observer_bookstore_readiness_verify_20261206/`。其中包含运行身份、失败原件、容器 inspect、门禁矩阵和 SHA-256 manifest；未上传认证凭据。历史未跟踪文件保持不变。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: NOT_APPLICABLE`（本轮未修改运行依赖；仅提交报告和本轮小型结构化失败证据）。

下一步唯一必要行动是生成或取得与当前算法观察器实现同源、并由新部署清单明确绑定的安装包，随后由用户另行授权新的 readiness 运行；本轮不自动重启、不进入真实导航诊断。
