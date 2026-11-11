# TAG_CH2-TEST-EVIDENCE-VERIFY 报告

## 结论

D-Fix-2 的离线测试断言有效性证据已补齐。本轮没有修改算法、测试逻辑或探索器源码；所有验证均在项目规定的 Jazzy 容器和新的 `/tmp` Debug 工作区中完成。

## 环境与源码

- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`，ID `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。
- ROS：`ROS_DISTRO=jazzy`。
- 算法仓库：`4465aa479a54c1e601db952454cd221af7096412`。
- 探索器仓库：`43c2d60b926190d615670d38f7d765124f42b037`。
- Debug 工作区：`/tmp/tag_ch2_test_evidence_debug_ws`；两个源码仓库均以只读挂载提供，探索器包在该隔离工作区中构建，未使用镜像陈旧消息接口或覆盖 `/opt/benchmark_ws`。

## Debug 与断言检查

实际构建使用：

```bash
colcon --log-base "$ws/log" build --executor sequential \
  --packages-up-to tag_ch2_ros_adapter \
  --build-base "$ws/build" --install-base "$ws/install" \
  --cmake-args -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON \
    -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
```

实际检查结果：

- `tag_ch2_path_refinement` 与 `tag_ch2_ros_adapter` 的 `CMakeCache.txt` 都为 `CMAKE_BUILD_TYPE:STRING=Debug`。
- 两个本次 Debug `compile_commands.json` 都已生成；`decision_cycle`、`query_selection`、`online_decision`、`competition`、`online_admission` 五个测试源均出现在对应编译数据库。
- 对两个编译数据库检查 `-DNDEBUG` 与 `/DNDEBUG`，均未发现定义；没有发现其他用于禁用 C++ `assert()` 的选项。
- 检查并执行的是 `/tmp/tag_ch2_test_evidence_debug_ws/build/...` 下的本次 Debug 测试二进制，而非旧 Release 产物。

## 实际回归结果

证据等级：`SYNTHETIC_TEST`。

- `ctest --test-dir .../build/tag_ch2_path_refinement --output-on-failure`：14/14 通过。
- `ctest --test-dir .../build/tag_ch2_ros_adapter --output-on-failure`：5/5 通过。
- 三个包 `frontier_exploration_ros2`、`tag_ch2_path_refinement`、`tag_ch2_ros_adapter` 均成功完成 Debug 构建。

未发现新的源码阻断性问题。构建中保留既有测试源码 warning，但无构建或测试失败。

## 验收边界

在断言有效的 Debug 配置下，D-Fix-2 现具备最终**离线**验收所需的构建与测试证据。真实 ROS 话题、Nav2 Action、`NavigateToPose`、bookstore 仿真和论文实验均未执行，继续标记为 `NOT_VERIFIED`。本轮未更新真实 ROS 相关开放问题，也未进入 D-Fix-3。
