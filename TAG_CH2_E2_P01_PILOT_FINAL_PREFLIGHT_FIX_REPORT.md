# TAG_CH2-E2-P01-PILOT-FINAL-PREFLIGHT-FIX

状态：`P01_PILOT_FINAL_PREFLIGHT_FIX_COMPLETE_PENDING_GPT_REVIEW`

本轮未启动 Bookstore、Gazebo、SLAM、Nav2 或真实 Explorer；Explorer Start、ComputePathToPose、NavigateToPose 和正式 episode 次数均为 0。

## 修复摘要

1. `finalize_episode_metrics.py` 新增严格的 runner 清理摘要解析，不再使用任意 `PASS` 子串；Original 允许 `oracle_cleanup=NOT_APPLICABLE`，Heuristic/Ours 要求 `CONFIRMED`。runner 退出码缺失、非法或非零均拒绝指标准入。
2. 原始 `episode_boundary_events.jsonl` 逐行解析，检查 schema、Episode、顺序、时间、UUID、dispatch、terminal=4，并与派生指标身份、时间及 source event IDs 交叉核验。
3. Collector Ready 现在要求正的单调仿真时钟、无倒退、有效且已被Accumulator接受的Odometry、5秒墙钟新鲜度、真实PID/process start ticks和原子ready文件写入。无效Clock/NaN或零时间Odometry不会置Ready。
4. `run_e2_experiment.sh` 将 readiness-only 与正式 run 分离；readiness-only 不调用指标finalizer，输出 `NOT_APPLICABLE` 并保留runner原始退出码。

## 验收矩阵

| 要求 | 实际命令 | 结果 |
|---|---|---|
| 清理格式与Original NOT_APPLICABLE | `python3 scripts/e2/test_metric_admission.py` | PASS，7/7 |
| 清理失败/无关PASS/缺失runner反例 | 同上 | PASS |
| Ready有效/Clock=0/NaN odom | `python3 scripts/e2/test_episode_metric_ros_transport.py` | PASS，受控Jazzy ROS；先验证Not Ready再验证Ready |
| readiness-only生产分支 | `python3 scripts/e2/test_e2_online_readiness_closeout.py` | PASS，11/11；finalizer未调用 |
| 原始事件和派生指标一致性 | `python3 scripts/e2/test_metric_admission.py` | PASS |
| 连续性与独立时间/距离 | `python3 scripts/e2/test_episode_metric_boundary.py` | PASS，11/11 |
| 生产指标资格 | `python3 scripts/e2/test_metric_admission.py` | PASS |
| 其它Python回归 | `test_experiment_metrics.py`, `test_analyze_e1_runtime.py`, `test_monitor_regression.py`, `test_e2_readiness.py`, `test_capture_e2_runner.py`, `test_runner_exit_diagnostics.py`, `test_runtime_guards.py`, `test_three_mode_pilot_contract.py` | 全部PASS |
| Shell/Python静态检查 | `py_compile`, `bash -n`, `git diff --check` | PASS |

Explorer未修改，保留历史Jazzy Debug证据 `87e32da84764c55a178aee89950564b0849d0463`、166/166 CTest PASS。

## 身份与边界

- `ALGORITHM_TESTED_IMPLEMENTATION_SHA=86ac623d106181510c30880cb261cf87fd8622bc`
- `EXPLORER_TESTED_RUNTIME_SHA=87e32da84764c55a178aee89950564b0849d0463`
- `REAL_BOOKSTORE_METRIC_PROVENANCE=NOT_YET_OBSERVED`
- `DATASET_ADMISSION=NOT_GRANTED`
- `FORMAL_THESIS_STATISTICS=NOT_AUTHORIZED`
- `RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：本轮生产脚本、测试和合约均纳入Git；Docker/ROS为已记录外部依赖。

证据目录：`p01_pilot_final_preflight_fix_20261205/`。本轮结论仅覆盖离线生产链与受控ROS合成Publisher，不扩大P01真实运行授权。
