# TAG_CH2-E2-BOOKSTORE-STABLE-EXPLORATION-RECOVERY

状态：`INCOMPLETE`（真实运行在 P01 出现清理确认阻断，未满足三模式稳定探索交付门槛）

## 1. 范围与身份

- Algorithm HEAD：`b52075c25d6a3a46af1d347359023eeb90e61060`
- Explorer 运行时源码基线：`93ca500ddccece2cecc8c63e7c76195670fbee6b`（运行时使用该代码 HEAD 加上已核对的配置工作树）
- Explorer 仓库交付 HEAD：`62cd136`（共同配置随后已显式提交；不把文档提交误报为已构建二进制的代码 revision）
- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`
- 镜像 ID：`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`
- 构建：Jazzy Debug；三套 CTest 分别为 10/10、16/16、24/24；测试编译命令未定义 `NDEBUG`。

本轮运行容器使用 bridge、1 GiB shm、`DISPLAY=:0`、只读 Xauthority、`ROS_LOCALHOST_ONLY=0`。容器内 GLX 可连接，但 renderer 为 Mesa llvmpipe，未宣称 GPU 加速。

## 2. 配置与无仿真门禁

三模式共同配置已提交到 Algorithm：`M=12`、`K=8`、`goal_preemption_enabled=true`、`escape_enabled=true`、`post_goal_settle_enabled=false`、候选/选择最小距离 `0.8 m`、访问容差 `0.40 m`、`occ_threshold=65`、`return_to_start_on_complete=true`、前沿抑制关闭。Original 不提交 TAG_CH2 查询，Heuristic 为 `Bq=0`，Ours 为 `Bq=3`。

正式入口 `capture_e2_runner → run_e2_experiment.sh → run_e1_online.sh` 的无仿真 preflight 已通过，见此前 `/tmp/native_recovery_preflight_07` 原始目录；本轮真实运行使用同一镜像和当前 Debug overlay。E2 预检状态为 `PASS`，但该状态不等价于真实探索通过。

## 3. 实际运行

### P01 Original（唯一送达 Start 的运行）

第一次容器尝试使用了镜像内旧 Explorer 安装，`autostart` 参数类型错误而退出，未发送 Start/Action；该容器随后有界停止。

修正为当前 Debug overlay 后，运行身份 `E2-STABLE-RECOVERY-P01R2FINAL-20261207` 在独立容器中启动成功：

```text
source /opt/ros/jazzy/setup.bash
source /tmp/tagch2_native_install_20261206/setup.bash
cd /workspace/tag_ch2_ws
python3 scripts/e2/capture_e2_runner.py --run-id E2-STABLE-RECOVERY-P01R2FINAL-20261207 ...
```

实际 Explorer 可执行文件为 `/tmp/tagch2_native_install_20261206/frontier_exploration_ros2/lib/frontier_exploration_ros2/frontier_explorer`。Start 响应为 `accepted=true`，仿真时钟约 `27.01 s`。随后产生 3 次 `NavigateToPose` 提交；前两次在下一目标提交前记录终态码 `5`，第三次在观察窗口结束时未取得可信终态。未出现自然前沿耗尽、返航成功或完整 episode 终态。

关键原始文件（均保留在证据仓库，不覆盖历史文件）：

| 文件 | SHA-256 |
|---|---|
| `P01_ORIGINAL_R2FINAL/episode/frontier_explorer.log` | `7f6aac5fe657a8ab85cd76db19e7f5bb8d0516e7167a47aa9826f9e39777bdbd` |
| `P01_ORIGINAL_R2FINAL/episode/explorer_start.log` | `2e72f360ba3f52261bc6c3bd6e91f7384a3e6c5ec61f553afc5412f843ce355e` |
| `P01_ORIGINAL_R2FINAL/episode/runtime_stop_timeline.json` | `a05246167650c3ea682870d51ca65691e3f3da75449ab3bf94f97bbd43a93185` |
| `P01_ORIGINAL_R2FINAL/episode/decision_navigation_closure_summary.json` | `767c6cf52be334b05a2a62732550de69076772eb69d1c88b5881c7f6f737424b` |

`decision_navigation_closure_summary.json` 的实际统计为：`navigate_submission_count=3`、`episode_complete=false`、`return_success=false`、`termination_confidence=NOT_CONFIRMED`。由于本次在第三个目标仍未确认时停止运行容器，应用层 `process_cleanup_summary.txt` 未生成；因此清理证据为 `CLEANUP_UNCONFIRMED`，不能以容器退出替代应用清理确认。

### P02 Heuristic / P03 Ours

未启动。P01 已确认 Start 且存在未确认的第三个 Action 及应用清理缺口，依据 `TAG_CH2_ROS_RUNTIME_POLICY_V2` 禁止在安全状态未闭合时继续创建新的真实运行容器。两项状态均为 `NOT_RUN`，不是 PASS 或失败补跑。

## 4. 验收矩阵

| 要求 | 结果 | 证据 |
|---|---|---|
| 当前 Debug 构建与 NDEBUG 检查 | PASS | `tagch2-e2-build-20261206`，CTest 10/10、16/16、24/24；`compile_commands.json` 中测试命令 `NDEBUG_hits=0` |
| 无仿真生产 preflight | PASS | `/tmp/native_recovery_preflight_07` |
| P01 Start 送达 | PASS（仅送达事实） | `explorer_start.log` |
| P01 自然探索完成/返航 | FAIL | `decision_navigation_closure_summary.json` |
| P01 应用清理确认 | BLOCKED | `runtime_stop_timeline.json` 无 STOP/cleanup summary |
| P02 Heuristic | NOT_RUN | 受 P01 安全门禁阻断 |
| P03 Ours | NOT_RUN | 受 P01 安全门禁阻断 |
| 三模式稳定探索交付 | INCOMPLETE | 以上组合结果 |

分类：Debug/CTest 为 `SYNTHETIC_TEST`；P01 为 `REAL_ROS_VERIFIED` 的部分证据（Start 和实际导航提交），自然完成与清理为 `NOT_VERIFIED`/`BLOCKED`；P02/P03 为 `NOT_RUN`。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: FAIL`：本轮真实入口依赖的 Debug 安装树位于容器/临时路径，属于外部构建产物；其源码、配置和脚本身份已记录，但安装产物未纳入 Git，符合大型构建产物不提交规则，不能据此宣称正式 COMPLETE。

## 5. 结论与恢复条件

本轮未修改风险、敏感性、统一访问代价、DP 数学定义或 Nav2 参数。当前阻断不是 CTest 或编译问题，而是 P01 在真实运行中未形成稳定 episode，且第三个 Action 的应用级终态和清理未闭合。需要由后续任务明确审查并授权新的安全恢复方案（例如重新建立可证明清理完成的运行会话及对快速目标切换的根因诊断）；本报告不自动授权重试，也不进入正式科研 episode。

