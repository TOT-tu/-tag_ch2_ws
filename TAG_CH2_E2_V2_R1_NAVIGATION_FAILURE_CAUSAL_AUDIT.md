# TAG_CH2-E2-V2-R1 导航失败因果审计

状态：`PARTIAL_COMPLETE_EVIDENCE_LIMITED`

## 直接观测

| 模式/dispatch | UUID | 接受→终态墙钟 | 终态 | error_code |
|---|---|---:|---|---:|
| P01/4 | `a8fc37f520ed390331792b6dce38dfcc` | 303.433 s | ABORTED(status 6) | 0 |
| P02/4 | `b8d52f8232c1f522039ee73d464e2f8a` | 48.195 s | ABORTED(status 6) | 0 |
| P02/6 | `548510b0dcb5b8a85075123c9ea4e49c` | 729.495 s | ABORTED(status 6) | 105 |
| P03/8 | `5fa24a5b2fe4fca179444e56aff486e0` | 523.773 s | ABORTED(status 6) | 105 |
| P03/10 | `6a8cd1252c221a4d08a2e0ef8834ef23` | 484.264 s | CANCELED(status 5) | 未记录 |

以上来自各模式原始 `frontier_explorer.log`，不是由终态反推 error code。P02 dispatch 6 与 P03 dispatch 8 共享 error code 105，但日志没有提供足够的 Nav2 result enum 语义、controller/progress checker 诊断或完整 velocity chain，故不能仅凭 105 断言同一根因。

## 失败目标与反馈

Observer 的 `navigate_feedback.jsonl` 确实保存了上述 UUID 的长序列和 `distance_remaining`：P01/4 1475 条，P02/4 234 条，P02/6 3542 条，P03/8 2541 条，P03/10 2353 条。这支持“Goal 长时间保持活动并持续收到反馈”的结论。原始 `odom_pose.jsonl`、`velocity_upstream/input/output` 没有按这些 UUID 绑定的记录，P02 的 stall proxy 也只留下少量事件；因此无法证明是原地旋转、速度死区、Collision Monitor 或 Progress Checker 中哪一项主导。

## 共享机制判断

`frontier_explorer_core_dispatch.cpp` 的统一 `send_frontier_goal()`/result callback 和 `frontier_explorer_node.cpp` 的错误码透传适用于三种模式；TAG 只改变目标选择入口，不改变 Nav2 Action 生命周期。P02/6 与 P03/8 的相同 105、长反馈序列和相同 Explorer/Nav2 身份，支持一个共享的导航层失败机制（`SUPPORTED_FAILURE_MECHANISM`），但具体环节仍为 `ROOT_CAUSE_NOT_VERIFIED`。

P01/4 error_code=0 但同样长时间 ABORTED，说明“算法查询”不是所有长停滞的必要条件；Original 也能在其 MRTSP 目标/局部控制链上长时间失败。P03/10 是时间上限触发的外部取消，不能归类为 Nav2 ABORTED。

## 截图问题

本轮未收到可校验的截图文件字节，只有任务中给出的 wall-time 锚点；因此五张截图的 UUID、机器人位姿、Goal 距离、RViz Display 颜色、Global Plan/Traveled Path 归属均为 `NOT_VERIFIED`。不能用截图颜色推断规划路径。

## 分类

- `CONFIRMED_IMPLEMENTATION_DEFECT`：未发现可由当前源码和运行数据共同闭合的缺陷。
- `SUPPORTED_FAILURE_MECHANISM`：P02/6 与 P03/8 存在共同 Nav2 长时活动/ABORTED 现象。
- `POSSIBLE_ALTERNATIVE_EXPLANATION`：目标末端可行性、局部避障、Progress Checker、速度过滤、地图变化均仍可能参与。
- `NOT_VERIFIED`：具体 error 105 语义、控制器输出、实际 odometry、恢复次数、目标周围 costmap 几何。

建议先补齐按 goal UUID 绑定的 odometry、cmd_vel、controller feedback、costmap snapshot 和 Nav2 result message，再决定是否修改目标构造或 Nav2 参数；当前不应通过调权重掩盖未知根因。
