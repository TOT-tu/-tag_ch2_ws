# TAG_CH2-E2-BOOKSTORE-ENVIRONMENT-RECOVERY

状态：`PARTIAL_READY`（环境故障已定位到可核查范围，但稳定 readiness 未恢复，禁止进入 Pilot）

## 1. 范围与计数

本轮只进行了 Bookstore 环境诊断与 readiness 尝试，没有修改生产算法，没有重新编译，没有 Explorer Start，也没有提交 `ComputePathToPose` 或 `NavigateToPose`。

| 项目 | 次数 |
|---|---:|
| Benchmark 启动 | 1 |
| 额外诊断启动 | 1（此前无效 ROS_DOMAIN_ID=233 的诊断） |
| Explorer Start | 0 |
| ComputePathToPose | 0 |
| NavigateToPose | 0 |

有效域运行使用 `ROS_DOMAIN_ID=221`；无效域诊断使用 233，日志明确报告 Fast DDS domain 超过 232，未作为有效 ROS 观察。

## 2. 首个确认故障与事件顺序

有效域运行原始日志：

`/home/robot/TAG_CH2_E2_ONLINE_EXPERIMENT_READINESS_CLOSEOUT_20261202/original_readiness_fix1_valid/benchmark.log`

SHA-256：`0d45213d085656757db94b533c2d7faf811116d4a214b5b4c79b9c81b2f8e17c`

关键顺序为：Gazebo/桥接启动 → Nav2 lifecycle 激活 → RViz 报告缺少 `rviz_imu_plugin/Imu` 和 GLSL sampler-link 错误 → Gazebo 多次 `failed to create drawable` → 全部节点收到 SIGINT → RViz 报告 `exit code -11` → Gazebo 进程结束，launch 输出 `process[gazebo-1] was required: shutting down launched system`。

`navigation_with_slam.launch.py` 默认声明 `rviz=true` 并加入 RViz 节点；`world.launch.py` 将 `on_exit_shutdown=true` 传给 `gz_sim.launch.py`。因此 launch 层确实会在 Gazebo 退出时结束系统。

但日志时间顺序显示 SIGINT 清理发生在 RViz 的最终 `process has died` 行之前，且 RViz 节点本身没有 `required=True`。所以现有证据不能证明“RViz 直接导致 Gazebo 退出”；能确认的是图形故障与 launch/runner 清理在同一运行中发生，最终未形成稳定 readiness。该区别避免错误归因。

## 3. 历史环境复用与差异

复用镜像：`autonomous-exploration-benchmark:jazzy-harmonic`，镜像 ID：`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。

本次有效域配置：bridge、1 GiB shm、`ROS_DOMAIN_ID=221`、`ROS_LOCALHOST_ONLY=0`、`DISPLAY=:0`、只读 Xauthority `/tmp/c1_xauth`、`QT_X11_NO_MITSHM=1`、`LIBGL_ALWAYS_SOFTWARE=0`。历史成功原件位于：

`/home/robot/TAG_CH2_E2_RUNTIME_RECOVERY_AND_FULL_EXPLORATION_20261130_EVIDENCE_REPO/current_attempt/attempt_01`

其稳定 readiness SHA-256 为 `1fefe0bbf3db3c03f4ce25b80a16c84185214d75b487ee333c55fecba562cbde`。当前没有授权证据可证明除 ROS 域已修正外的图形/启动变量与历史运行完全一致，因此配置核对结论为 `PARTIAL`，不能把历史成功直接继承为当前 readiness。

## 4. T1—T5 验收矩阵

| 项目 | 状态 | 实际证据 |
|---|---|---|
| T1 首故障诊断 | PASS | `TAG_CH2_E2_ENV_FAILURE_DIAGNOSTIC.json`；原始 benchmark.log 及启动源码静态核对 |
| T2 历史配置与本次差异 | PARTIAL | 镜像/ROS 域/图形变量已记录；完整 X11/GLX 等价性未被证明 |
| T3 稳定 Bookstore readiness | FAIL | 有效域运行未产生稳定 PASS；早期 readiness 原件为 `FAIL`，含 `TF_ODOM_TO_BASE_MISSING`、`TF_MAP_TO_BASE_MISSING` |
| T4 Original 参数回读 | NOT_RUN | readiness 未通过，未进入参数回读门禁 |
| T5 离线回归 | PASS | 既有 `test_e2_online_readiness_closeout`、`test_e2_readiness`、`test_experiment_metrics`、`test_monitor_regression` 结果仍对应当前 HEAD `00eec81c35d18d3160246763a8927db5f04d4913` |

## 5. E2 最小恢复结论

当前唯一显著恢复方向是图形/渲染与 RViz/Gazebo 启动链，但 V2 禁止未经授权切换 offscreen/headless/render mode、禁用传感器或修改 benchmark 源码。现有 launch 虽声明了 `rviz` 参数，但 `launch.sh` 没有把该参数作为运行时开关传入；在没有明确授权的情况下不能借此绕过 RViz，也不能再启动第三次。

因此本轮不产生 T3/T4 的 PASS，不具备 `READY_FOR_BOOKSTORE_PILOT` 条件；应由 GPT 审查是否授权一个现有、可追溯且不修改 benchmark 源码的 RViz 参数修复，或恢复已验证图形环境后再单独执行下一任务。

## 6. 科学与交付边界

- `SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`
- `COVERAGE_REFERENCE=NOT_VERIFIED`
- `DATASET_ADMISSION=NOT_GRANTED`
- `FORMAL_THESIS_STATISTICS=NOT_AUTHORIZED`
- `RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`（本轮仅提交诊断 JSON、结果 JSON 和报告；外部日志/镜像/ROS 作为已记录外部依赖，不是项目自有运行脚本）
- `ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`（报告逐项保留 PARTIAL/FAIL/NOT_RUN，不扩大为 COMPLETE）

## 7. 交付文件

- `TAG_CH2_E2_ENV_FAILURE_DIAGNOSTIC.json`
- `TAG_CH2_E2_BOOKSTORE_ENVIRONMENT_RECOVERY_RESULT.json`
- `TAG_CH2_E2_BOOKSTORE_ENVIRONMENT_RECOVERY_REPORT.md`

原始大型日志、容器镜像、Xauthority 和 ROS 运行产物留在仓库外，未复制或上传。有效域运行容器已清理。
