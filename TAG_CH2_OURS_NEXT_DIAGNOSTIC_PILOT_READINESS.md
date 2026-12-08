# Next Ours diagnostic pilot readiness

状态：`NOT_READY_FOR_AUTOMATIC_START`

本轮不启动 Bookstore。进入下一次真实诊断前必须由新任务合同明确授权，并使用 P0 修复后的新 Algorithm SHA/Debug 安装身份。

必须先确认：

1. 新构建 Manifest 中 Algorithm embedded revision 与实际 SHA 一致，Explorer SHA 为 `ec26b870c93dc75aa5c8e33da1f51a1a8bfa81e5`。
2. Start 前 Persistent GetState、参数回读、raw observer 参数、UID/GID、RMW 和 evidence 远程回读全部 PASS。
3. 连续 Decision 的 pair 文件分别包含 run/session/decision/batch/freeze/observation identity，且 Episode 2 MiB 预算跨 observer 重建不重置。
4. D8 新运行仅在获得同身份 candidate/path/corridor 后讨论决策相关性；不得用历史 D1/D2 路径替代。
5. 真实 Start、ComputePathToPose、NavigateToPose 和正式 Episode 计数从零开始重新登记；本轮没有授权自动启动。

本轮 P0 已完成 Debug/离线/确定性 ROS 证据，但 TSan 未运行，P0 修复后的真实 Bookstore 证据不存在。
