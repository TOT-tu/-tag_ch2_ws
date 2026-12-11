# Ours endgame policy — implementation and frozen design

状态：COMPLETE（正式交付，待独立审查）。默认 off；仅 tag_ch2_refinement + two_stage_ours 合法。shadow 只观察，active 才能终止。不改变 Ours 数学与任何已有预算。

冻结工程阈值（正式 Pilot 前固定，不为跳过 75001 D17 调参）：

|独立参数|值|单位/依据|
|---|---:|---|
|ours_endgame_max_candidates|2|个，仅允许很小残余集合|
|ours_endgame_max_reveal_m|0.5|米，局部可见前沿长度，非面积真值|
|ours_endgame_min_distance_m|8.0|米，几何距离下界，不冒充路径长度|
|ours_endgame_min_distance_gain_ratio|16.0|米/米，远距离相对局部收益；分母下限一地图 cell|
|ours_endgame_progress_window_s|30.0|仿真秒，至少一个近期有效观测窗口|
|ours_endgame_min_motion_m|5.0|米，窗口内连续位姿运动下界，静止不授资格|
|ours_endgame_max_new_known_m2|0.25|平方米，逐地图世界坐标重叠比较并累计 unknown→known；扩展新增已知也计入|
|ours_endgame_max_unknown_m2|2.0|平方米，所有候选连通未知域的保守并集上界|
|ours_endgame_max_flood_cells|20000|cell，未知搜索与候选 bounds 扫描有界；超限继续|
|ours_endgame_max_map_gap_s|5.0|秒，输入时间新鲜度和最大样本间隔|
|ours_endgame_min_progress_samples|10|份，连续有效地图样本下界|

地图来源限定 Explorer 原有 OccupancyGrid，frame 必须等于 global_frame。分辨率变化、旋转、非整 cell 原点偏移、退时钟、丢失已有区域、known→unknown、不可解释运动跳变均重建观察窗口；证据不足继续。地图扩展通过世界坐标 cell 对齐比较，不能比较地图总 cell 数。未知域搜索采用 8 邻接，覆盖候选完整可见 bounds（无完整 bounds 不授资格），触及地图边界、超面积、预算耗尽、没有可绑定未知种子均禁止停止。

候选已有 Planner 成本统一记 NOT_AVAILABLE，不能借用未绑定旧结果。几何距离和当前 global costmap 端点状态分开记录，不新增 Planner 查询。地图进展、几何/时钟、Action 终态均不能由 Frontier Size 替代。

停止为独立 OURS_SATISFICING_STOP；不能调用发布 FRONTIER_EXHAUSTED 的回调。返航复用既有 send_pose_goal/result 路径。所有 evaluation 通过 JSON 日志保存，含 session/decision/batch、地图身份、位姿、候选及 A–E；最终地图另作离线证据。Coverage 无可信参考时标记 COVERAGE_NOT_VERIFIED。

## 生产实现与隔离

Explorer `frontier_explorer_core_endgame.cpp` 在 `try_send_next_goal()` 的空集合自然完成分支之后、策略请求之前执行。Core 构造器拒绝非 Ours 的 shadow/active，E1/E2 入口也在启动前拒绝；默认 off 不产生评价或主动停止。`handle_exploration_complete()` 仍单独调用原完成回调；两条路径仅共享 `request_completion_return()`。返航成功仍由原可信 Action 结果发布，失败不发布成功。

新增会话内 Action 不确定性锁存，仅约束新终止策略。结果等待异常/未知终态或 SUBMISSION_UNCERTAIN 不能通过句柄清空恢复提前终止资格。已有普通 Ours 导航控制保持原逻辑。进展证据必须有 frame、来源及新鲜的 TF 时间；过旧/缺失 TF、静止和不充分历史均继续探索。

当前绑定的是 Explorer 现有地图坐标系内的连续 TF 运动估计，不是物理运动真值；大位姿跳变使观察窗口重建。独立未知连通域检查不能证明地图外未知空间不存在。模块是满意度终止，不是完整覆盖证明。

每次评价保存完整 Occupancy 内容 `ours_endgame_map_<generation>.json` 和候选局部 bounds，评价 JSON 绑定文件名、stamp、geometry、session/batch/source index；另存最后 Occupancy。窗口新增已知面积来自生产逐次比较，日志保存窗口摘要；不声称已保留并重放全部中间地图历史。

Algorithm 仅扩展独立结束事件的采集/分类及门禁。原先硬编码 0 的 `max_refreezes` 新增只读参数用于正式回读；非零配置拒绝，决策预算仍为 0。Lightweight、Currency、风险、敏感性、两阶段、统一代价、DP 与所有导航参数保持原有计算。

部署冻结（正式 Pilot 之前）：Algorithm `b4bb9780c6df3a9d380b1e9e58436967766bba6e`，Explorer `488574f9f83a063975fa33a60da83b674bb8f07b`。前序冻结仅作版本身份演进，没有发生 ROS 工程 Episode；最终部署以这两个 SHA 重新构建和 Manifest 为准。

## 实际交付结论

专项T1–T12及附加16例Core、Node事件/落盘路由、67项Python回归均通过；最终Jazzy Debug回归核心17、Adapter6、Explorer12目标通过。真实Pilot为一次自然完整结束、策略未触发。测试矩阵和原件见测试报告，Q1–Q10及研究边界见Pilot报告。

RUNTIME_DEPENDENCY_GIT_COVERAGE=PASS（279个已跟踪必要源码/运行配置/脚本/构建与测试依赖）；ACCEPTANCE_EVIDENCE_INTEGRITY=PASS。编译产物、系统镜像、Benchmark原件及大型日志留在仓库外；必要原始运行证据通过同仓私有Release交付并实际远程回读。

Skill source/active：`/home/robot/tag_ch2_ws/.agents/skills/tag-ch2-delivery/SKILL.md` / `/home/robot/.agents/skills/tag-ch2-delivery/SKILL.md`（realpath相同），SHA256均为`1f5869bfe21f08498673e081fb62416ffa93b826e05d0a3b28a773772c2007f2`，内容一致、策略标记存在；本轮实际完整读取并应用。自动加载机制未单独核实（UNVERIFIED），不以磁盘文件存在冒充运行时自动加载。

未修改风险/敏感性/DP/统一代价、Lightweight生产放行、Planner/Input Refresh预算或Nav2参数。当前仅有一次工程Episode，不批准正式实验，不自动继续。
