# Experiment1 Runtime Linkage Diagnosis

## 结论

`P0_EXPERIMENT1_RUNTIME_LINKAGE=PASS`（直接依赖范围）。首次失败是旧 `/opt/benchmark_ws/install` overlay 提供的 typesupport 库缺少 `TagCh2FrontierBatch`。当前 Explorer 源码 clean overlay 构建后，`nm -D` 可见该消息符号，关键节点和 Exporter 相关二进制 `ldd -r` 未报告 `undefined` 或 `not found`。

## 可复现构建

使用镜像 `autonomous-exploration-benchmark:jazzy-harmonic`，挂载 Algorithm 与 Explorer 源码，只在容器内建立 `/tmp/tag_ch2_p0_clean_overlay_flags`，执行 Debug、`BUILD_TESTING=ON`、Algorithm revision override `44119d09a781e0ee2e6663225909caf3eb1cdc02`、Explorer expected revision `11bf6c2a542d05c924d1902e1e72588f9932ece2` 的 colcon build。未启动 ROS graph、Gazebo、Explorer 或 Action。

## 测试分类

`test_tag_ch2_batch_sampling` PASS。deterministic、two-consecutive、six-consecutive 三项仍 FAIL，原始失败原因是 `INPUT_REFRESH_REQUIRED:FORMAL_MAP_OR_COST_CHANGE` 后测试期望的后续最终输出/身份状态机未达到，而不是动态符号解析；未修改 Currency 或测试断言。它们属于历史 Currency 恢复回归，非 Experiment1 直接 linkage blocker。

宿主机 `rclpy` 缺失，因此 ROS-Python controlled C3 tests 为 `NOT_RUN`；不被包装为 PASS。容器 Debug compile output 未发现 compile command 中的 `-DNDEBUG`；CMake cache 中的 Release 默认字符串不作为 Debug 证据。

当前生产安装空间的历史 stale overlay 不被本报告回填为可用；下一次真实运行必须重新执行 clean deployment identity 和现场加载检查。
