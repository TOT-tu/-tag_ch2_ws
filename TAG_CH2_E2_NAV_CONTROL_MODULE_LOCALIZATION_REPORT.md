# TAG_CH2-E2-NAV-CONTROL-MODULE-ROOT-CAUSE-LOCALIZATION

状态：`COMPLETE_PENDING_GPT_REVIEW`

本轮完全离线；Bookstore、Gazebo、Explorer Start、ComputePathToPose、NavigateToPose 均为0。

## 原始证据

Goal5完整窗口、benchmark/frontier日志、配置身份和SHA清单已上传至证据仓库目录 `nav_control_module_root_cause_localization_20261206/`。Nav2实际运行时参数转储、Goal5目标请求含yaw、完整BT轨迹和每条Twist的Publisher身份在原始运行中未保留，均标记 `NOT_AVAILABLE`；不能用源码默认值冒充运行时值。

## 模块定位

Goal5在69.25 s进入执行，161.46 s首次成功。79–156.91 s期间odom位置几乎不变；`/cmd_vel_nav`绝大多数近零，`/cmd_vel_smoothed`为零，`/cmd_vel`稀疏或无记录。四次 `Failed to make progress`（benchmark.log 原始行579、618、659、698）均在Goal5窗口内，伴随 controller optimizer reset、follow_path abort 和costmap clear。最后一次之后 `spin` 明确成功，随后恢复运动并到达目标。

| 模块 | 结论 | 证据等级 |
|---|---|---|
| Progress Checker | 检测到真实运动不足；不是直接运动执行器 | OBSERVED（检测环节） |
| MPPI/Controller | 有效命令缺失的最早可观测区段在controller输出侧；不能证明MPPI实现故障，因Topic存在多Publisher且无输入/来源追踪 | SUPPORTED_SYMPTOM |
| Velocity Smoother | 输出为零与上游近零相容；没有持续非零输入被异常抑制的证据 | SUPPORTED_AS_DOWNSTREAM_CONSISTENT |
| Collision Monitor | 配置了FootprintApproach，但`/cmd_vel`缺记录不能等价为持续拦截；无zone状态/Publisher身份 | NOT_VERIFIED |
| ros_gz_bridge/机器人 | 运动停滞与最终速度/odom同步变化，但没有桥接交付和执行内部证据 | NOT_VERIFIED |
| Goal Checker | SimpleGoalChecker类型已确认；目标yaw、xy/yaw容差和共同坐标系目标姿态缺失，不能判断位置/朝向是否满足 | NOT_VERIFIED |
| BT Recovery | 进度失败后的clear/retry及最后spin由日志确认；Feedback 1→3存在采样缺口 | SUPPORTED |

Progress Checker 是检测环节而非直接运动原因。当前最高结论为 `L2_CONTROL_CHAIN_NARROWED`，最终分类 `ROOT_CAUSE_NOT_VERIFIED`。不建议据此修改共同Nav2配置。

## P01对照

P01同样有 `Failed to make progress`、controller reset 和恢复，但第6/7次最终ABORTED，第8次CANCELED；P01缺少等价Goal5级别的x/y/yaw和三通道速度证据。因此只能确认症状/调度机制相似，不能确认共同物理根因。

## 最小剩余证据

若未来获批只读观测，最有区分度的是：运行时参数dump（Progress/Goal Checker、MPPI、Smoother、Collision Monitor）、Goal5完整NavigateToPose请求及目标yaw、完整BT事件/恢复UUID，以及带Publisher身份的速度链记录。当前不自动执行这些观测。

审查包：`/home/robot/TAG_CH2_NAV_CONTROL_MODULE_REVIEW_20261206/TAG_CH2_NAV_CONTROL_MODULE_REVIEW_BUNDLE_20261206.zip`，SHA-256：`47e3cd2372f8f7cb9ab803098eebbdb9acc82b07d27479c85d87d08cfb6ed1f5`。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`。本轮仅提交报告/结构化结果；生产源码未修改。
