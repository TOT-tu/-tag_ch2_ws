# Bookstore Real Capture Readiness

状态：`FIRST_BOOKSTORE_CAPTURE_STILL_BLOCKED`。

静态条件已核对：Bookstore world 和 benchmark launch 文件存在且 SHA 匹配，起点身份为 `BOOKSTORE_S0`，Experiment1 config 为 common Explorer candidate capture + offline Ours evaluation，K=8、M≤12、最多 3 个 exported Problems/3 个 Navigate goals。

仍然阻断：

1. 当前任务禁止真实采集，且尚未重新执行 G0—G8。
2. `BOOKSTORE_S0` 当前只标记历史身份，未作本轮 runtime verification。
3. 未提供现场 image ID、ACTUAL_RMW、Explorer/control/exporter binary SHA。
4. 没有本轮 K=8 C1 Manifest、两个 distinct batch 或真实 Stop/Cleanup 证据。
5. Jazzy adapter 全量 CTest 有 3 个 frontier message 动态符号失败和 2 个缺失旧路径输入失败。

本报告不授予下一轮权限；必须由新合同明确授权并在 Start 前重新完成 G0—G8。
