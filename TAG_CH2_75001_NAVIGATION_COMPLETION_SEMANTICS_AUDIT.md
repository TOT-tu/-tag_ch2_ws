# 75001 导航终态与前沿完成语义审查

状态：COMPLETE（只读已有证据审计）。生产 Explorer 固定为 710f176b0d9be26884a2e92ab73b613b6922eb30。

## 三种完成概念

Nav2 SUCCEEDED 是 Action 终态；Explorer distance completion 是满足近目标条件后主动请求 CANCELED；FRONTIER_EXHAUSTED 是当前前沿搜索/过滤集合为空的探索调度事件。三者必须独立统计。

`consider_preempt_active_goal()` 在 exploration enabled、map/costmap 存在、活动 frontier Goal 已有 accepted handle、当前位姿可用、map 触发且没有取消在途时，才检查距离；近距离完成还要求目标未被 Costmap 判定阻塞。满足 `distance <= 0.5` 后直接设置 distance_completed_frontier 并请求取消，先于后续可见收益/前沿重选逻辑返回。**这个分支不要求证明未知区域已经显露。**

`frontier_snapshot_min_goal_distance_for_pose()` 在仍靠近已完成点时给下轮候选最小距离取 max(原配置,0.5)。本次原值为 0.8 m，故保持 0.8 m；离开该点后重置记忆。它不是永久“该区域已探索”的地图标签。escape_enabled=true，会在无候选时执行零距离 escape 搜索；frontier_suppression_enabled=false。现有机制不能被误写为仅按 0.5 m 永久删除前沿。

## 11 个 Goal 逐项核对

每行通过日志 dispatch↔UUID 关联 Nav2 Action Status 的同 UUID 终态。下列九次取消全部有 PREEMPTION_CANCEL_ACCEPTED，随后 Action Status 和 Explorer terminal 日志均给 CANCELED。

| Dispatch / Decision | 类型 | Nav2终态 | Explorer取消分类/原因 | 取消距离（日志） | 后续 |
|---|---|---|---|---:|---|
| 1 / 1 | 前沿 | CANCELED | EXPLORER_DISTANCE_COMPLETION | 0.28≤0.50 m | D2→dispatch2 |
| 2 / 2 | 前沿 | CANCELED | EXPLORER_DISTANCE_COMPLETION | 0.18≤0.50 m | D3刷新，D4→dispatch3 |
| 3 / 4 | 前沿 | ABORTED | NAVIGATION_ABORTED，BT规划Action确认超时 | 不适用 | 新D5→dispatch4 |
| 4 / 5 | 前沿 | CANCELED | EXPLORER_DISTANCE_COMPLETION | 0.23≤0.50 m | D6刷新，D7→dispatch5 |
| 5 / 7 | 前沿 | CANCELED | EXPLORER_DISTANCE_COMPLETION | 0.48≤0.50 m | D8未提交失败，D9→dispatch6 |
| 6 / 9 | 前沿 | CANCELED | EXPLORER_DISTANCE_COMPLETION | 0.36≤0.50 m | D10/11刷新，D12→dispatch7 |
| 7 / 12 | 前沿 | CANCELED | EXPLORER_DISTANCE_COMPLETION | 0.29≤0.50 m | D13/14重入，D15→dispatch8 |
| 8 / 15 | 前沿 | CANCELED | EXPLORER_DISTANCE_COMPLETION | 0.42≤0.50 m | D16→dispatch9 |
| 9 / 16 | 前沿 | CANCELED | EXPLORER_DISTANCE_COMPLETION | 0.44≤0.50 m | D17→dispatch10 |
| 10 / 17 | 前沿 | CANCELED | FRONTIER_INVALIDATED_OR_BLOCKED，global cost=97 | 精确取消距离未保存 | 无前沿→返航11 |
| 11 | 返航 | SUCCEEDED | NAVIGATION_SUCCEEDED | 不适用 | RETURN_SUCCEEDED→Stop/Idle |

未观察到 PREEMPTED_FOR_RESELECTION 类型取消，也没有原因无法归类的 CANCELED。前沿导航本身 SUCCEEDED=0；不能把八次距离完成加一份阻塞取消重写成“9次导航成功”。

## 取消确认、终态与后续派发顺序

`request_active_goal_cancel()`/`issue_active_goal_cancel()` 保留首个原因并进入 CANCELING；`cancel_response_callback()` 仅记录是否接受取消，不清除 Goal，也不直接派发后继。`get_result_callback()` 收到当前 dispatch 的可信终态后，清理 cancel 标志、handle/active state，再允许下一次调度。

本次 11 个 UUID 的终态均被独立 Action Status 确认。每个后继 Nav2 Begin navigating 都晚于前一个 terminal 日志：间隔约 0.363、2.033、1.100、5.371、3.508、2.895、6.172、0.324、0.123、0.002 s。没有发现仍未关闭旧 Goal 就开始执行新 Nav2 Goal 的证据。

最后一次看似“返航日志先于旧 terminal”需按源码解释：Node result callback **先调用** core_->get_result_callback，再打印 terminal_status。core 在该可信终态回调中可直接记录耗尽并发起返航，因此 returning 日志比 terminal 打印早约 0.255 ms；Nav2 实际返航 Begin 日志仍比旧 terminal 打印晚约 2.128 ms。不能按这两条日志的表面顺序断言取消只收到 ACK 就提前返航。

## 八次距离完成后的地图事实

已证实：八个距离值均满足阈值，分支还检查活动 Goal、地图/位姿上下文和非阻塞条件；全部取消 ACK 和 CANCELED 终态可信，之后正常进入后继 Decision。

不能证实：对应未知区域已充分观测、同一 frontier 在后续完整 Candidate 集合中消失、或不存在同一前沿重复访问。原始保存的是 11 张 Goal ACTIVE 时的 local Costmap（odom frame，6×6 m），没有完整 Occupancy 序列、覆盖真值、完整 Candidate Batch 或 map→odom TF。local Costmap 的未知/代价值不能直接替代 SLAM Occupancy reveal，也不能把它投射为目标背后的可见区域证据。八行统一标为 MAP_REVEAL_NOT_VERIFIED，不判它们错误，也不判已充分探索。

已选导航坐标中 dispatch3/4 都打印 (7.30,7.48)，属于失败后的同日志坐标重试。因坐标舍入及前沿身份缺失，唯一前沿的重复访问数量仍为 NOT_VERIFIED；不能把这次必要重试等同于可避免绕行。

## Dispatch10：阻塞取消而非到达或返航

Goal 10 由合法 Decision17 输出，派发前经过 `accept_tag_ch2_decision()` 的实时地图/代价目标检查；该门禁与远距离 Goal 下不触发近点替换的源码共同支持“当时通过现有派发有效性检查”，不能填入未保存的当时具体 Costmap 数值。

1796974747.378991749 首次直接记录该 Goal global cost=97；实际 readback occ_threshold=65，满足 `97>=65`。源码 core_maps.cpp 的 global Costmap callback 在活动前沿 Goal 期间更新代价，发现阻塞即请求取消。不能推导 97 等于实际物理障碍：它也可能属于通胀/代价变化；此前 raw pair 最晚仅覆盖 D14 附近，没有最后时点的 global Costmap 连续内容，故“精确何时跨阈值、先前风险区域状态及 SLAM 更新因果”均 NOT_VERIFIED。

取消后调度搜索记录 No more frontiers found，并进入返航；这是当前搜索、阈值、可达性与最小距离/escape 等处理后没有可派发前沿。不能证明刚才那个区域被观测完成，也不能证明所有未知空间已探索。该 Goal 距目标仍有约米级余距参考，与八次0.5 m距离完成是不同事件。

## Dispatch3：唯一 ABORTED 的直接阶段

benchmark.log:441 在 1796974624.904229 开始导航；:442 在 1796974624.916645 记录 `Timed out while waiting for action server to acknowledge goal request for compute_path_to_pose`；:443–444 随后 Abort/Goal failed。它发生在 Nav2 NavigateToPose BT 内部规划 Action 的 Goal acknowledgment 阶段，不是本次 Ours 精化查询自身被 Admission 判失败。Explorer :49/51 记录 status6 与对应 UUID，未伪装为取消或成功。

随后创建新的 Decision5，合法输出及 Cleanup confirmed 后派发 dispatch4；Nav2 于 1796974626.082148 再次向相同日志坐标导航并继续运动。冻结源码在失败分支记录 failed frontier attempt 并重新进入目标调度；后续 Request Batch9→10、Decision4→5 有原件，完整新候选内容未保存。直接失败阶段已定位，服务器调度/通信等深层原因及与 Lightweight/Currency 的因果均 NOT_VERIFIED。本轮没有“修复该超时”。

## 第二章 2.6 的指标建议

| 层次 | 应独立报告 | 75001已有证据 |
|---|---|---|
| Nav2 Action | 总数、SUCCEEDED/CANCELED/ABORTED、取消原因、真实失败数 | 11；1/9/1；8距离+1阻塞；失败1 |
| Explorer目标处理 | 前沿派发、距离完成、阻塞失效、重选取消、重复访问、后继Decision | 10；8；1；0；唯一前沿重复数未知（日志同坐标重试1）；前9个终态后都有后继前沿Decision，末次转返航 |
| 整体流程 | FRONTIER_EXHAUSTED、返航成功、Stop/Idle、探索时间/里程、覆盖率/未知/不可达 | 前三者成立；探索88.16仿真秒/47.0359m；含返航111.09秒/60.0947m；覆盖率/剩余未知/被忽略不可达前沿 NOT_VERIFIED |

与 Original Baseline 公平比较时，统一分层、终态定义、相同目标预抢占/完成阈值、地图判定、时间区间、记录频率和失败/截尾规则；两种算法都不能把 Explorer 主动取消计为 Nav2 成功。冻结 Algorithm 中 Original MRTSP 和 Ours 的两份 YAML 在本次相关口径上相同：escape=true、距离完成0.50、候选/派发最小距离0.8、suppression=false；共享 Explorer 核心完成/终态逻辑。本轮只有一个工程 Pilot，没有 Baseline 同条件实测，也没有原作者论文完整指标定义文件，故“已与原作者论文口径完全一致”仍 NOT_VERIFIED；上述是后续对照应共同执行的最低口径。

允许写：“机器人完成前沿探索流程，并成功返回初始位置。”不允许写“所有导航目标均成功到达”或“环境全部未知区域均已探索完成”。上一轮 LIGHTWEIGHT_BOOKSTORE_FULL_EXPLORATION_COMPLETED 只对应合同定义的工程流程闭合，不是地图覆盖率结论。
