# TAG_CH2-E2-NAV-OBSERVER-MINIMAL-RUNTIME-FIX

## 状态

`NAV_OBSERVER_MINIMAL_RUNTIME_FIX_COMPLETE_PENDING_GPT_REVIEW`

本轮未启动 Bookstore/Gazebo/Nav2/Explorer，未发送任何 NavigateToPose 或 ComputePathToPose。

## 一、G8 清理

修复前错误读取 `$OUTPUT_DIRECTORY/observer_*.json`；现在统一读取 `$OUTPUT_DIRECTORY/nav_diagnostic/observer_*.json`。Observer 清理状态由生产 helper `scripts/e1/observer_cleanup_status.py` 计算，并只写一次：

- `cleanup_nav_stall_observer_process`
- `nav_stall_observer_flush`
- `cleanup_nav_stall_observer`

进程残留、Shutdown 缺失/损坏、PID 不匹配、Flush=false 或 run/episode 身份不匹配均得到 `CLEANUP_UNCONFIRMED`。Costmap 部分截断不会覆盖已确认的进程和 Flush 状态。

## 二、活动 Goal

`GoalStatusArray` 中的非空 Goal UUID 在 `ACCEPTED/EXECUTING/CANCELING` 时由生产 `observe_status()` 建立活动窗口，dispatch ID、goal kind 和 pose 保持未知，不做猜测。终态加入有界终态集合并关闭窗口；重复状态、迟到状态和迟到反馈不会复活 Goal 或影响其他 UUID。首次状态和状态来源均保留在记录中。

## 三、Costmap

生产 ROS 回调只更新一个最新有效 Costmap 缓存，不再逐消息落盘。首次活动 Goal 保存 `GOAL_ACTIVE` 快照，首次 `STALL_PROXY` 保存 `FIRST_STALL_PROXY` 快照，每个 Goal 各一次；无活动 Goal 的高频输入不产生快照。缓存超过单条 Costmap 上限时记录 `COSTMAP_CACHE_TOO_LARGE`，既有 16 快照/40 MiB 限额和独立截断语义保持不变。

## 四、配置传递

新增 `--nav-stall-observer-config <path>`：E2 接收并转发，E1 在启用 Observer 时校验 JSON schema、限额、采样频率、Topic 类型和角色冲突，生成 `nav_stall_observer_effective_config.json` 与 `nav_stall_observer_config_identity.json`。不提供路径时使用默认配置。

默认配置 SHA-256：`4827b2d9892fe187a50c94af82dcce4783ba26c2a84727277afded4f66e31645`。速度 Topic 仍为 `null`，真实速度链保持待运行时核验。

## 五、测试

| 测试 | 结果 |
|---|---|
| Observer 单元、状态/缓存/配置测试 | 22/22 PASS |
| Jazzy 生产 Observer DDS 测试 | 1/1 PASS |
| 既有 E1/E2 回归 | 42/42 PASS |
| Python 编译、Shell 语法、diff 检查 | PASS |

Jazzy 使用镜像 `autonomous-exploration-benchmark:jazzy-harmonic`，隔离 ROS Domain 231。生产进程实际接收 Clock、Odometry、Costmap、Action Status 和速度消息，验证了 UUID 活动 Goal、Goal 快照、首次停滞快照、终态关闭和 Shutdown/Flush。所有证据标记为 `SOURCE_CLASS=SYNTHETIC_ROS_TRANSPORT`。

## 六、边界

实现不创建 ActionClient、不发送或取消 Goal、不发布速度、不调用控制服务、不修改 Explorer/Nav2/算法。真实 Bookstore Topic 图、真实速度链、真实 Goal Pose、真实 RTF 和 P01 物理根因仍为 `NOT_VERIFIED`。

## 七、Git

实现测试 SHA：`576350282c0171e69e0ccaaaad6e5a2fcffc92ea`。历史两个未跟踪 E1 文件保持不变；Explorer 仓库未修改。
