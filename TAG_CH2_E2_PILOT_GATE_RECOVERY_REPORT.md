# TAG_CH2-E2-PILOT-GATE-RECOVERY

## 状态

`PARTIAL_READY`。P1 离线修复完成；P2 readiness 仍被 TF 门禁阻断，未执行三模式 Pilot。

## P1 与 T1/T2

`analyze_e1_runtime.py` 现在从同一 `frontier_explorer.log` 关联 Start、`No more frontiers found`、返航目标 dispatch/UUID、`Returned to start pose` 及 terminal status=4。只有同一返航 UUID 以 status=4 结束时，EXPERIMENT_MODE 才输出完整 Episode、`FRONTIER_EXHAUSTED` 和 `CONFIRMED`；E1 三连成功逻辑保持不变。

11 月 30 日实际关联结果：Start confirmed，exploration phase complete，return dispatch_id=9，return UUID=`15671f7027cb414335d558581010a9d2`，return success=true，episode_complete=true。删除返航成功事件后测试确认不会判完整。

`episode_interval_metrics()` 现要求同一 Episode、仿真时间域、有限且单调的时间/里程边界；缺失采样、NaN/Inf、域不一致和非单调输入均返回 `NOT_MEASURED`。

## P2 与 T3/T4

上一轮 Original readiness：`/home/robot/TAG_CH2_E2_ONLINE_EXPERIMENT_READINESS_CLOSEOUT_20261202/original_readiness_fix1/environment_readiness.json`，SHA-256=`06c736384359e224c325f4d2391e85e0dac90d01f05cc04418bfa499dadab53f`。时钟、SLAM/Nav2 lifecycle、OccupancyGrid、Costmap、ComputePathToPose 可观测；失败为 `TF_ODOM_TO_BASE_MISSING`、`TF_MAP_TO_BASE_MISSING`。Benchmark 日志显示 `/odom` bridge 已创建、map→odom 可用，但底盘变换不可用；具体发布者/frame 根因未被证实。

唯一额外诊断启动误用了 `ROS_DOMAIN_ID=233`，Fast DDS 报告 domainId over 232，故 `/odom`、`/tf`、`tf2_echo` 未建立有效观测。这是诊断环境错误，不作为 TF 根因；容器已清理，未再重试。

结论：`TF_ROOT_CAUSE=NOT_DETERMINED`、`ORIGINAL_PARAMETER_READBACK=NOT_VERIFIED`、`ORIGINAL_G5=NOT_VERIFIED`。Explorer Start、ComputePathToPose、NavigateToPose 均为 0。

## T5 与回归

专项测试：`test_e2_online_readiness_closeout PASS 8/8`、`test_e2_readiness PASS 2/2`、`test_experiment_metrics PASS 3/3`、`test_monitor_regression PASS 1/1`。历史两项 C4 CTest 继续保留仓库外固定 Problem fixture 缺失问题，未重建 fixture、未删除测试、未修改断言。

修改文件：`scripts/e1/analyze_e1_runtime.py`、`scripts/e1/monitor_e1_runtime.py`、`scripts/e2/experiment_metrics.py`、`scripts/e2/test_e2_online_readiness_closeout.py`。

科研边界：`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`、`COVERAGE_REFERENCE=NOT_VERIFIED`、`DATASET_ADMISSION=NOT_GRANTED`、`FORMAL_THESIS_STATISTICS=NOT_AUTHORIZED`。上一轮成功 explorer.log SHA-256=`e4d1ad789587d48521ecdc80bfda88c6dc475231e3edac2f2538c3edaf9d2e0d`。
