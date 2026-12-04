# Lifecycle service root-cause analysis

## Evidence-backed findings

1. R01B/R02/R03 的历史 CLI 结果具有高比例 `Node not found`、timeout 或 non-zero；R03 另有 `/planner_server/change_state` response timeout，随后出现 inactive/unconfigured。
2. 本轮持久探针在同一个长期 `rclpy` 节点中使用 `GetState`，216 次请求中204次收到响应，12次在服务尚未发现阶段记录 `SERVICE_NOT_AVAILABLE`，没有 timeout 或 late response。
3. CLI 与持久探针均在同一 ROS_DOMAIN_ID、同一容器和同一 RMW（探针报告 `rmw_fastrtps_cpp`）下运行；因此现象不能归因于“不同RMW”。
4. 本轮 readiness-only 稳定通过，未发送 Explorer Start 或任何 Action；因此该结果只证明生命周期服务 readiness，不证明导航执行。

## Root-cause boundary

已确认机制：短生命周期 CLI 的发现/请求窗口与 lifecycle 服务启动、转换响应不稳定；长期客户端显著降低了该窗口问题。尚未确认的底层根因包括 DDS discovery 时序、服务端线程调度/资源压力及启动竞争。Gazebo drawable/RViz 警告在历史日志中存在，但没有足够因果证据，不能标记为根因。

## Safety

探针只读调用 `GetState`，没有 `ChangeState`、NavigateToPose 或 ComputePathToPose。清理记录保留了进程终止事实；状态文件未在强制终止前写入 STOPPED，故标为非优雅结束而非伪造成功。
