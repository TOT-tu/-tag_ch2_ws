# Map Artifact and Lightweight Test Evidence

## 当前源码离线测试

命令：

```text
PYTHONPATH=scripts/e2:. python3 -m unittest scripts.e2.test_ch2_calibration scripts.e2.test_ch2_formal_preflight scripts.e2.test_coverage_evaluator_fix_and_three_baseline scripts.e2.test_preflight_forwarding scripts.e2.test_79021_simplified_diagnosis scripts.e2.test_e2_readiness scripts.e2.test_e2_online_readiness_closeout scripts.e2.test_three_mode_pilot_contract scripts.e2.test_analyze_lightweight_pilot
```

结果：当前修复后的 targeted 回归 `99/99 PASS`；此前更广选择性回归 `112/112 PASS`。`bash -n` 和 `git diff --check` PASS。

新增断言覆盖：Heuristic Lightweight 转发、Bq=0 配置、Raw-only 规则不放宽、异常最后有效地图、rolling latest 无损恢复与写入耗时记录。

## 真实证据

- Preflight：`/home/robot/TAG_CH2_HEURISTIC_LIGHTWEIGHT_PREFLIGHT_98301`，PASS，无 Start。
- Real Pilot：`/home/robot/TAG_CH2_HEURISTIC_LIGHTWEIGHT_S0_REAL_PILOT_98302`，唯一 Start，完整探索链和 Cleanup PASS。
- 实际参数回读：Lightweight=true、Heuristic `Bq=0`。
- 实际决策：16 requests、0 Planner submissions、3 `LIGHTWEIGHT_NONCERTIFIED_ESTIMATE`、10 Navigate dispatches。
- 地图：6 snapshots，manifest PASS；ROI 因缺失 `gazebo_initial_entity_pose.json` 为 NOT_VERIFIED。

同一 Debug 构建的 CTest 编译通过；本轮未改变 C++ Currency 数学实现。历史 3 个 deterministic Currency recovery 测试的既有失败仍需独立审查，不能改写为 PASS。
