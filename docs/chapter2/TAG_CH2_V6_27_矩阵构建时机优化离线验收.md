# V6.27 地图状态感知的完整矩阵构建时机优化

2026-12-19 · 离线实现与验收。Algorithm 基线 3b7da6d7240404e7a539c21dcb61810fa3910973，Explorer 7ac8e64a7c7f2700f58458b893b94057d1e5cf09。正式实验 0/60。未部署、未发真实 Nav2 查询、未启动仿真探索、未推送。

## 从观察到实现

V6.26 两局中，冻结时宽高或原点不同的 12 批有 11 批重建，其中 7 批观察到代价图追上。D4 也有两图不同仍成功的反例。旧数据不完整记录冻结前几何突变的接收顺序，不能由此计算本策略在历史两局的命中率。

生产入口为 src/tag_ch2_ros_adapter/src/tag_ch2_online_decision_node.cpp 的地图订阅、handle_request、ros_timer_tick、process_request 与 handle_cancel。新增同目录 tag_ch2_matrix_start.hpp，定义 MatrixStart 调度判断。只对 FULL_PLANCOST 生效。既有请求身份、取消、候选及有效双图快照检查在前，联合快照、规划与发布复核在后。

1. 按节点单调时钟记录同一 epoch、同一坐标系的相邻有效占据图之间最近一次几何改变。首帧、单纯内容变化不构成新的几何改变。
2. 第一次取得有效快照时，仅在上述变化距今不超过 1 秒、全局代价图接收时刻早于该变化、两图分辨率相同且几何尚未对齐时等待。沿用宽高、分辨率、原点和偏航角的精确比较。到达顺序只用于估计风险，不证明地图来源一致。不同分辨率直接走原流程。
3. 让出执行器，利用原有 25 ms 定时器重新采集快照。对齐即继续。请求起算的预算取 400 ms 和 prepare_timeout_s 一半中的较小值，连续扩图不延长。到期在下一次可执行的检查中恢复原流程，不保证硬实时返回。无有效快照仍受原准备超时限制。等待期间跨 epoch 的有效快照会终止旧请求。取消沿用 INITIAL_FREEZE_CANCELLED，后续请求重新初始化。
4. 超时不赋予地图或目标资格。保留原有输入、联合快照、冻结、查询与发布检查，不复用失效路径，不改变候选排序、完整有向关系、DP、视距、单局预算及 V6.24 局部图门禁。使用原请求携带的候选和位姿，未进行新的 TF 位姿查询。

## 风险与测量边界

1 秒与 400 ms 为工程试值，未经过线上调优。87011 的 prepare_timeout_s 读回为 5 秒。等待计入准备时间，既有决策周期仍在准备成功之后计时。线上应从请求开始统计总时长。延后冻结可能增加位姿年龄，期间若候选、图戳或位置关系已不适用，需观察原有拒绝和重决策记录。

MATRIX_START 输出 decision、batch、state、request_us、wait_us、occ 和 cost。后两项是接收版本。等待开始为 WAIT，放行记录 ALIGNED 或 EXPIRED，跨 epoch 为 EPOCH_RESET。无等待请求不输出该类日志。取消或缺图导致准备超时须关联同一请求终态，不能把孤立 WAIT 计为成功。此次未实测丢弃率、总耗时和里程改善。

## 逐项验收

下表为 REPORT_SUMMARY。测试源 test/test_tag_ch2_v6_7_prefilter_production.cpp 与生产节点共同编译。命令 bash container check 在隔离 Jazzy 中调用 cmake --build . --parallel 2 --target test_tag_ch2_v6_7_prefilter_production，随后 ctest -V -R '^test_tag_ch2_v6_7_prefilter_production$'。SYNTHETIC_TEST 使用 ROS 消息、单线程执行器及生产订阅和结果发布，规划传输层由 SimpleTransport 替代。D1 到 D5 是本次合成请求编号。

|验收项与位置|输入及实际断言|观察与证据|
|---|---|---|
|MatrixStart::check 边界|无改变、非 FULL、代价图不早于变化、变化已过 1001 ms 时直接放行。原点相差 4.84 mm 能等待，跨 epoch 返回 RESET。准备 250 ms 时 125 ms 到期，连续更新后 399 ms 等待、400 ms 到期，401 ms 不再等待|辅助类断言 PASS，cases.log，未用此项证明跨 epoch 节点终态|
|D1、D5 稳定图，process_request|200 与 204 格的对齐双图，250 ms 内观测到提交，各 16 次规划替身调用，ONLINE_SELECTED 且冻结宽度正确|PASS，cases.log|
|D2 追平，地图订阅和 timer|占据图扩至 201，120 ms 内无查询和结果，代价图更新后冻结 201/201，16 次调用并选中|PASS，WAIT 到 ALIGNED 126697 微秒，cases.log|
|D3 等待取消，handle_cancel|202 格占据图，120 ms 内零调用，发送匹配 Stop，返回 INITIAL_FREEZE_CANCELLED，再观察 420 ms 没有提交或第二个结果|PASS，cases.log|
|D4 连续更新，process_request|203 再到 204 格，代价图维持 201。前两段 120 与 160 ms 无调用，随后冻结 204/201，16 次调用并选中，D5 正常|PASS，EXPIRED 时请求年龄 403260 微秒，cases.log|

## 回归与留档

在 /home/robot/TAG_CH2_V627 复用 V6.24 的隔离工作区副本和 replay 夹具，依次 bash container check、bash container build、bash container regress、bash evidence，退出均为 0。Jazzy 镜像 sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59，network none，宿主与容器均 CMAKE_BUILD_PARALLEL_LEVEL=2、MAKEFLAGS=-j2。colcon --executor sequential，三包 Debug 构建，检查 compile_commands 无 NDEBUG。ctest --output-on-failure -j1 逐包检查，Adapter 26/26、Explorer 13/13。专项包含在 26 项中。回归第二次运行观察 D2 等待 127528 微秒、D4 请求年龄 408010 微秒，调度粒度使实际等待可略超预算。未重跑独立核心和 E1/E2 全套。

v627 中 cases.log 是专项 ORIGINAL_LOG，excerpt.log 是回归 VERBATIM_EXCERPT。完整日志在上述证据目录，执行 sha256sum -c checks.sha256。仓库根目录用 sha256sum -c docs/chapter2/v627/sources.sha256 校验三份源码。新增私有头文件和生产测试均纳入 Git，复用现有 CMake 目标，无新增运行依赖。生产策略的实际节省量及跨 epoch 节点集成结果为 NOT_VERIFIED。

RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS

ACCEPTANCE_EVIDENCE_INTEGRITY: PASS
