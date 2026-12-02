# TAG_CH2-E2-ONLINE-EXPERIMENT-READINESS-CLOSEOUT-FIX-1

## 状态

`PARTIAL_READY`

F1–F4 已完成并通过离线专项测试；本任务唯一一次 Original Bookstore readiness 未通过 TF 门禁，因此不授予 `READY_FOR_BOOKSTORE_PILOT`。

## F1–F4

新增 `scripts/e1/node_gate.py`，由生产入口和专项测试共同调用：Original 要求 Explorer=1、TAG_CH2=0；DP-NoRefine/Ours 要求 Explorer=1、TAG_CH2=1；额外或缺失节点均拒绝。

三组配置严格校验 `query_budget`：Original=`null`、DP-NoRefine=`0`、Ours=`3`，并校验模式、M=12、K=4。Original YAML 显式设置 `mrtsp_solver: dp`、`dp_solver_candidate_limit: 12`、`dp_planning_horizon: 4`，不再传递不适用的 DP budget/alpha。

`experiment_metrics.py` 新增 `episode_interval_metrics()`，只使用可信仿真时间和同一边界里程计计算探索、返航、总时间及里程；边界缺失返回 `NOT_MEASURED`。监视器对非完整终止输出 `episode_complete=false` 和 `termination_confidence=NOT_CONFIRMED`。

现有运行指南已满足 V2 的 Start/Action/清理不明禁止重启及诊断复测边界，本轮无需改写。

## 测试矩阵

```text
T1 node gate                       PASS
T2 configuration counterexamples  PASS
T3 metrics/termination semantics   PASS
T4 historical fixture diagnosis    PASS_WITH_EXTERNAL_FIXTURE_GAP
T5 Original Bookstore readiness    FAIL
```

专项离线测试：`test_e2_online_readiness_closeout 7/7`、`test_e2_readiness 2/2`、`test_experiment_metrics 3/3`、`test_monitor_regression 1/1`。

上轮两项 C4 CTest 失败均因仓库外固定 Problem fixture 缺失：`/home/robot/TAG_CH2_C1_FIXED_PROBLEM_VERIFY_20261115/.../problem_manifest.json`。本轮未重建 fixture、删除测试或修改断言；直接运行两个脚本本身通过，CTest 工作目录下仍保留外部资源缺口。

## T5 Original readiness

证据目录：`/home/robot/TAG_CH2_E2_RUNTIME_RECOVERY_AND_FULL_EXPLORATION_20261130_EVIDENCE_REPO/original_readiness_fix1`

时钟、SLAM、Nav2 lifecycle、OccupancyGrid、Costmap、ComputePathToPose 均可观测，但 readiness 失败：`TF_ODOM_TO_BASE_MISSING`、`TF_MAP_TO_BASE_MISSING`。Explorer Start、ComputePathToPose goal、NavigateToPose goal 均为 0，`process_cleanup_summary.txt` 记录未发送 Start 且资源已清理。由于 G5 在 Explorer 启动前失败，Original 实际参数回读和最终节点数量确认保持 `NOT_VERIFIED`；仅 YAML 静态内容显示 `mrtsp_solver=dp`、M=12、K=4。

## 边界与身份

```text
SOURCE_MAP_ASSOCIATION=NOT_VERIFIED
COVERAGE_REFERENCE=NOT_VERIFIED
DATASET_ADMISSION=NOT_GRANTED
FORMAL_THESIS_STATISTICS=NOT_AUTHORIZED
```

算法提交：`69e502e0ecab698733ca28bdde9a5056534267a3`；Explorer：`7cbfeb61e448bb085af2dd8f31dc418bbe0f28e1`。本轮未修改 Explorer 仓库及用户原有 E1 未跟踪文件。
