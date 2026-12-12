# TAG_CH2-CH2-COVERAGE-REFERENCE-AND-REAL-CALIBRATION-PILOT 验收矩阵

运行 Algorithm `b522dbb0f48bebe1c75eba7fd97ee79c6085cfac`，Explorer `11bf6c2a542d05c924d1902e1e72588f9932ece2`。PASS 表示检测/记录行为通过；真实配准资格仍为 NOT_VERIFIED。专项命令：`python3 -m unittest scripts.e2.test_ch2_calibration -v`，15/15 PASS。原件见测试报告与 79021 证据目录。

|要求|生产入口/实现|实际断言或状态变化|证据范围|状态|
|---|---|---|---|---|
|A1–A5|`bookstore_coverage_reference_v2.py → generate()`|世界/足迹/S1 SHA、墙窗门闭合；V1=39,522，V2 环境=59,221；差异、预设±0.03m敏感性；Mesh 限制显式保留|静态世界、运行前冻结|PASS（资格 LIMITED）|
|T1|`Collector.on_map → BoundedArtifactRecorder.flush → restore_map`|合成数据逐字节复原；79021 六张真实图独立复读|合成+真实|PASS|
|T2|`map_record`/`on_map`|宽高0、数据长度错明确拒绝，不能 Ready|合成|PASS|
|T3|`map_record`|origin 位置、姿态与原始数据保留|合成|PASS|
|T4|`start_transform/structural_residuals`、`registration_gate`|已知旋转平移通过、反射拒绝；79021 超限不获得资格|合成+真实负面|PASS（真实资格 NOT_VERIFIED）|
|T5|`map_record`|错误 Frame 触发 `MAP_FRAME_OR_STAMP_INVALID`|合成|PASS|
|T6|`tf_pair_status/start_transform`|缺失/过期 TF 不合格；真实六图 TF PASS|合成+真实|PASS|
|T7|`read_gazebo_entity_pose.py`，E1 Start 前调用|缺位姿主题输出 `GAZEBO_ENTITY_POSE_NOT_VERIFIED`；真实 `mogi_bot` 与 S1 一致|合成负例+真实|PASS|
|T8|`Collector.close → BoundedArtifactRecorder.flush`|正常边界 Flush 文件与状态；实际 rclpy Node smoke 和 79021 通过|合成 ROS Node+真实|PASS|
|T9|同一 `Collector.close`|事件缺失输出 `NOT_VERIFIED` 和 missing_snapshots，不填0覆盖率|合成异常|PASS|
|T10|`coverage` + 固定 V2 mask|全已知合成地图覆盖率1、分母59,221；真实资格失败时认证值null|合成+真实负面|PASS|
|T11|`coverage`|错误占据、未知和地图外单列|合成|PASS|
|T12|`validate_ch2_formal_bookstore`|Heuristic Bq0/Lightweight off，Ours Bq3/Lightweight on|生产配置|PASS|
|T13|`run_e2_experiment.sh` 校准资格|错误算法或 Endgame active 拒绝；正确配置通过 79020 预检|合成负例+预检|PASS|
|T14|正式 `run_ch2_formal_bookstore.sh`|真实 V1 LIMITED 触发 `FORMAL_REFERENCE_NOT_ADMITTED`；隔离夹具只触达下游 `FORMAL_EVIDENCE_GATE_NOT_IMPLEMENTED`|生产负例+下游隔离|PASS（正式资格拒绝）|
|T15|`--calibration → Capture→E2→E1`|请求 `CALIBRATION_ONLY/NOT_ADMITTED`；79020 无 Start，79021 一次 Start 与闭合|预检+真实|PASS|
|B|真实 `collect_episode_metrics.py`|六图、数字 TF、Gazebo 位姿、身份、SHA、资源与可信 Flush|79021|PASS|
|C|`evaluate_ch2_calibration_map.py`|固定变换/四区0.10m门禁；真实 p95=0.63749m，认证覆盖null|真实负面|PASS（失败识别）；资格 NOT_VERIFIED|
|J|Jazzy Debug colcon/CTest、实际 rclpy Node|构建通过；249 项初次247通过、旧C4夹具缺挂载2项；只读补挂载后2/2通过；Collector smoke通过|冻结源码|PASS|
|G0–G5|79020、79021 生产入口|镜像/X11/RMW/身份/稳定Readiness/Collector/TF/参数/Gazebo位姿|真实ROS|PASS|
|G6–G8|79021 唯一 Start/Stop/Cleanup|前沿耗尽→返航成功→应用Stop/IDLE→Oracle/进程/容器清理|真实ROS|PASS|
|D|报告/JSON/证据索引/Git/Release|显式依赖纳入Git；原件archive SHA和远端最终图内容回读|私有 Release `ch2-calibration-bookstore-79021`，本轮文件显式暂存|PASS|

本合同允许校准失败分类作为一次完成的诊断结果；参考区正式认证、真实配准 PASS、正式对照实验准入均未获得。
