# TAG_CH2-E2-GOAL5-RECOVERY-FORENSIC-ANALYSIS

状态：`COMPLETE_PENDING_GPT_REVIEW`

本任务只读取并分析 `RUN-20261206-BOUNDED-NAV-DIAGNOSTIC-01` 已有原始证据；Bookstore、Gazebo、Explorer Start、ComputePathToPose 和 NavigateToPose 新调用均为 0。

## Goal5时间线

重点 UUID：`77498e928fae9b2b3e4f9d08d9c078b9`。首次 `EXECUTING=69.25 s`，首次 `SUCCEEDED=161.46 s`，持续 `92.21 s`；之后收到的重复 SUCCEEDED 不用于持续时间。Feedback 在 96.62 s、116.62 s、136.80 s、156.91 s 分别观察到恢复计数 1、3、4、5；1→3 表示采样之间至少发生两次计数变化，不能伪造为两个精确事件。约 76.4 s 后剩余距离约 0.18 m，约 159.27 s 后下降至 0，161.46 s 成功。

完整事件表：`/home/robot/TAG_CH2_GOAL5_FORENSIC_EXPORT_20261206/goal5_event_timeline.csv`。

## Nav2异常

`benchmark.log` 在Goal5活动窗口内实际出现4次 `Failed to make progress`（原始行579、618、659、698），每次紧接 optimizer reset、follow_path abort 和costmap clear。最后一次之后记录 `Running spin`、`spin completed successfully`，随后Goal5在161.46 s成功。不能把日志中其他目标或启动阶段消息归入Goal5。

## 控制与运动

使用 `/clock` 与 `receive_monotonic_ns` 的分段线性近似，仅用于时间窗口归属；Twist无Header，不声称发送时刻同步。69–79 s期间三通道及odom均有明显运动。79–156.91 s期间：`/cmd_vel_nav` 非零比例约0.9–1.6%，`/cmd_vel_smoothed` 为0，`/cmd_vel`只有稀疏/无记录，odom位置在各恢复窗口保持不变；这支持“长时间实际运动很少且下游输出受限”的机制线索，但由于同一Topic存在多个Publisher，不能单独归因于Collision Monitor。156.91–161.46 s出现短时非零控制、约(-0.035,-0.126)m位移和yaw变化，随后到达目标。

恢复类型：只有最后一次由原始日志明确为spin；其余恢复类型为 `RECOVERY_TYPE_NOT_VERIFIED`。Feedback计数达到5并不等于可从计数推导5种动作。

## P01对照与结论

P01原始/摘要资料确认第6、7次ABORTED、第8次CANCELED并有反复 `Failed to make progress`；其位姿数据只有累计里程，缺少x/y/yaw。Goal5与P01共同具有进度失败→恢复→重新计算路径，但Goal5最终成功且有完整动态控制与odom证据，不能据此断言共同物理根因。Goal checker/progress checker数值参数及完整BT轨迹均未保留。

结论等级：`L2 MECHANISM_NARROWED`；最终分类：`ROOT_CAUSE_NOT_VERIFIED`。不建议仅据本次离线取证修改共同Nav2配置；进入三模式Pilot前应由GPT审查本数据包及参数证据。

## 证据与Git

原始文件来源、大小、SHA-256及筛选范围见：`/home/robot/TAG_CH2_GOAL5_FORENSIC_EXPORT_20261206/source_manifest.json`。GPT审查ZIP：`/home/robot/TAG_CH2_GOAL5_FORENSIC_EXPORT_20261206/TAG_CH2_GOAL5_FORENSIC_REVIEW_BUNDLE_20261206.zip`。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`（取证脚本和报告属于本阶段证据；原始ROS日志仍按规范保留在证据仓库外/原目录，不进入生产调用链）。
