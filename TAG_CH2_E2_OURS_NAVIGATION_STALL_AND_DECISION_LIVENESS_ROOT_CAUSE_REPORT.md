# TAG_CH2-E2-OURS-NAVIGATION-STALL-AND-DECISION-LIVENESS-ROOT-CAUSE-DIAGNOSIS

状态：`PARTIAL / FAILURE_CLASS_IDENTIFIED_ROOT_CAUSE_NOT_VERIFIED`

## 1. 范围与身份

只审计原始运行 `TAG_CH2-E2-OURS-PILOT-CONTINUATION-20261208-01`，未修改算法或 Explorer 源码，未启动 Gazebo、Bookstore、Explorer Start、NavigateToPose 或 ComputePathToPose。算法运行 SHA 为 `db45581382f2b6b29732f5d1fac92ff76339cd8d`，Explorer SHA 为 `afb52e1cac7e3374589ba6c2ae09d2201c6feade`。

## 2. 结果摘要

运行派发 2 个导航目标、产生 9 个正式决策、10 次 Planner submission；Goal 1 和 Goal 2 都是有运动证据的正常近目标 CANCELED。Goal 2 后 D4—D9 继续发生 Currency/恢复失败，但没有第三个导航目标。运行最终 `TIME_LIMIT_REACHED`，`episode_complete=false`、`return_succeeded=false`；Stop、cleanup、observer flush 均确认。

因此：H1 不成立；H2 成立；H3 成立但 D9 后的精确内部阻塞点未被证据唯一定位。

## 3. 关键算法证据

Decision 3 trace 含 Phase 1 两次查询和 Phase 2 一次查询，Phase 2 有 `ONLINE_ESTIMATE` admission，最终 DP 使用 `WORKING rev3`。Decision 5 也有 Phase 1/Phase 2 查询，但在后续 Currency 变化下未完成最终 DP。Decision 1 使用 `WORKING rev2`。因此 Ours 的两阶段参与得到支持；风险/敏感性字段和查询优先级只能以 trace 为证，不能仅凭数量宣称全部方法性质已被独立验证。

Currency 证据显示 D2 是首次明确的 post-query refresh invalidation；D4、D6、D8、D9 在 freeze/decision check 处因 raw-cost/地图变化失效；D5、D7 是 recoverable raw-cost action failure。矩阵版本在有效决策中从 rev2/rev3 等工作矩阵产生，但 D4/D6/D8/D9 没有 final DP。

## 4. 导航与活性判定

Goal 2 最后反馈距离约 0.177 m，随后以 0.15 m、阈值 0.50 m 的近目标理由取消。速度流和里程计证明目标期间存在运动，不能把 CANCELED 当作 Nav2 stall。`stall_proxy_events.jsonl` 缺失，晚期 costmap 快照不足；截图身份未验证，不能把假定 sim 59.35 与某一运行状态绑定。

D9 后可确认：时钟/里程计继续、没有新 NavigateToPose、没有新 Decision、最终超时。不能确认：恢复 timer 是否触发、`try_send_next_goal()` 是否被某一 guard 早退、候选是否为空、地图/TF/costmap 是否未就绪。因此“决策/调度活性失败”是已支持的运行级类别，而不是已完成代码级根因定位。

## 5. 逐项验收矩阵

| 项目 | 状态 | 证据 |
|---|---|---|
| G1 证据盘点 | PASS | inventory CSV |
| G2 时间基准 | PASS（部分近似） | alignment CSV |
| G3 截图身份 | NOT_VERIFIED | 截图缺失 |
| G4 导航因果线 | PASS | goal timeline CSV |
| G5 终态后活性 | PASS（内部子态未证实） | liveness CSV |
| G6 九次决策审计 | PASS | decision audit CSV |
| G7 Currency/刷新 | PASS（晚期原始状态有限） | currency CSV |
| H1 Nav2 stall | NOT_SUPPORTED | 状态、反馈、速度、odom |
| H2 Currency block | SUPPORTED | D2、D4—D9 |
| H3 scheduling liveness | SUPPORTED / ROOT NOT UNIQUE | D9 后无目标 |
| 完整探索成功 | FAIL | 未 exhausted、未 return |
| cleanup | PASS | cleanup summary |

## 6. 交付物与证据边界

同目录下的 CSV、JSON 和两个补充 Markdown 是本次小型交付。大型原始日志保留在仓库外的 authoritative evidence root。结果 JSON 明确记录了 `SCREENSHOT_RUN_IDENTITY_NOT_VERIFIED` 与 `FAILURE_CLASS_IDENTIFIED_ROOT_CAUSE_NOT_VERIFIED`。

本报告不声称单次运行证明算法优越性，也不自动启动下一轮实验。
