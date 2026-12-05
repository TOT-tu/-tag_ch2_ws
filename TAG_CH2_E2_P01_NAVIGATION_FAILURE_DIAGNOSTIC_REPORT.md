# TAG_CH2-E2-P01-NAVIGATION-FAILURE-ROOT-CAUSE-DIAGNOSTIC

## 状态

`P01_NAVIGATION_FAILURE_DIAGNOSTIC_COMPLETE_PENDING_GPT_REVIEW`

本轮只读取 P01 原始归档，实施 Original 模式清理分类的最小修复，并执行离线测试；没有启动 Docker、Bookstore、Gazebo、Nav2、Explorer 或任何 Action。

## 1. P01 运行事实

P01 运行源码身份为算法 `fc51fd52718491e12b1fa45e21930020af087b25`、Explorer `87e32da84764c55a178aee89950564b0849d0463`，场景为 Bookstore，Original MRTSP，单次 episode。Benchmark/Explorer Start 各 1 次，自动重试 0 次，`NavigateToPose` 提交 8 次，TAG_CH2 `ComputePathToPose` 为 0。原始证据保持不变。

Explorer 日志逐行解析得到：dispatch 1–5 为 terminal status 4；dispatch 6、7 为 status 6/error 105；dispatch 8 在外部 Stop 时为 status 5。第 6 个目标从接受到终态约 431.452 s，第 7 个约 420.164 s，第 8 个约 276.994 s（均为日志墙钟时间差）。Stop 触发原因为 `TIME_LIMIT_REACHED`。

## 2. 第 6—8 次异常时间线

第 6 次第一次 `Failed to make progress` 出现在墙钟 `1796474384.534603`，距离该目标接受约 45.546 s；之后共观察到 14 次 progress failure，最终 status 6/error 105。第 7 次观察到 14 次，最终 status 6/error 105。第 8 次观察到 9 次，外部 Stop 前仍有 FollowPath 重新进入，最终被取消为 status 5。上述计数来自 `benchmark.log` 原始行，不是沿用历史摘要。

第 6—8 次目标坐标分别为 `(4.76,11.46)`、`(5.76,10.61)`、`(5.41,10.41)`；它们数值上相近，但没有 frontier cluster ID、地图快照或完整位姿，因此不能证明属于同一障碍区域或同一前沿簇。

## 3. Nav2 控制与恢复

运行日志直接确认：

- Progress Checker 类型为 `nav2_controller::SimpleProgressChecker`；
- Goal Checker 类型为 `nav2_controller::SimpleGoalChecker`；
- FollowPath 控制器为 `nav2_mppi_controller::MPPIController`；
- 每次 progress failure 后出现 optimizer reset 和 FollowPath abort；随后继续出现新的 controller goal；
- 观察到 Spin 5 次、Wait 4 次、Backup 3 次，以及 costmap clear 请求 28 次（按日志墙钟区间归属）。

日志没有保留 numeric `required_movement_radius`、`movement_time_allowance`、Goal Checker 容差、MPPI 完整参数或完整 BT retry trace。因此只能报告 `OBSERVED_RECOVERY_EVENTS`，不能把这些消息数宣称为完整 BT 重试次数。恢复动作确实消耗了大量墙钟时间，但没有证据证明哪一次恢复恢复了有效位移。

Collision Monitor 在运行后段出现 approach/normal transitions；关闭阶段另有 `scan_link -> base_footprint` future extrapolation 和 exit code -11。该错误发生在 Stop 后的生命周期清理阶段，分类为 `SHUTDOWN_ANOMALY`，没有证据证明它先于或导致第 6 次失败。

## 4. 机器人运动与仿真性能

`episode_timeseries.csv` 只有累计里程、仿真时间和相对墙钟时间，没有 x/y/yaw 序列。全序列累计里程从近零增至约 25.8248 m；仿真时间从 21.21 s 到 866.55 s，墙钟从 1.100 s 到 1205.900 s，整体 RTF 约 `0.7016`。因此可以确认机器人/里程计观测有累计运动，但不能由累计里程反推出净位移、是否原地旋转、是否接近目标或物理卡住。

以累计里程差计算的观测平均速度仅用于诊断，不是控制指令速度。低增量区间在 0.0001、0.001 m/s 阈值下最长约 191.1 s（仿真时间 667.36–858.46 s）；0.01 m/s 阈值下最长约 481.42 s。该结论对阈值敏感，不能单独证明物理停滞。由于 dispatch 墙钟与 collector 相对墙钟没有可靠锚点，逐目标仿真时长标记 `NOT_ALIGNED`，没有伪造仿真时间位置。

## 5. 根因判断

最强的直接证据是：第 6—8 次均反复触发 Nav2 `Failed to make progress`，并进入 FollowPath abort/recovery 循环；这是确认的直接故障，不是物理根因。最有证据支持的上游解释是局部控制未产生足够的净进展，且低 RTF 放大了恢复循环的墙钟消耗。目标不可达、Goal Checker 未满足、Collision Monitor 限制、局部 Costmap/障碍、相邻前沿重复选择和 Nav2 配置不匹配仍未被当前数据排除。

尤其不能作出以下未经证实的结论：第 6 目标一定被墙挡住；机器人一定没有移动；第 6—8 一定是同一前沿簇；Goal yaw 一定错误；关闭阶段 TF 错误导致了运行期导航失败。

完整逐假设矩阵位于证据仓库 `P01_ROOT_CAUSE_EVIDENCE_MATRIX.csv`。空间诊断为 `SPATIAL_DIAGNOSTIC=NOT_VERIFIED`，因为没有地图、Costmap、Footprint、路径或位姿快照。

## 6. Original Oracle 清理分类修复

原缺陷是 cleanup 先看到通用 `decision_navigation_closure_summary.json`，即使 `SKIP_TAG_CH2=true` 且 `decisions=[]`，也会进入 TAG_CH2 Oracle 判定并输出 `UNCONFIRMED`。本轮将模式判断前移：Original 直接输出 `oracle_cleanup=NOT_APPLICABLE`；TAG_CH2 仍保留原有 `CONFIRMED`、`UNCONFIRMED` 和缺失证据 `NOT_VERIFIED` 分支。Explorer/Benchmark/Collector/Control Session 的清理检查未跳过。

历史 P01 的 `process_cleanup_summary.txt`、`episode_metric_admission.json` 和 `P01_RUN_SUMMARY.json` 未修改。新增 `P01_ORACLE_CLEANUP_REINTERPRETATION.json` 只记录解释，不改写历史结果或把 P01 改成成功。

## 7. 测试

实现测试 SHA：`9636f667ad01cfd88192aa5e2ef1b0647181d715`。

实际执行：

```text
python3 -m unittest scripts/e2/test_diagnose_p01_navigation.py scripts/e1/test_runner_exit_diagnostics.py scripts/e2/test_e2_online_readiness_closeout.py scripts/e2/test_metric_admission.py scripts/e1/test_runtime_guards.py scripts/e2/test_three_mode_pilot_contract.py
bash -n scripts/e1/run_e1_online.sh
python3 -m py_compile scripts/e2/diagnose_p01_navigation.py scripts/e2/test_diagnose_p01_navigation.py
git diff --check
```

结果：41 tests PASS，Shell 语法检查 PASS，Python 编译检查 PASS，diff 检查 PASS。诊断脚本对相同 P01 输入重复生成相同 dispatch/故障计数；缺失 yaw、位姿和 TF 不被伪造。Original cleanup 三种输入（closure 存在、缺失、格式异常）均为 `NOT_APPLICABLE`；TAG_CH2 的确认、未确认和证据缺失分支分别保持 `CONFIRMED`、`UNCONFIRMED`、`NOT_VERIFIED`。

## 8. 交付与边界

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`。正式离线入口和测试脚本均纳入算法仓库 Git；P01 原始 ROS 日志仍在独立证据仓库。Explorer 仓库只读，没有修改。

证据目录：`/home/robot/TAG_CH2_E2_RUNTIME_RECOVERY_AND_FULL_EXPLORATION_20261130_EVIDENCE_REPO/p01_navigation_failure_root_cause_diagnostic_20261205/`

本轮没有产生可靠 PNG 诊断图，因没有完整轨迹和仿真时间锚点；对应状态为 `NOT_GENERATED_INSUFFICIENT_EVIDENCE`，没有伪造空间图或时间标记图。

## 9. 下一步建议

优先路线是维持三模式共同的算法和 Nav2 配置，申请一次独立、受控、仅增加观测的诊断运行：按实际部署先核对 topic，再有限记录 `/odom`、`/tf`、`/tf_static`、`/cmd_vel`、`/map`、global/local costmap、NavigateToPose goal/feedback/result、planner path 以及 Progress/Goal Checker 状态。该路线不改变三模式公平性。统一修改 Explorer 失败抑制或 Nav2 checker 属于 `PROPOSED_NOT_IMPLEMENTED`，需先冻结合同并另行授权。

P01 不可用于完整 episode 时间/距离统计，不能作为数据集准入依据；当前不授予 P01 重试、P02/P03 或论文正式统计权限，等待 GPT 审查。
