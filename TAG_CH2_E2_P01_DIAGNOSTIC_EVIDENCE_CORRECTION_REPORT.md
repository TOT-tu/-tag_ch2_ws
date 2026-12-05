# TAG_CH2-E2-P01-DIAGNOSTIC-EVIDENCE-CORRECTION

## 正式状态

`P01_DIAGNOSTIC_EVIDENCE_CORRECTION_COMPLETE_PENDING_GPT_REVIEW`

本轮为纯离线证据修正。`BOOKSTORE_START=0`、`GAZEBO_START=0`、`NAV2_START=0`、`EXPLORER_START=0`、`COMPUTE_PATH_TO_POSE=0`、`NAVIGATE_TO_POSE=0`、`P01_RETRY=0`。历史 P01 原始归档未修改。

## 一、错误码与稀疏位置

诊断程序不再由 `terminal_status==6` 推断错误码，而是从 `frontier_explorer.log` 中相邻的 `frontier finished with status ..., error_code=...` 记录，按终态、墙钟顺序和时间窗口关联，并记录源文件、行号、方法和置信度。P01 Dispatch 6/7 均实际解析为 `105`；合成 `106` 保持 `106`，缺失错误码保持 `NOT_RECORDED`，CANCELED 不自动归因于 Progress Checker。

从 `benchmark.log` 的 `Begin navigating from current location` 记录提取 8 条稀疏起点，并以目标坐标与活动 dispatch 联合关联。Dispatch 6 目标为 `(4.76, 11.46)`，Dispatch 7 起点为 `(4.78, 11.67)`，重新计算距离为 `0.2109502311 m`，第6次终态到第7次起点墙钟间隔为 `1.5368282795 s`。这只证明下一次导航开始时的稀疏位置关系，不证明第6次终态位姿、Goal Checker 容差、朝向或可通行性。

## 二、结构化证据与恢复事件

`P01_ROOT_CAUSE_EVIDENCE_MATRIX.csv` 使用 `csv.DictWriter` 生成，严格包含 H1—H10 及 12 个字段。H5 为 `NOT_VERIFIED`，并记录 `SHUTDOWN_TF_ERROR_NOT_CAUSALLY_LINKED`。恢复输出区分 `OBSERVED_RECOVERY_ACTION`、`OBSERVED_CONTROLLER_REENTRY` 与 `INFERRED_SEQUENCE_NOT_VERIFIED`；未将 37 次 progress failure 冒充为 37 个已验证 BT 循环。

实际统计：progress failure 为 Dispatch 6/7/8 的 14/14/9；Spin/Wait/Backup 为 5/4/3；Costmap Clear 为 28；BT retry count 仍为 `NOT_VERIFIED`。

## 三、诊断图与时间边界

使用真实 `episode_timeseries.csv` 的 837 条样本生成：

- `P01_CUMULATIVE_ODOMETRY.png`：累计里程，不是净位移；
- `P01_ODOMETRY_SPEED_ESTIMATE.png`：累计里程增量观测速率，并显示 0.001/0.01 m/s 阈值；
- `P01_SIM_WALL_TIME_MAPPING.png`：原始仿真时间—episode CSV 墙钟时间映射。

累计里程约 `25.8247779602 m`，总体 RTF 约 `0.7016433726`。dispatch 墙钟与采集器仿真时间没有可靠共同锚点，因此未强行标注逐目标仿真时间。

## 四、状态一致性与测试

结构化结果统一为：`ORACLE_FIX_IMPLEMENTED=true`、`ORACLE_FIX_OFFLINE_TESTED=PASS`、`ORACLE_FIX_REAL_ROS_VERIFIED=NOT_RUN`、`ROOT_PHYSICAL_CAUSE=NOT_VERIFIED`、`P01_COMPLETE=false`。

最终实现测试 SHA：`762dc8365a0e005214cf5060fca6e3e9d1c1e016`。实际执行并通过：

```text
python3 -m unittest scripts/e2/test_diagnose_p01_navigation.py scripts/e1/test_runner_exit_diagnostics.py scripts/e2/test_e2_online_readiness_closeout.py scripts/e2/test_metric_admission.py scripts/e1/test_runtime_guards.py scripts/e2/test_three_mode_pilot_contract.py
python3 -m py_compile scripts/e2/diagnose_p01_navigation.py scripts/e2/test_diagnose_p01_navigation.py
bash -n scripts/e1/run_e1_online.sh
git diff --check
```

结果：`42 tests PASS`，`SKIP_COUNT=0`；归档集成测试实际读取本轮 P01 归档，无静默跳过。测试输出记录于证据目录 `P01_TEST_EXECUTION.log`。

## 五、证据边界

新增证据目录：`/home/robot/TAG_CH2_E2_RUNTIME_RECOVERY_AND_FULL_EXPLORATION_20261130_EVIDENCE_REPO/p01_diagnostic_evidence_correction_20261205/`。

物理根因、完整位姿轨迹、Goal Region Costmap 和 P01 完成状态仍未获得证据；不授予 P01 重试、P02/P03 或正式数据集准入。
