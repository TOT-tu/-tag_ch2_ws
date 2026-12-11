# TAG_CH2-E2-ENDGAME-MULTI-START-BOOKSTORE-VALIDATION 测试矩阵

状态：IN_PROGRESS。矩阵在开发前建立；`NOT_RUN` 不表示通过。

|编号|生产入口与实现位置|测试输入及实际断言|状态|
|---|---|---|---|
|P1|Explorer `ingestRawMapUpdate` → `observe_endgame_progress`|连续同源地图、30 秒以上有效窗口；记录每次重置原因、时间、身份及地图几何；异常 stamp、TF、间隔、几何、已知回退和运动分别拒绝|PARTIAL：20 项 C++ 专项通过；真实逐次重置尚未运行|
|P2|Explorer `try_send_next_goal` → `evaluate_ours_endgame`|76002 冻结地图端点 `-1` 复核；收益评价位置与导航目标分离；未知或不可信代价不能获收益资格|PARTIAL：76002 原件及合成反例通过；真实新实现尚未运行|
|P3|Explorer 原有 T1—T12 生产路径|off/shadow/active、Ours 专属、Action/返航/自然耗尽、未知域保护均维持|PASS：Jazzy Debug Explorer 12/12、末期20/20、Node 42 项|
|P4|E1 `/opt/benchmark_ws/launch.sh` → `spawn_robot.launch.py`|S1/S2 来自模型及真实 Spawn 配置；坐标、朝向、footprint 间隙、配置哈希与初始状态一致性|PARTIAL：只读镜像中模型碰撞几何及临时 Spawn 修改验证通过；真实初始状态尚未运行|
|P5|Capture → E2 → E1，S1-A/S1-B/S2-A/S2-B|每次独立 G0—G8、唯一 Start、模式回读、Action 闭合、地图与清理；仅 Shadow 可信建议时执行对应 Active|NOT_RUN|
|P6|独立 Episode 分析器与报告|实际 A—E、重置、收益、Ours、距离时间、同一覆盖参考；缺证据显式 `COVERAGE_NOT_VERIFIED`|NOT_RUN|
|P7|Git 交付|双仓运行依赖覆盖、必要构建测试、报告与原始证据远程回读|NOT_RUN|

76002 离线原始证据已确认：D17/18/20 的候选目标在当次原始 Occupancy 中为 `-1`，Global Costmap 记录值同为 `-1`；候选来自优化 Decision Map，因此其候选合法性不等于原始地图目标已知自由。评价快照仅有 20 张，不能由其反推每一次窗口重置的唯一实际原因。

当前离线执行证据：Jazzy Debug `/home/robot/TAG_CH2_MULTI_START_VALIDATION_UU657M`，Core 17/17、Adapter 6/6、Explorer 12/12；`NDEBUG_NOT_PRESENT`。新增末期 20/20，ROS Node 路由及地图落盘测试通过。普通用户执行 Python 70/70；root 编译容器中权限反例被 root 绕过且清理片段缺环境变量，失败保留在同目录 `python_regression_final.log`，已用普通用户和完整环境复验。模型几何 S1 最近水平间隙 0.47729449 m，S2 0.68948918 m，证据在 `spawn_clearance.json`；冻结起点配置 SHA256 为 `1848f85e3da7e3254bd13d8a8d5648937b8366fe1bba2d9bf81ffb621bea594e`。尚无新真实 ROS 结果。
