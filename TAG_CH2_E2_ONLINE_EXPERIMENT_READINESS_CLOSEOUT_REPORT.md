# TAG_CH2-E2-ONLINE-EXPERIMENT-READINESS-CLOSEOUT

## 状态

`PARTIAL_READY`

本阶段的离线配置、入口和指标收集器修改已完成；一次受控 Bookstore readiness 已通过，但 ROS adapter 全量 CTest 中有两项历史 C4 测试因缺少仓库外固定 Problem fixture 失败，因此未标记 COMPLETE。

## R1–R4 实现

- `ORIGINAL_MRTSP`：仅启动 Explorer，不启动 TAG_CH2 online node；显式 `max_candidates=12`、`planning_horizon=4`。
- `HEURISTIC_DP_ONLINE`：统一代价 DP，`M=12`、`K=4`、`Bq=0`。
- `TWO_STAGE_OURS_ONLINE`：统一代价两阶段决策，`M=12`、`K=4`、`Bq=3`、`Bdp=32`、`alpha=0.4`。
- `run_e2_experiment.sh` 支持 `bookstore|corridor`、默认 Bookstore、非法场景在启动前拒绝，并保留 `--bookstore` 兼容入口。
- 新增 `--readiness-only`：完成环境/身份/服务检查后退出，不发送 Explorer Start，不发送规划或导航 Action。
- 指标收集器加入 SIGINT/SIGTERM 收尾、实际样本计数、地图几何和距离字段；无样本或未观察到受控关闭时为 `NOT_MEASURED`，不伪造 PASS 或 coverage。

## 离线验证

通过：

```text
python3 scripts/e2/test_e2_online_readiness_closeout.py   4/4
python3 scripts/e2/test_e2_readiness.py                   2/2
python3 scripts/e2/test_experiment_metrics.py             3/3
python3 scripts/e2/test_monitor_regression.py             1/1
```

Jazzy Debug 构建在隔离容器中成功，核心模块 CTest `16/16` 通过。ROS adapter CTest `22/24` 通过；失败的两项为 `test_tag_ch2_c4_3_c2_a_first_slot_gate_patch` 与 `_patch_1`，共同原因是缺少仓库外路径 `/home/robot/TAG_CH2_C1_FIXED_PROBLEM_VERIFY_20261115/.../problem_manifest.json`。本阶段未修改这些测试，也未以其他测试替代它们。

## R5 Bookstore readiness

运行镜像：`autonomous-exploration-benchmark:jazzy-harmonic`，ID `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`，ROS 2 Jazzy，独立 ROS domain `229`，bridge 网络，1 GiB shm，X11/Xauthority 实际挂载。运行容器和编译容器各启动一次，均已清理。

证据目录：`/home/robot/TAG_CH2_E2_ONLINE_EXPERIMENT_READINESS_CLOSEOUT_20261202/readiness_run`

- 首次 readiness：`environment_readiness.json`，`status=PASS`。
- 10 秒后稳定复查：`environment_readiness_stable.json`，`status=PASS`。
- readiness 检查包含时钟推进、SLAM ACTIVE、OccupancyGrid、map/odom/base TF、Nav2 lifecycle、Costmap、ComputePathToPose/NavigateToPose 服务可用性。
- `readiness_only_result.json` 明确 `explorer_start_sent=false`、`action_submission_count=0`。
- `process_cleanup_summary.txt`：未发送 Start；Benchmark、Explorer、online node、collector 均完成进程清理。
- metrics `collector_status.json`：2 个真实采样，`status=PASS`，`coverage_reference=NOT_VERIFIED`；没有把样本当作覆盖率结论。

真实能力边界仍为：

```text
SOURCE_MAP_ASSOCIATION=NOT_VERIFIED
COVERAGE_REFERENCE=NOT_VERIFIED
DATASET_ADMISSION=NOT_GRANTED
FORMAL_THESIS_STATISTICS=NOT_AUTHORIZED
Explorer Start=0
ComputePathToPose goal submissions=0
NavigateToPose goal submissions=0
```

## Git

实现提交：`b151ce97dc3028a307ad1adba72cdf771fb08668`。

本报告和结构化结果属于本阶段后续收尾提交；现有未跟踪 E1 历史文件未修改、未纳入提交。构建目录、容器和大型日志未纳入 Git。
