# TAG_CH2 第二章 Bookstore 校准 Pilot 79021

任务：`TAG_CH2-CH2-COVERAGE-REFERENCE-AND-REAL-CALIBRATION-PILOT`。`TASK_STATUS=COMPLETE（单次校准诊断及证据交付）`。本次是**一次校准性工程 Episode，非论文统计样本**。最终分类：`CH2_REAL_MAP_REGISTRATION_FAILED`；地图和 TF 数据采集成功，认证覆盖率 `COVERAGE_NOT_VERIFIED`。

## 冻结身份与次数

运行 Algorithm `b522dbb0f48bebe1c75eba7fd97ee79c6085cfac`，Explorer `11bf6c2a542d05c924d1902e1e72588f9932ece2`；二进制和 Manifest 来自 `/home/robot/TAG_CH2_CH2_CALIBRATION_20261212_DEPLOYMENT`，Jazzy Debug、`NDEBUG` 未作为验收捷径。镜像 ID `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`，runc/bridge、1 GiB shm、`:0`、只读 Xauthority、ROS domain 223。`CONFIGURED_RMW=<unset>`；容器内直接回读 `ACTUAL_RMW=rmw_fastrtps_cpp`。

`PREFLIGHT_CONTAINER_START_COUNT=1`（79020，无 Gazebo）；`BENCHMARK_START_COUNT=1`、`EXPLORER_START_CONFIRMED_COUNT=1`、`CALIBRATION_EPISODE_COUNT=1`（79021）；`FORMAL_RESEARCH_EPISODE_COUNT=0`；`RECOVERY_RETRY_COUNT=0`。两仓不修改算法数学、Currency、DP、SLAM、Nav2 或 Endgame 参数。冻结 Ours：M=12、K=8、Bq=3、Bdp=32、alpha=0.4、Lightweight on、Endgame off、S1、seed 42（静态记录；仿真 seed 应用仍未认证）。

## G0—G8 与真实闭合

G0/G1 主机和运行容器 X11 探针、镜像/挂载/用户环境比较通过；G2 Manifest 三项二进制 SHA 与实际构建身份相符，现场 ROS RMW 回读已保存；G3 唯一 Bookstore Benchmark 启动；G4 初次与 10 秒稳定 readiness 均 PASS，persistent 生命周期、时钟、LaserScan、地图、Costmap、TF 与两个 Nav2 Action 服务通过；G5 唯一 Explorer、算法、Collector 身份与 Ready、正式 ROS 参数回读 PASS；G6 Start 前门禁时间序列 PASS，唯一 Start 被接受；G7 23 次 Decision 后自然 `FRONTIER_EXHAUSTED`、返航 `RETURN_SUCCEEDED`；G8 应用层 Stop/IDLE、Oracle IDLE、各受控进程与 Collector Flush、容器删除核对通过。`run_exit=0 remove_exit=0 absent_exit=1`。

Gazebo `/world/default/pose/info` 回读唯一 `mogi_bot`：S1 世界位姿位置误差 0.003382 m，航向误差约 `4.71e-8` rad；回读时 ROS 仿真时间 36.01 s，Start TF 事件时间 36.16 s。此值是实际 Gazebo 主题，不是 S1 配置回填。

探索仿真时间 102.34 s、返航 24.71 s、总计 127.05 s；探索里程 51.666 m、返航 16.113 m、总计 67.779 m。11 个 Navigate 派发中，10 个前沿目标在后续重决策中以状态 5（取消）终结，返航目标 dispatch 11/UUID `cb4cd8d06c19912ebbd8c873301efa04` 以状态 4 成功；当前记录没有前沿导航严格成功次数。不能凭本次单 Episode 声称 Ours 优于其它算法。

两阶段实际参与证据：38 次 Planner 提交；`query_trace` 中 Phase 1 提交 25 次、Phase 2 提交 13 次，13 次 `selection_trace` 以 `RISK_SENSITIVITY` 选择 Phase 2 查询；23 个 B3_CURRENT、9 个 Lightweight 非认证估计被接纳（两阶段合计）；12 个 Decision 最终采用 Working Matrix 的 Final DP，5 个 Decision 标记 Lightweight 非认证输出。另有查询失败/诊断拒绝，不能把查询数单独视为方法有效性证明。详细逐次证据是 `episode/decision_*_traces.json`，未对算法性能作因果比较。

## 完整地图、资源开销与覆盖资格

Collector 保存 6 张无损 OccupancyGrid：Start 后第一张 36.35 s、中间 66.25/96.25 s、`FRONTIER_EXHAUSTED` 最近图 138.35 s、返航成功图 162.95 s、清理前最终图 163.70 s。探索终点与返航后数据 SHA 不同，说明返航期间地图确有更新；返航成功与清理前图数据相同。每张数据长度、完整原始 SHA、压缩 SHA 独立复验一致，六张 TF 对应状态均 PASS。最终图 360×401、0.05 m、144,360 个 int8 栅格；原始内容 SHA `a14d50022817bade3ff0c84b9b3693082007a11564a7bda69c05a9b6a5e2d9bf`。数据、元数据、数值 TF、Gazebo 位姿及原始日志的路径和 SHA 见 `TAG_CH2_CHAPTER2_CALIBRATION_EVIDENCE_INDEX.json`。

Collector 进程 CPU 36.47 s、峰值 RSS 80 MiB、最终 Flush 0.081 s、地图/TF artifact 共 31,450 bytes。实际探索与返航未观察到因 Collector 异常中断，Collector 状态 PASS；缺少同输入无 Collector 对照，**额外运行开销和算法影响不能定量认证**。Nav observer 单独记录 p95 回调 0.246 ms、丢弃 0，但不能代替 Collector 对照。

固定世界→map 候选变换由 Gazebo 初始位姿与 Start 时 `map→odom→base_footprint` 数值 TF 推得：yaw `2.65371775649` rad，平移 `(-1.78782070, 7.20839430)` m。原先固定的全静态障碍物边界与最终地图占据比较，3,181 点全局 95 分位残差 **0.63749 m**，四区 95 分位依次 **0.7844、0.5500、0.8403、0.4454 m**，均超过 0.10 m。额外的外墙诊断中位残差约 0.0398 m、95 分位约 0.2704 m；它提示部分结构对齐，但两区仍越界。全静态边界采样中 245 点落在未知地图、5 点落在地图外，2,233 点落在 SLAM 已知自由格。此残差混合了保守 Mesh 包围盒、地图未观测和可能的 SLAM/位姿误差，单次记录无法唯一归因。原资格门槛未调，未根据探索结果拟合更有利变换。

因此 `REGISTRATION_STATUS=NOT_VERIFIED`，`CERTIFIED_COVERAGE=null`，`COVERAGE_NOT_VERIFIED`。V2 主口径虽可复算为 59,221 格 / 148.0525 m²，但状态仍是 `BOOKSTORE_REFERENCE_REGION_LIMITED`；机器人中心辅助口径 39,522 格 / 98.805 m²。地图已知格数 71,435 只是 SLAM 地图自身计数，**不是**世界参考区覆盖率。

## 十问结论和下一步边界

|问题|本次结论|
|---|---|
|Q1 参考定义|静态墙内自由区域为建图主口径；S1 机器人中心可通行为辅助口径。|
|Q2 分母资格/面积|148.0525 m² 可复算，但 `LIMITED`，尚未正式认证。|
|Q3 完整最终地图|是；最终 144,360 个原始栅格及 origin/stamp/SHA 已保存复读。|
|Q4 真实配准|否；固定全结构残差 p95=0.63749 m，大于 0.10 m。|
|Q5 Gazebo 初始位姿|与 S1 一致，位置误差 0.003382 m。|
|Q6 覆盖率|`COVERAGE_NOT_VERIFIED`，不输出认证百分比。|
|Q7 Collector 影响|探索未中断，资源已量化；无对照，额外影响 `NOT_VERIFIED`。|
|Q8 Ours 探索返航|是；自然前沿耗尽、返航成功、Stop/Cleanup 完整。|
|Q9 正式 Heuristic/Ours 准入|否；参考/配准数据资格未通过，正式入口原 `FORMAL_REFERENCE_NOT_ADMITTED` 与 `FORMAL_EVIDENCE_GATE_NOT_IMPLEMENTED` 仍阻断。|
|Q10 能否启动正式对照|否。主要科学阻断是固定参考与真实地图的几何配准/分母资格；最小后续工作是只用本次已保存地图与静态几何，预先明确可核查的墙/障碍对应及误差边界，独立验证后实现正式数据准入门禁。不得补跑本次 Pilot。|

本次报告以可访问原件为准；E1 通用 `episode_final_admission=GRANTED_SYNTHETIC_ONLY` 是既有指标验证器字段，不能覆盖 E2 `CALIBRATION_ONLY / NOT_ADMITTED` 研究资格。原始证据在私有 Release `ch2-calibration-bookstore-79021`，远端下载件完整 SHA 与最终地图原始内容已回读通过，见证据索引。`CORE_READINESS_EVIDENCE_COMPLETE=PASS`；完整原件可读性通过，历史可选 probe 文件未产生，`FULL_DIAGNOSTIC_EVIDENCE_COMPLETE=PARTIAL_OPTIONAL_PROBE_NOT_PRODUCED`。

## 交付自审

`RUNTIME_DEPENDENCY_GIT_COVERAGE=PASS`：正式入口 `run_ch2_formal_bookstore.sh → capture_e2_runner.py → run_e2_experiment.sh → run_e1_online.sh → collect_episode_metrics.py` 及新地图/TF/Gazebo/配准工具、V2 参考文件、测试、配置验证器均在 Algorithm Git 中；Explorer 依赖在冻结 Explorer 仓库。Bookstore SDF、Nav2 配置、Jazzy 镜像和部署 Manifest 均有路径及 SHA/镜像 ID；真实原始地图和日志按私有 Release 归档，仓库不依赖未提交的自编写运行脚本。`ACCEPTANCE_EVIDENCE_INTEGRITY=PASS` 表示本合同所有开发、测试、单次 Pilot、负面分类和证据交付声明与实际原件一致；它**不**授予参考区域认证、配准 PASS 或正式对照实验资格。

Skill 自检：`SKILL_SOURCE_PATH=/home/robot/.agents/skills/tag-ch2-delivery/SKILL.md`，`SKILL_ACTIVE_PATH=/home/robot/tag_ch2_ws/.agents/skills/tag-ch2-delivery/SKILL.md`，两者经 realpath 指向同一文件；两者 SHA-256 均 `1f5869bfe21f08498673e081fb62416ffa93b826e05d0a3b28a773772c2007f2`，`SKILL_CONTENT_MATCH=PASS`，`SKILL_POLICY_MARKER_FOUND=PASS`，本会话已完整读取，`SKILL_RUNTIME_ACTIVATION=READ_IN_SESSION`。交付代码与报告仅纳入本任务文件；开始时已有的 E1 未跟踪报告及旧 Debug 日志保持原状。
