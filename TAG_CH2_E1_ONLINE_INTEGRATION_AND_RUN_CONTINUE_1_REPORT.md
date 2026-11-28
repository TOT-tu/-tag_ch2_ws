# TAG_CH2-E1-ONLINE-INTEGRATION-AND-RUN-CONTINUE-1

状态：`BLOCKED`（生产集成修复和离线回归完成；真实单 episode 在当前授权的环境启动额度内未能进入 Explorer Start）

## 1. 身份与范围

- 算法仓库最终 HEAD：`57b06a63fdf0e48cc61fba88d75642a5b09d686b`
- Explorer 仓库最终 HEAD：`00d0865eba6487a92f157ad43e810bc65a135f5c`
- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`
- 已验证镜像 ID：`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`
- ROS：Jazzy；网络 bridge；`ROS_DOMAIN_ID=215`；`ROS_LOCALHOST_ONLY=0`；共享内存 1 GiB。
- 实际 overlay 中的 `libfrontier_exploration_ros2_node.so` 含 revision 字符串 `00d0865eba6487a92f157ad43e810bc65a135f5c`。

## 2. 本轮源码修复

在线节点将 ROS 回调、Timer 和决策 worker 分离：worker 不再调用 ROS executor 接口；Timer 在 ROS 线程推进 oracle、请求有界清理并在 idle 后汇总结果。请求身份、嵌入候选批次、1-based 选择映射、候选端点和 Explorer 决策身份均进行核对。Explorer 新增 `selected_sequence_index`，并在结果回调中校验 decision identity、source index、端点和清理确认。

运行器增加精确 Nav2 lifecycle 检查、唯一节点检查、请求/结果话题检查，并为 ROS CLI 探针增加 10 秒有界超时，避免 CLI 子进程无限阻塞。

## 3. 离线测试矩阵

| 项目 | 命令/结果 | 状态 |
|---|---|---|
| Debug 构建 | Jazzy Docker，`colcon build --packages-up-to tag_ch2_ros_adapter -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON -DCMAKE_EXPORT_COMPILE_COMMANDS=ON` | PASS |
| Explorer 受影响回归 | `ctest --test-dir <build>/frontier_exploration_ros2 --output-on-failure` | 8/8 PASS |
| ROS adapter E1 相关 | planner action/query/oracle/admission 四项 CTest | 4/4 PASS |
| 其他 adapter | 22/24 PASS；两个既有 C4 first-slot 测试依赖仓库外缺失固定 Problem 文件 | NOT_COMPLETE（非本轮 E1 阻断） |
| Debug 断言 | Debug compile commands 未加入 `NDEBUG` | PASS |

## 4. 真实运行尝试

本轮累计新环境启动 3 次；Explorer Start 请求 0 次；在线 ComputePathToPose 提交 0 次；正式 episode 0 次。

1. 第一次：Nav2 已 active，但运行器早期把 Jazzy 实际输出 `active [3]` 误判为未就绪；在 Explorer 启动前终止，未发送 Start。随后修复 lifecycle 匹配。
2. 第二次：Benchmark 内部 `controller_server/change_state` 超时，最终 `planner_server=unconfigured`、`controller_server=inactive`、`bt_navigator=unconfigured`；未启动 Explorer、未发送 Start。
3. 第三次：Nav2 planner/controller active，Explorer 和在线节点成功启动，日志确认唯一节点及 revision；但运行器中的 `ros2 service type /frontier_explorer/control_exploration` 子进程出现无界挂起并被有界清理，尚未发送 Start。已增加 CLI timeout 修复，但当前任务的环境启动预算已耗尽。

真实证据目录（原始日志在仓库外）：

- `/home/robot/TAG_CH2_E1_ONLINE_INTEGRATION_AND_RUN_CONTINUE_1_20261128`
- `/home/robot/TAG_CH2_E1_ONLINE_INTEGRATION_AND_RUN_CONTINUE_1_20261128_R2`
- `/home/robot/TAG_CH2_E1_ONLINE_INTEGRATION_AND_RUN_CONTINUE_1_20261128_R3`

由于没有发送 Explorer Start，未生成在线决策 audit、候选批次或 Action 结果；不能宣称任何在线选择、Admission、矩阵更新或 LEVEL-1/2/3 证据。

## 5. 未完成与边界

- `ONLINE_SELECTED`/`FALLBACK_SELECTED` 的真实消息闭环未验证。
- 真实 ComputePathToPose、Admission、C_work 和最终 DP 未验证。
- `SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`、`DATASET_ADMISSION=NOT_GRANTED`、`FORMAL_THESIS_STATISTICS=NOT_AUTHORIZED` 保持不变。
- 需要新的明确运行授权和新的环境启动预算后，才能继续真实 episode；不应自动重试。

本报告不把离线测试或节点启动成功当作在线算法验收。
