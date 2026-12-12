# Corridor Static Readiness

状态：静态配置可检查，真实 Corridor 未授权、未启动。

Corridor world/launch 路径和 SHA 已纳入同一 Experiment1 配置，C1/C2/C3 生产入口相同。由于当前合同要求本轮只做 C1 production integration 且禁止真实 ROS，Corridor 的 `start_id` 保持空值、`start_status=CORRIDOR_START_NOT_VERIFIED`，不能声称已具备真实起点身份或采集资格。
