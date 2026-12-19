# V6.29 离线诊断与论文交接

2026-12-19。当前任务只复算历史数据并归档。没有新仿真、Start、Action 或正式样本。建议停止围绕单局调整参数，先把正式实验接口与采集程序做完。

## 论文可以使用哪些材料

研究对象是新版基于最大可行访问视距和多因素首目标决策的前沿探索方法。正文从创新点文档 2.1 开始读。按实验台账区分原生 O 与 P/A/D/J，论文中明确参数是已实现、工程试值还是拟冻结。旧版有限预算路径代价精化、选择性查询与历史回退只作为演变背景。不要把工程局写入正式实验表，也不能将不同版本间的单局差异解释为因果效应。第三方文献需要另行核实，不从工程日志推导参考文献。

|核查对象|源码位置|
|---|---|
|完整有向关系、可行视距及选择|Algorithm 的 src/tag_ch2_path_refinement/src/tag_ch2_full_plancost.cpp 和 tag_ch2_decision_cycle.cpp|
|构建等待、首次冻结及发布复核|Algorithm 的 src/tag_ch2_ros_adapter/src/tag_ch2_matrix_start.hpp、tag_ch2_online_decision_node.cpp|
|地图有效性、规划提交与诊断截断|同目录 tag_ch2_online_admission.cpp、tag_ch2_real_decision_oracle.cpp|
|前沿目标资格、局部图时钟与派发|Explorer 的 src/frontier_explorer_core_frontiers.cpp、frontier_local_grid.hpp、frontier_explorer_core_dispatch.cpp|
|运行与指标|Algorithm 的 scripts/e2/run_ch2_formal_bookstore.sh、scripts/e1/run_e1_online.sh、scripts/e2/finalize_episode_metrics.py|

## 地图与返航诊断

以下区间从首个决策请求到首次返航派发前，以日志墙钟计算。StaticLayer 只在调整栅格时打印相应消息。相邻间隔不能当作地图发布周期或传输延迟。后两列统计完整 benchmark.log 的文本出现次数，不是失败局数。

|工程局|调整消息数|相邻间隔中位数（秒）|规划请求确认超时|停止跟踪路径时未获结果|
|---|---:|---:|---:|---:|
|87007|35|0.667|0|7|
|87009|36|1.000|0|12|
|87011|59|0.831|0|9|
|87013|27|0.667|1|9|

87013 从 WAIT 到下一条 StaticLayer 调整日志的墙时间，D2 为 103.90 ms、D3 为 3203.92 ms、D5 为 487.77 ms。D3 实际只等了 224.96 ms 就读取到对齐的代价图，D2 则在出现调整日志后仍到期。这说明不能用调整日志决定应该等几毫秒。D5 在冻结后 22.43 ms 发现变化，也不能推出增加相同等待时长即可解决。保留 1 秒回看与最高 400 ms 工程预算，将等待开销计入总决策时间。

四局仅 87013 记录到指定的 compute_path_to_pose 确认超时，发生于返航，派发 12 中止后派发 13 成功。其余三局也有停止跟踪路径时未获结果的日志，该报错本身不足以判定导航目标未闭合。按 UUID、终态和清理证据判断。没有证据把返航异常归因于矩阵等待。当前不改变 Nav2 超时或重试合同。

## 原件与复算边界

v629/originals.tar.gz 为 ORIGINAL_LOG 和原始 JSON 的无损副本，内含四个工程局的 222 份选定文件。包括 episode 顶层日志、决策与 traces、运行身份、部分就绪、参数、清理和覆盖率指标，清单 originals.csv 逐项列原路径、长度与 SHA-256。四个目录均核实原件可读，逐项对照各自 runs.sha256。独立预检、全量地图、速度轨迹及历史其它局未包含。CORE_READINESS_EVIDENCE_COMPLETE 与 FULL_DIAGNOSTIC_EVIDENCE_COMPLETE 均为 PARTIAL，不能声称完整原始科研证据已归档。每局 RMW 与运行 SHA 见各自 runtime_environment_fingerprint.json。文档提交不替换运行身份。

在干净临时目录复制 v629 内容，执行 tar -xzf originals.tar.gz，再执行 python3 diagnose.py | diff - result.log。脚本校验所有副本并复算日志。表格为 REPORT_SUMMARY。87013 的逐批与窗口数据另见 v628/timing.csv 和 windows.csv。本任务仅验收离线归档范围。
