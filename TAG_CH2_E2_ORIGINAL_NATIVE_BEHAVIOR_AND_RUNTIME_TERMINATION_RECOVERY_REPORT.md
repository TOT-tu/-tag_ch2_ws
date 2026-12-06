# TAG_CH2-E2-ORIGINAL-NATIVE-BEHAVIOR-AND-RUNTIME-TERMINATION-RECOVERY

状态：`INCOMPLETE`（离线修复和 Debug 回归完成；真实运行在部署身份门禁前阻断）

## 1. 修改与根因

本轮仅恢复 Original 原生目标管理相关配置，并修复运行预算边界：

- `frontier_explorer_core_dispatch.cpp` 不再在 Native MRTSP 的单次低可见增益观察后立即取消目标；候选经现有 `has_stable_replacement_candidate()` 防抖后才进入替换路径。TAG_CH2 决策模式仍保留可信终态门禁。
- `tag_ch2_online_explorer.yaml` 和 `scripts/e2/config/{original_mrtsp_explorer,tag_ch2_online_explorer}.yaml` 补齐 Benchmark 原生 blocked-goal、完成距离和 LIDAR 可见增益参数。
- `capture_e2_runner.py` 默认外层期限调整为 1950 s，为 E1 Stop/清理保留余量；`e1_control_session.py` 客户端 socket timeout 调整为 45 s，与服务端最长 idle 确认等待一致。

未修改风险、敏感性、统一访问代价、DP 数学定义或 Nav2 参数。

## 2. 测试与构建证据

隔离 Jazzy Debug 工作区：`/tmp/e2_recovery_build_ws`，镜像
`autonomous-exploration-benchmark:jazzy-harmonic`。

最终 CTest（源码对应 Explorer `b22ad1a905b647eac65c2733e8b9d71b92f84c39`、算法 `2ba4b2d63811ffb191986afd80ab5be740085fb9`）结果：

| 套件 | 结果 |
|---|---|
| `frontier_exploration_ros2` | 10/10 PASS |
| `tag_ch2_path_refinement` | 16/16 PASS |
| `tag_ch2_ros_adapter` | 24/24 PASS |

`compile_commands.json` 未发现 `NDEBUG`。两个 Python 诊断模块的完整 unittest 中，超时和正常路径通过；另有 2 个环境相关失败和 1 个错误（root 可绕过 mode-000 权限、测试夹具未向 `sys.path` 暴露 `capture_e2_runner`、shell 片段在 nounset 下缺少测试变量），未将其伪报为 PASS。

## 3. 真实运行尝试

G1 `xdpyinfo`、X11 socket、镜像 ID（`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`）和独立运行容器检查通过。两次生产入口调用均在 Benchmark 启动前结束：

1. `bookstore_p01_native_recovery`：外层错误重复传入 `--skip-tag-ch2`，E2 正式入口拒绝未知参数。
2. `bookstore_p01_native_recovery_r1`：`runtime_guards.py` 拒绝 `tag_ch2_risk_export_worker`，因为该构建产物不含算法 SHA 的嵌入身份（`embedded revision mismatch`）。

两次均为 `BOOKSTORE_START=0`、`GAZEBO_START=0`、`EXPLORER_START=0`、`NAVIGATE_TO_POSE=0`、`COMPUTE_PATH_TO_POSE=0`；无 Action、无科研 episode。未伪造身份或绕过门禁，故本轮不声称 Original 真实探索恢复成功。

原始运行证据目录：
`/home/robot/TAG_CH2_E2_ORIGINAL_NATIVE_RECOVERY_20261207/`。

## 4. 结论与剩余工作

离线生产修复和三包 CTest 已完成，但真实部署仍缺少包含当前算法 revision 的可执行 TAG_CH2 产物；在补齐合法部署构建并重新通过 G2 身份检查前，不得启动 Bookstore或重试真实 episode。E2/P01 状态保持 `INCOMPLETE`，不进入 P02/P03。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`（本轮新增运行脚本、配置及 Explorer 源码均已纳入对应 Git 仓库；Docker/ROS/Bookstore 为外部依赖）。
