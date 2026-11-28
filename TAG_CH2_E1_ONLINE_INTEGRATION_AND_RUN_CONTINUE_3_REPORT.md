# TAG_CH2-E1-ONLINE-INTEGRATION-AND-RUN-CONTINUE-3

## 状态

`INCOMPLETE（真实运行在 Explorer Start 前被服务发现阻断，未达到三次闭环）`

本阶段仅使用一次 Bookstore 启动，未自动重试；未进入 E2/D1/D2。

## 实现与静态回归

- 在线节点增加了冻结候选到请求序列的身份映射、未确认清理后的安全阻断、跨决策查询预算（45）以及决策 trace 审计文件。
- Explorer 增加了决策请求上限（15）和 NavigateToPose 提交上限（10）。
- Jazzy Debug 构建（`BUILD_TESTING=ON`，`NDEBUG` 未定义）成功。
- `tag_ch2_ros_adapter` 定向 CTest：5/5 PASS。
- `frontier_exploration_ros2` 定向 CTest：2/2 PASS。测试在本轮安装 overlay 上执行，已 source overlay；此前未 source overlay 的动态库错误不作为源码失败。

## 真实运行身份

- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`（已验证 Jazzy 镜像）。
- Explorer 源码及编译身份：`f3675a7966b5fe4dd739c012ee49ed49d961b6b3`。
- 算法提交：`9300764`（完整 SHA 在 Git 记录中）。
- 独立 overlay：`/home/robot/tag_ch2_e1_continue3_overlay`，仅用于本轮容器运行，未纳入 Git。

## 真实运行结果

证据目录：`/home/robot/TAG_CH2_E1_ONLINE_INTEGRATION_AND_RUN_CONTINUE_3_20261128_R1`。

Bookstore/Nav2 日志显示 planner、controller、bt_navigator 等 lifecycle 节点进入 active。Explorer 日志显示：

```text
Control service ready: '/control_exploration'
Explorer is in cold idle...
TAG_CH2 candidate export enabled ... source_revision='f3675a7966b5fe4dd739c012ee49ed49d961b6b3'
```

但 `frontier_exploration_ctl start` 的实际输出为：

```text
Waiting for control service discovery on 'control_exploration'...
Service 'control_exploration' is not available after waiting for discovery.
```

因此：

| 项目 | 实际结果 |
|---|---|
| Bookstore 启动 | 1 次 |
| Explorer Start 送达 | 0 |
| 正式候选批次 | 0 |
| TAG_CH2 决策请求 | 0 |
| ComputePathToPose | 0 |
| NavigateToPose | 0 |
| 三次连续闭环 | 未满足 |

控制客户端无法发现服务是本次阻断；Explorer 进程本身记录了服务 ready，现有日志不足以确定 DDS graph 层面的具体原因，故不推测为源码算法缺陷。另，本次启动命令中曾传入缩写的 `required_source_revision`，与运行 Explorer 日志中的完整 revision 不一致；由于 Start 未送达，没有候选或决策结果受到该参数影响。后续正式重跑前必须使用完整 revision 字符串。

## 证据边界

- 本轮没有生成 decision JSON、query trace、cost update trace、selection trace 或 Admission 记录。
- `runtime_summary.json` 是由上述原始日志派生的最小统计，不替代原始证据。
- 真实 ROS/Nav2 在线闭环：`NOT_VERIFIED`。
- CONTINUE-2 的超预算运行仍保持历史 `INCOMPLETE`，未被本轮重新标记为有效。

## 剩余工作

需要在新的、明确授权的运行中解决同一容器内 `/control_exploration` 服务发现问题，使用完整 Explorer revision，并重新取得最多三次连续闭环；在此之前不得标记 `COMPLETE`。
