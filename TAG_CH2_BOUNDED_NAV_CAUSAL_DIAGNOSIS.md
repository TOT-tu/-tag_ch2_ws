# Bounded Nav causal diagnosis

运行：`RUN-20261206-BOUNDED-NAV-DIAGNOSTIC-01`。本文件是 `REAL_ROS_VERIFIED` 的诊断摘要，不是正式科研结果。

## 事件与动作

8 个唯一 Goal UUID 均有 `EXECUTING` 记录；前 7 个终态为 `SUCCEEDED`，最后一个在应用层 Stop 后为 `CANCELED`。每个 UUID 的状态和反馈原件位于证据目录 `navigate_status.jsonl` / `navigate_feedback.jsonl`。本轮 `navigate_submission_count=8`，没有第9次提交；TAG_CH2 规划提交为0。

## 三通道与位姿

Observer 实际接收 `/cmd_vel_nav` 1477 条、`/cmd_vel_smoothed` 1910 条、`/cmd_vel` 833 条，三者均包含非零线速度样本；`/odom` 1272 条，`/clock` 306 条。Twist 使用接收单调时间，Clock 作为仿真时间锚点；不同Topic没有按记录序号强行同步。Observer `dropped_count=0`、`truncated=false`、flush/shutdown 均确认。

## P01 停滞判定

`STALL_NOT_REPRODUCED`。本次没有出现可由日志和控制链共同确认的 P01 停滞终态。样本显示控制器、平滑器和最终输出均曾产生非零线速度，且里程计持续更新，因此不能归因于“控制器始终无命令”“smoother 始终截断”或“collision monitor 始终置零”。

不能从本次样本排除短时局部限速、多个Publisher在同一Topic上的来源竞争、目标/恢复时序或环境瞬态影响；这些均需要单独授权的后续实验，当前不进行。最后一个 CANCELED 与 Stop 时间线一致，不作为导航物理故障证据。

## 清理

Explorer Stop 返回 accepted，随后 `idle_after_stop` 确认；Observer flush/shutdown、Metrics、Explorer、Benchmark 进程清理均确认，容器使用 `--rm` 退出。原始退出码、清理和时间线见证据目录。
