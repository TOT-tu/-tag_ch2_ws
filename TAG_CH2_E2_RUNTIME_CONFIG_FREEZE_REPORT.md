# TAG_CH2-E2-RUNTIME-CONFIG-FREEZE

状态：`COMPLETE_PENDING_GPT_REVIEW`

冻结参考配置：Jazzy/Harmonic；镜像 `autonomous-exploration-benchmark:jazzy-harmonic`，ID `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`；runtime `runc`；network `bridge`；shm 1 GiB；`ROS_DOMAIN_ID=221`；`ROS_LOCALHOST_ONLY=0`；`DISPLAY=:0`；只读 Xauthority；`QT_X11_NO_MITSHM=1`；`LIBGL_ALWAYS_SOFTWARE=0`；Bookstore；Persistent GetState；INITIAL_WAIT 180 s；FINAL_CONFIRMATION 30 s；请求超时 3 s；Explorer `autostart=false`。

参考容器直接查询得到 `rmw_fastrtps_cpp`。这不是历史 R01—R03 的直接身份证明；历史运行继续标记 `NOT_VERIFIED`。未来运行不得机械硬编码 Domain、DISPLAY 或 Xauthority，必须先检查冲突、残留参与者和实际桌面状态。

正式入口固定为 `capture_e2_runner.py → run_e2_experiment.sh → run_e1_online.sh`，推荐显式 `--lifecycle-gate-mode persistent`；不允许 Gate 失败自动回退 CLI。Persistent 最终轮必须为同一 run ID、同一 verification round，三个节点均为 state id 3 且带有效 request ID，不得人工生成 `active [3]`。

Pilot 前必须执行 G0—G8、X11/部署身份/权限预检，并确认核心诊断文件可读、可哈希和可远程回读。`RViz -11`、Message Filter 丢弃和 EKF 更新率问题保留为 `KNOWN_RUNTIME_WARNINGS`，不视为已解决。
