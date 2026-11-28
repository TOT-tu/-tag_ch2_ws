# TAG_CH2-E1-ONLINE-INTEGRATION-AND-RUN-CONTINUE-5

## 状态

`INCOMPLETE（唯一实例来源未能在本轮确定；已固化启动前门禁）`

## 诊断结论

CONTINUE-4 中 Bookstore 启动后，ROS graph 出现两个同名 `/frontier_explorer`。静态检查 `/opt/benchmark_ws/launch.sh` 及其启动链未发现显式启动 `frontier_explorer`；该脚本只启动 Gazebo、SLAM/Nav2 和 `frontier_path_tracker`。因此无法仅凭静态文件确定第二个节点的来源，也没有保留该轮两个 PID、`/proc` 或容器进程快照，故根因保持：`ROOT_CAUSE_NOT_DETERMINED_FROM_EXISTING_EVIDENCE`。

CONTINUE-4 的 Start 已接受，随后发现重复实例并已 Stop；本轮没有再次发送 Start，也没有开启第二个 episode。

## 正式入口修正

修改 `scripts/e1/run_e1_online.sh`：

1. 要求 `--source-revision` 为完整 40 位十六进制 SHA，防止缩写身份进入正式运行。
2. Bookstore ready 后、E1 节点启动前检查 `/frontier_explorer` 节点数和实际进程数均为 0。
3. Start 前检查 Explorer 节点数和实际进程数均为 1，在线节点数为 1；否则在发送 Start 前失败退出。

已执行 `bash -n scripts/e1/run_e1_online.sh` 和 `git diff --check`，均通过。

## 运行边界

- 本轮未新启动 Bookstore。
- 未发送新的 Explorer Start。
- 未发送 `ComputePathToPose` 或 `NavigateToPose`。
- 历史诊断 CSV 保持：`/home/robot/CONTINUE_2_DECISION_DIAGNOSTIC.csv`。

## 剩余工作

仍需在新的授权下使用更新后的 runner，在 Start 前捕获实际 PID、PPID、可执行文件和容器身份，确认第二个 Explorer 来源；解决后才可进行唯一实例的连续在线探索。当前不能标记 `COMPLETE`。
