# V6.22 B0-J 无进展检测工程复验 · 2026-12-19

## REPORT_SUMMARY

87009 工程局成功，前沿耗尽后返航。无进展检测在线触发及其取消闭环仍为 PARTIAL。未补跑。正式 0/60。未改算法、地图门禁、渲染、Nav2 或预算。仅本地留档，未推送，远程回读未执行。

|工程局|探索时间（仿真秒）|探索距离（米）|探索结束固定 ROI|规划提交|
|---|---:|---:|---:|---:|
|87007|337.28|35.65|91.12%|155|
|87009|103.90|53.59|91.26%|222|

种子与轨迹不同，本局没有停滞触发，不能把时间差归于检测器。主要效率指标探索里程增加约 17.94 m，查询增加 67。87009 探索结束已知 70,388/77,130 格，返航后 70,417/77,130 格（91.30%）。返航 14.48 s、7.93 m。总计 118.38 s、61.52 m。使用生产固定 ROI 与事件区间，coverage.csv 为旧 39,522 格诊断掩膜，不用于本表。

## 部署与准入

- 源码起点为 Algorithm e2143dde031836c6986b786ee799faf7f373bc3c，src 与 scripts 同 faffbaa5。独立 source 仓 local/v622 从 faffbaa5 仅修改包装器两处 Explorer 路径，运行提交 7895ce2a7bc6bfd8e000db708de5b176496df64b。Explorer 7dd059fc508fc70209ebcf9c67d1519102a3328c。开发仓均在 feature/ch2-v6-clean-rolling-exploration。
- 证据根 /home/robot/TAG_CH2_V622。使用 V6.19 构建缓存，独立部署，bash build、bash pre、bash check、bash pause。真实入口依次为 run_ch2_formal_bookstore.sh、capture_e2_runner.py、E2、E1。禁止原编号重放。Debug 三包构建成功，关闭构建测试，未定义 NDEBUG。保留初始化警告。宿主和容器 CMAKE_BUILD_PARALLEL_LEVEL=2、MAKEFLAGS=-j2，colcon --executor sequential，最大并发 2，不并行多套构建，直接 CMake 使用 --parallel 2。
- 1 个构建容器、1 个环境探针、2 个独立 Benchmark、1 次工程 Start、0 次额外参考查询。复用 V6.19 镜像及 runc、bridge、1 GiB、X11、llvmpipe、域 223。CONFIGURED_RMW 未显式设置，ACTUAL_RMW 为 rmw_fastrtps_cpp。核验核心库 FULL_NAVIGATION_NO_PROGRESS、二进制版本、原件哈希及实际进程映射。未保存每次检测内部 TF，不能证明每帧均有效。
- 87008 种子 62200，无 Start。87009 种子 62201，模拟器施种未独立证实。两次初始位置误差均 3.38 mm，Persistent 两轮间隔分别 11.85 和 11.82 s。前局清理确认后额外等待 20.006 s，Docker FinishedAt 到下一 StartedAt 为 25.680 s。一次成功不足以确定缓冲效果。两次 RViz 均在收到退出信号后报 -11。
- 87009 读回、授权、尝试顺序正确，Start 获接受。FULL_PLANCOST_DA_DIRECTION_V1，旧路径和回退关闭。20/150 次决策，单批不超过 16，222/450 次规划，214 成功、8 中止，全部确认终态。

## 导航核对

14 次选点与派发检查均通过。决策、批次、源索引和坐标已逐一匹配。执行中 8 次进入 0.50 m 范围后提前取消。第 2、13 次全局未知，第 6、14 次局部图时间比检查时刻超前 10 ms，第 10、12 次稳定替换。以上 14 个导航终态均为取消。第 15 次返航成功，UUID 与生产分析器及采集器一致。两份关键证据索引通过，Stop、idle、Oracle、观察器刷盘、进程和容器已确认清理。

按导航 UUID 对齐原始反馈，15 个目标均有记录，恢复次数最大值为 0。最长反馈为第 14 次的 16.04 仿真秒。该次虽跨越约 26 秒墙钟，检测器使用 ROS 时间。FULL_NAVIGATION_NO_PROGRESS 事件 0，无法据此验证触发、误报率或节时。建议先离线补充进展窗口和 TF 有效性诊断及可控长路线验证。另行核对 10 ms 时序现象，保留地图安全检查。不得将本局作为正式样本或自动追加探索。

## 复核入口

[结果及原始摘要](V622-results.txt) · [校验清单](V622.sha256)。在证据根执行 sha256sum -c V622.sha256 和 sha256sum -c runs.sha256。后者覆盖 504 份文件。原件在 runs/B0J_87009/episode，含 frontier_explorer.log、nav_diagnostic、decision_*、metrics 和 process_cleanup_summary.txt，外层另有覆盖评估与清理文件。复算使用 python3 gate.py 87009 及 audit.py、term.py、bind.py、observe.py、final.py。goals.csv 的 odom 为反馈区间诊断量，效率指标以生产区间为准。大型原始证据未纳入 Git。

RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS

ACCEPTANCE_EVIDENCE_INTEGRITY: PASS（限本地原件）
