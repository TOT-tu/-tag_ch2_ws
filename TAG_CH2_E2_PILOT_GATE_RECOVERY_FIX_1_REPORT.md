# TAG_CH2-E2-PILOT-GATE-RECOVERY-FIX-1

## 状态

`PARTIAL_READY`

## T1：生产 Episode 完成状态

修复了 `monitor_e1_runtime.py` 的最终状态覆盖问题。`EXPERIMENT_MODE` 现在只有在分析器确认同一会话 Start、自然无前沿结束、返航目标及同一 UUID 的 terminal status=4 时，才输出 `FRONTIER_EXHAUSTED`、`episode_complete=true`、`termination_confidence=CONFIRMED`。`E1_VALIDATION_MODE` 保留 `ACCEPTANCE_TARGET`，并单独输出 `validation_target_met`。

新增测试直接读取最终 `runtime_stop_trigger.json`。11 月 30 日真实日志回放确认完整 Episode；删除返航成功事件或混合无关返航事件均不会判定完整。

## T2：指标来源

时间和里程差分继续只接受同一 Episode、仿真时钟域、有限且非下降边界，并拒绝缺失采样、NaN/Inf、时间域不一致及 Episode 身份不匹配。缺失时输出 `NOT_MEASURED` 和原因。

## T3/T4：真实环境

合法域号运行前已核对历史成功环境并使用 `ROS_DOMAIN_ID=221`、`ROS_LOCALHOST_ONLY=0`、bridge 网络和既定 Jazzy 镜像；未出现此前 `233` 的 Fast DDS 域号错误。

本次唯一有效 Bookstore 启动未生成 `environment_readiness.json`，在 runner readiness 前置阶段结束并触发清理；Benchmark 日志显示 RViz 进程退出码 `-11`。由于没有完整 readiness 原件，不能据此声称 TF 已恢复或参数已回读。上一轮有效失败原件仍显示 `TF_ODOM_TO_BASE_MISSING`、`TF_MAP_TO_BASE_MISSING`，TF 根因保持 `NOT_DETERMINED`。

```text
ORIGINAL_PARAMETER_READBACK=NOT_VERIFIED
ORIGINAL_G5=NOT_VERIFIED
TF_ROOT_CAUSE=NOT_DETERMINED
```

Explorer Start、ComputePathToPose、NavigateToPose 均为 0；容器和进程已清理。依据预算不再重启。

## T5：回归

`test_e2_online_readiness_closeout` 9/9、`test_e2_readiness` 2/2、`test_experiment_metrics` 3/3、`test_monitor_regression` 1/1 均通过。历史两项 C4 CTest 的仓库外 fixture 缺失问题继续保留，未修改断言。

修改文件：`scripts/e1/monitor_e1_runtime.py`、`scripts/e2/test_e2_online_readiness_closeout.py`。

算法提交：`b47a0d2ac93110252c27aada610d07225abddc17`；报告提交另行记录。Explorer 保持 `7cbfeb61e448bb085af2dd8f31dc418bbe0f28e1`。

科研边界：`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`、`COVERAGE_REFERENCE=NOT_VERIFIED`、`DATASET_ADMISSION=NOT_GRANTED`、`FORMAL_THESIS_STATISTICS=NOT_AUTHORIZED`。
