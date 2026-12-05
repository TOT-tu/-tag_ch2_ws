# TAG_CH2-E2-NAVIGATION-STALL-OBSERVABILITY-PREP

## 正式状态

`NAV_STALL_OBSERVABILITY_PREP_OFFLINE_COMPLETE_PENDING_GPT_REVIEW`

本轮仅完成被动观测器、接口审计及隔离合成验证。真实 Bookstore、Gazebo、Nav2 生产节点、Explorer Start、`NavigateToPose` 和 `ComputePathToPose` 均为 0。

## 一、接口审计

Explorer 的 `GoalDispatchRequest` 在 `frontier_explorer_node.cpp:1689-1714` 被复制到 `NavigateToPose::Goal`；Goal UUID 在接受回调后产生，终态日志包含 dispatch 与 UUID。P01 历史日志只保留目标 x/y，因此本轮没有声称旧 P01 具备完整四元数证据。

静态确认的接口包括 `/odom` (`nav_msgs/msg/Odometry`)、`/clock`、`/navigate_to_pose/_action/feedback`、`/navigate_to_pose/_action/status` 及全局/局部 Costmap (`nav_msgs/msg/OccupancyGrid`)。上游速度、Collision Monitor 输入/输出和机器人底盘速度的实际 Topic、Publisher、QoS 未由仓库静态资料确定，均保留 `REQUIRES_RUNTIME_VERIFICATION`。

审计文件：`NAV_STALL_OBSERVABILITY_INTERFACE_AUDIT.md`、`NAV_STALL_TOPIC_BINDING_MATRIX.json`、`NAV_STALL_SOURCE_DATA_GAP_MATRIX.csv`。

## 二、被动观测器

新增 `scripts/e2/nav_stall_observer.py` 及配置 `nav_stall_observer_config_v1.json`。观测器只接收、校验、限频、记录和 Flush，不创建 ActionClient，不发送/取消 Goal，不发布速度，不调用控制服务，不修改参数或 Costmap。

支持：

- 完整 Odometry 位置、四元数、Yaw、Twist、frame 和时间域；非法四元数标记 `INVALID_ORIENTATION`，不伪造零值；
- 独立保存 header stamp、最新 Clock 和接收 monotonic 时间；Clock 倒退标记 `TIME_REGRESSION`；
- Goal Request / UUID pending / Action status / feedback 独立记录；迟到反馈不继承到新 Goal；
- 上游、Collision Monitor 输入/输出分开的速度记录，允许 Twist 与 TwistStamped；
- Costmap 有限快照及 SHA-256；
- `STALL_PROXY`：活动 Goal 且 20 秒仿真时间内净平面位移小于 0.2 m，单 Goal 最多 2 次。该事件明确不等价于 Nav2 Progress Checker 失败；
- 输出上限 100 MiB，Costmap 上限 40 MiB，快照上限 16 次，超限标记截断。

## 三、E1/E2边界

E2 已增加 `--enable-nav-stall-observer` 显式参数并将其写入 episode 请求；E1 已接受该参数并在 preflight 生成 observer 请求记录。默认仍为关闭，旧默认行为回归通过。正式运行阶段的 Observer 进程启动、G5 readiness、G8 清理和真实 Topic 资格检查仍需下一次受控 Jazzy 运行完成；本轮没有扩大真实运行授权。

## 四、合成验证

执行：

```text
python3 -m unittest scripts/e2/test_nav_stall_observer.py
python3 -m unittest scripts/e2/test_nav_stall_observer_ros_transport.py
python3 -m unittest scripts/e2/test_nav_stall_observer_e1_e2_integration.py
```

观测器单元测试 8 项通过；隔离 ROS transport 测试 4 项通过；E1/E2 preflight 集成测试 2 项通过。ROS transport 只使用隔离 Domain 42 的合成 `/synthetic_nav_stall/*` Topic，运行环境为宿主 Humble Python/rclpy，不是 Jazzy 生产运行。

综合既有回归：42 项通过；Python 编译、Shell 语法和 `git diff --check` 通过。完整原始输出保存在证据目录对应 `.log` 文件。

合成输出位于证据目录 `synthetic_observer/`，状态为 `PASS_SYNTHETIC`，记录 60 条输入消息、82 条有效记录、0 丢弃、0 非法，约 46,989 bytes；性能记录的 RTF 开销仍为 `NOT_VERIFIED`。

## 五、Explorer与真实运行边界

`EXPLORER_PRODUCTION_CODE_CHANGED=false`，Explorer SHA 保持 `87e32da84764c55a178aee89950564b0849d0463`，未重建 Explorer。旧 P01 未使用本轮新观测器。

仍未验证：真实 Nav2 Topic Graph、速度链路、真实 Action Feedback、Jazzy 部署身份、真实 RTF 开销及 P01 物理根因。下一步最小运行应先执行 G5 Topic/Publisher/QoS 资格核查，再在不改变导航行为的条件下启动 Observer；不得直接将合成结果当作真实 Bookstore 证据。
