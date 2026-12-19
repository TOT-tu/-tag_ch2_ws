# V6.24 局部代价地图时间同步与导航取消机制修复

2026-12-19 · 离线工程验收。Algorithm 基线 b4ba2b03f86b416c754305da5ab4336428fc04e4，Explorer 基线 7dd059fc508fc70209ebcf9c67d1519102a3328c，修复提交 7ac8e64a7c7f2700f58458b893b94057d1e5cf09。无部署、真实查询、Start 或正式样本，进度 0/60。

## 两类重算的区别

对 87009 逐项核对 20 对 decision 与 traces，222 个已提交请求均有终态。14 次成功决策使用 186 次查询。6 次构建中途失效丢弃 36 次查询（16.2%），其中 D2、5、6、10 滚动结构失效共 22 次，D4、11 几何重建共 14 次。仅 D4–6 已丢弃 19 次。全部六次都早于本局首次局部图超前取消。保留原有矩阵有效性检查和完整有向关系，不复用失效边。

另一类发生在算完并派发以后。D12 与 D13 各提交 16 次，派发 6 在两次决策之间因时间检查取消。即使首点相同，仍不能确认矩阵相同。保留安全的在途目标可能减少后一次重算，无法认定能省下 16 次，更不能算作上述 36 次的一部分。派发 14 的时间异常也不能直接折算为一轮完整矩阵。历史关联见 V6.23 的 clock.csv 及审查报告。

## 实现和风险

Explorer 的 localCostmapCallback 触发 endpoint_cost_status，只有探索启用、FULL 策略、活动前沿且已有句柄、未在取消时允许 LocalGrid 等待。clock 回调读取节点 get_clock()。局部图超前在 (0,10] ms 内时立即复读，必要时按约 1 ms 间隔重读。10 ms 取自三条历史记录，20 ms 单调时钟预算是本次工程选择。到期仍拒绝，包括到期后才读到追平。时钟回退取消，不改图戳，不外推 TF。继续执行原有 1 秒时效、坐标变换、局部及全局代价检查。日志记录 initial_now_ns、lead_ns、wait_us 和判定。

等待会占用当前回调，调度可使实际返回晚于预算。真实时钟若无法独立更新会超时取消。没有验证线上追平率、实际回调延迟或节省量。未改候选、派发门禁、无进展机制、DP 或 Nav2。

## 离线验收矩阵

下表为 REPORT_SUMMARY。专项命令为 bash container check，走生产核心回调，时钟、地图、TF 和 Action 句柄由夹具提供。第一次占用反例的预期原因漏写前缀，日志已显示 cost=65 取消。补全原因并增加历史时刻测试后重新构建通过。

|项目与入口|实际断言及观察|范围、状态及原件|
|---|---|---|
|时序与安全 V624ActiveClockAndSafety，frontier_explorer_core_frontiers.cpp 与 frontier_local_grid.hpp|四策略各 12 例。追平后按图戳查 TF，64 保持 ACTIVE，65、未知、TF 缺失或错戳、全局未知均按原因取消。冻结、回退、超前 10 ms 加 1 ns、旧图、非法戳和跳时拒绝，取消应答后不提前重决策|SYNTHETIC_TEST PASS，check2.log|
|历史时间对 V624RecordedLeads，localCostmapCallback|87007 派发 4、87009 派发 6/14 的时间对，加合成追平和安全网格。保留原目标，随后连续阻塞只取消一次，取消应答后无二次派发|SYNTHETIC_TEST PASS，check2.log|
|派发 V624FutureAtDispatchStillRejected，endpoint_cost_status 和结果接收|选中、派发、前沿及无活动句柄的 active 检查均拒绝未来图，实际派发列表为空|SYNTHETIC_TEST PASS，check2.log|
|旧局矩阵审计，audit.py|核对决策编号、提交数、逐条终态和丢弃数，分组计数断言通过|STATIC_REVIEW PASS，matrices.csv|
|真实运行复验|无新运行，未观察真实 /clock 调度与取消率|NOT_VERIFIED|

## 构建与追溯

在 /home/robot/TAG_CH2_V624 复用隔离工作区和已有 replay 夹具。容器镜像 sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59，Jazzy，network none。宿主与容器 CMAKE_BUILD_PARALLEL_LEVEL=2、MAKEFLAGS=-j2，colcon --executor sequential，直接构建使用 cmake --build . --parallel 2，串行执行。依次执行 bash container build 和 bash container regress，退出码均为 0。三包 Debug 构建成功，编译命令未定义 NDEBUG。逐包核查 ctest --output-on-failure -j1，Explorer 13/13、Adapter 26/26，通过。包括隔离节点参数测试，未运行仿真探索。未重跑独立核心 CTest 或 E1/E2 全套。

v624/excerpt.log 为 VERBATIM_EXCERPT，取自 explorer.LastTest.log 与两包 CTest 日志。ORIGINAL_LOG 及首次失败记录在上述本地目录，执行 sha256sum -c V624.sha256。v624/matrices.csv 为历史数据复算结果，在证据目录运行 python3 audit.py。v624 保存构建和测试脚本副本，须在上述工作区及挂载环境下运行。生产入口、核心、测试和 CMake 均由 Explorer 跟踪，无新增运行依赖。未推送。

RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS

ACCEPTANCE_EVIDENCE_INTEGRITY: PASS
