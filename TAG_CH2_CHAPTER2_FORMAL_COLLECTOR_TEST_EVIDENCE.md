# TAG_CH2 第二章 Collector 测试证据

任务：`TAG_CH2-CH2-COVERAGE-REFERENCE-AND-REAL-CALIBRATION-PILOT`；测试源码 Algorithm `b522dbb0f48bebe1c75eba7fd97ee79c6085cfac`、Explorer `11bf6c2a542d05c924d1902e1e72588f9932ece2`。合成测试仅证明实现行为，真实 Bookstore 证据另见 Pilot 报告。

|范围|命令/证据|实际结果|类型|
|---|---|---|---|
|T1–T15，完整数据、异常、TF、配准、覆盖率、模式隔离|`python3 -m unittest scripts.e2.test_ch2_calibration -v`|15/15 PASS；生产 `Collector.close()` 被 T8/T9 实际调用|SYNTHETIC_TEST|
|受影响 Python 回归|`PYTHONPATH=scripts/e2:scripts/e1:. python3 -m unittest scripts.e2.test_ch2_formal_preflight scripts.e2.test_experiment_metrics scripts.e2.test_monitor_regression scripts.e1.test_runner_exit_diagnostics -q`|37/37 PASS|SYNTHETIC_TEST|
|Jazzy Debug 构建|`/home/robot/TAG_CH2_CH2_CALIBRATION_20261212_DEPLOYMENT/build_attempt_02.log`、`build_identity_refresh.log`|构建 PASS；两个 CMakeCache 为 Debug；Algorithm 嵌入 SHA 与 Manifest 一致|BUILD|
|Jazzy CTest|`/home/robot/TAG_CH2_CH2_CALIBRATION_20261212_DEPLOYMENT/affected_ctest.log`|249 项中 247 PASS、2 项因旧 C4 夹具目录未挂载失败；只读挂载后原两项 2/2 PASS，见 `fixture_ctest_recovery.log`|SYNTHETIC_TEST|
|真实 rclpy Node 合成消息|`/home/robot/TAG_CH2_CH2_CALIBRATION_20261212_DEPLOYMENT/collector_ros_smoke.log`、`collector_ros_smoke/metrics`|Collector Ready 中 map/TF=true；5 张原始地图关闭后可恢复，artifact PASS|ROS_NODE_SYNTHETIC_INPUT|
|无 Gazebo 生产链预检|`/home/robot/TAG_CH2_CH2_CALIBRATION_20261212_PREFLIGHT_79020`|Capture→E2→E1、Docker/Manifest/静态配置、清理 PASS；Benchmark/Start/Action=0|PRODUCTION_PREFLIGHT|

构建首次命令将 `--log-base` 放在 `build` 子命令后，被 colcon 在编译前拒绝；按实际错误调整后构建成功。CTest 初次失败是隔离容器缺少历史 C4 原件，宿主原件存在，挂载只读后原两项通过；未更改被测算法或测试断言。完整原始构建和测试日志保留仓库外。正式 Bookstore 的数据资格必须以本轮真实 Episode 结果判断。
