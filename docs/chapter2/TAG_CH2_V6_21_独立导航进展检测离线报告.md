# V6.21 零距离反馈修复与独立导航进展检测 · 离线验收

## REPORT_SUMMARY

运行基线为 Explorer b1cf28a、Algorithm ef4ae09。Explorer 修复版本 7dd059fc508fc70209ebcf9c67d1519102a3328c。只改 Explorer 代码与测试，Algorithm 保存报告及交接资料。V6.19 冻结部署没有新逻辑。未改 Nav2、SLAM、前沿评分、地图时效阈值或规划预算，未探索、部署、推送。正式 0/60。

- frontier_suppression.cpp 拒绝零、负值与非有限距离初始化旧历史最小值。原区域抑制保持关闭。独立计时器不依赖区域抑制。
- frontier_explorer_node.cpp 在 FULL 导航反馈回调中非阻塞读取 odom 到 robot_base_frame 的最新 TF，传入 ROS 时间、剩余距离、位置、朝向和恢复次数。frontier_explorer_core_dispatch.cpp 仅允许当前已接受的活动 tag_ch2_refinement 前沿目标触发，限 P/A/D/J，不作用于 O 或返航。没有新增参数开关，正式比较前须冻结公平性方案。
- navigation_progress.hpp 要求正且有限的距离和有效姿态。零值、非有限数、过期或未来 TF 中断窗口，不视作到达。TF 容忍年龄 0.5 秒，更新间隔超过 1 秒或时间倒退重新起算。20 秒内相对锚点距离改善至少 0.25 m、平移至少 0.05 m 或转角至少 0.20 rad 任一成立即重置。ROS 时间和 TF 均需跨过整个窗口。恢复次数上升给予本段首次恢复 5 秒观察期，不反复续期。这些值为工程候选，实际进展可重开观察期。持续无反馈或无有效定位不会触发该检测，仍受既有整局时限约束。
- 单次派发至多发起一次无进展取消，记录 FULL_NAVIGATION_NO_PROGRESS，清除候选快照。取消被拒则继续等待，成功应答不能代替动作终态。沿用抢占流程，在可信终态后通过调度器重新读取当前可用地图、构造新批次。保留导航机会和递增尝试编号，旧结果无效。无额外查询额度，沿用 E2 整局 150 次决策、450 次规划和 100 次导航上限。没有新增局部重试配额或黑名单，仍可能选中同一点，不保证立即绕行。没有等待新地图版本的额外门槛。

## STRUCTURED_TEST_RESULT

|检查|观察及断言|
|---|---|
|V621CancelBoundary|旧反馈无效，20 秒后触发一次。拒绝、应答未终态、结果异常均不新派发。可信取消后新批号，同机会尝试增加，旧结果不派发，新结果派发，下一目标重置|
|V621RecoveryGrace|连续恢复计数不能无限续期，首次恢复 5 秒后只触发一次|
|V621Continuity|长路线、转向、恢复伴随转动、过期定位、零值、正常接近、非有限距离、断流、缺定位均不误报|
|MeaningfulProgressResetsTimeout|首条零值后的有效距离下降正确重置旧超时逻辑|
|87007 回放|按接收单调时间和 UUID 对齐 10 个目标，使用观察器里程计替代实时 TF，直接运行生产检测类。只在派发 4 告警，仿真时钟 91.85 s，距其首次反馈 35.80 s。其余目标自身不足 20 秒，正常长路线仅有合成覆盖|

第一版每次恢复重置窗口，直到 209.20 s 才告警。调整为一次观察期后重新回放。初次测试源文件与编译交叉导致筛选为 0 项，未采信。重新编译发现夹具推进时间后仍使用初始局部图，安全检查拒绝派发。改为提供当前时刻的局部图，保留旧批拒绝和新批派发断言，未放宽生产门禁。

## 复核

证据目录 /home/robot/TAG_CH2_V621。使用 V6.18B Jazzy 隔离环境缓存，bash container build、bash container check、bash container regress，宿主与容器均 CMAKE_BUILD_PARALLEL_LEVEL=2、MAKEFLAGS=-j2，colcon --executor sequential，直接 cmake --build . --parallel 2，不并发多套构建。Debug 核对 NDEBUG 未定义。bash replaycheck 在宿主单进程编译 test/replay_navigation_progress.cpp，用 test/replay_navigation_progress.py 读取 /home/robot/TAG_CH2_V619/runs/B0J_87007/episode。回放不模拟真实 TF 调度和取消后的新轨迹，不能据此报告实际节时。下一步先冻结新部署，单局工程验证须另行授权。

## 离线验收完成

Explorer CTest 13/13、Adapter 26/26、bash suite e1 117/117、bash suite full 231/231 全部通过。构建仍有既有初始化等警告。C++ 构建使用提交前同内容源码，Python 回归使用已提交版本。未做现场 TF 验证和在线闭环。下列为 VERBATIM_EXCERPT，依次取自 explorer.LastTest.log、两个 CTest 日志、e1.log、e2.log、replay2.log。原件按 [SHA 清单](V621.sha256) 在本地证据根校验。

RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS

ACCEPTANCE_EVIDENCE_INTEGRITY: PASS

```text
[       OK ] FrontierSuppressionTests.MeaningfulProgressResetsTimeout (0 ms)
[       OK ] TagCh2V61ExplorerAcceptance.V621CancelBoundary (5 ms)
[       OK ] TagCh2V61ExplorerAcceptance.V621RecoveryGrace (0 ms)
[       OK ] TagCh2V61ExplorerAcceptance.V621Continuity (0 ms)
[       OK ] TagCh2V61ExplorerAcceptance.V618BArchived87003Scheduler (389 ms)
100% tests passed, 0 tests failed out of 13
100% tests passed, 0 tests failed out of 26
Ran 117 tests in 13.866s
OK
Ran 231 tests in 73.604s
OK
dispatch=4 alert_ns=91850000000
goals=10 alerts=1
```
