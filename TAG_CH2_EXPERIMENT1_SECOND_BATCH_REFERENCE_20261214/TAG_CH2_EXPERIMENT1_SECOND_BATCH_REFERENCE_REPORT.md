# TAG_CH2-EXPERIMENT1-SECOND-BATCH-C2C3-REFERENCE-CONSTRUCTION-V1

状态：`COMPLETE_PENDING_GPT_REVIEW`。本交付构造的是实验一第二批受控参考规划关系，不是风险评价结果，也不是方法优越性证明。

## 结论摘要

16/16 Problem 完成独立 C2 Context 和 C3 M² 批次；计划与实际提交均为 670/670。状态计数：`SUCCESS=635`、`NO_VALID_PATH=35`、`TIMEOUT=0`、其它=0。独立路径长度和统一代价复算通过 635/635 个有有限代价的关系。

所有批次的 `source_map_association=NOT_VERIFIED`、`formal_l3_qualification=NOT_GRANTED`；因此本数据集仅可作为实验一参考关系输入候选，不能直接宣称严格同源或论文质量已验证。

## Stage A：Bookstore 96103

Exporter 的 `UNEXPECTED_EXPORTER_EXIT` 与保存的进程日志/清理结果一致：SIGINT 后进程正常退出，returncode=0，无 crash/backtrace 证据；这是 Runner 的终止分类与正常清理时序不一致。30 个事件是累计流，最终池容量为 24，保留事件为固定容量集合；无队列拒绝，6 个入选事件全部在保留集合中，逐个严格 Loader PASS。

## C2/C3 边界

每个 Problem 均建立独立 Context；每个批次单飞行 Action、查询后 H0 恢复 PASS、批次完成 PASS、清理 PASS。`NO_VALID_PATH` 保留为可信失败终态，不伪造 cost；不生成正式 `reference_matrix`，不授予 L3。

## 实验三离线修复

以 V3 起点库为权威源，修复派生正式清单遗漏 `BOOKSTORE_S1_R1` 的不一致；保留原 `BOOKSTORE_S1` 暂停，不增加 S2，不启动实验三。

## Q1–Q12 审查回答

- Q1：96103 的 `UNEXPECTED_EXPORTER_EXIT` 由正常 SIGINT 清理后的 Runner 终止分类不一致造成；没有 crash 证据，不影响 6 个入选 Problem。`HISTORICAL_EVIDENCE_REVALIDATED`。
- Q2：30 是累计 Candidate 事件，24 是最终快照池容量；无队列拒绝，6 个入选事件全部在 24 个保留事件内。`REAL_ROS_VERIFIED` + `HISTORICAL_EVIDENCE_REVALIDATED`。
- Q3：16/16 通过受控查询准入，无排除项。`REAL_ROS_VERIFIED`。
- Q4：16/16 建立独立 C2 Context，图身份、Planner、H0 前后检查均通过。`REAL_ROS_VERIFIED`。
- Q5：670/670 次 ComputePathToPose；`SUCCESS=635`、`NO_VALID_PATH=35`、`TIMEOUT=0`、其它=0。`REAL_ROS_VERIFIED`。
- Q6：未发现不确定终态、H0 恢复失败、重复 Query 或证据覆盖缺失；每批 cleanup PASS。`REAL_ROS_VERIFIED` + `OFFLINE_VERIFIED`。
- Q7：M=12 的 144/144 关系完整执行，墙钟约 1734.952s。`REAL_ROS_VERIFIED`。
- Q8：635 个 SUCCESS 关系完成独立路径长度和统一代价复算，全部 PASS；NO_VALID_PATH 不生成有限代价。`OFFLINE_VERIFIED`。
- Q9：严格地图同源及 L3 仍为 `NOT_VERIFIED`/`NOT_GRANTED`，没有不当升级。`OFFLINE_VERIFIED`。
- Q10：已形成 670 行第二批关系数据集，可供实验一风险评价程序审查读取；尚未运行风险评价。`OFFLINE_VERIFIED`。
- Q11：已按 V3 离线修复起点清单，加入 `BOOKSTORE_S1_R1`，保留 `BOOKSTORE_S1` 暂停；未启动实验三。`OFFLINE_VERIFIED`。
- Q12：GPT 审查通过后可开展实验一第二批风险评价；本轮不自动开展实验二。`NOT_RUN`（后续阶段）。

## 运行身份

Algorithm 实际查询 SHA：`deef79f88b4c0a036cebf4569c8d6a9e5a6fe917`；Explorer：`11bf6c2a542d05c924d1902e1e72588f9932ece2`；镜像：`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`；受控探针 SHA：`cd90d5353897efae1868e081789549dd77f75fc7b6ec6c900b9eee7b9bc675ff`。大型原始 C2/C3 目录保存在仓库外：`/home/robot/TAG_CH2_EXPERIMENT1_SECOND_BATCH_REFERENCE_20261214_RAW`。

运行计数：Gazebo=0，Explorer Start=0，NavigateToPose=0，真实 C2/C3 Context=16，真实 C3 Batch=16。原始批次目录为 root 容器生成；通过同镜像 root 只读回读和 SHA 绑定验证，宿主普通 UID 对部分嵌套原始目录不可读，记录为 `HOST_RAW_READABILITY=INACCESSIBLE_ROOT_ONLY`，不将其误报为普通用户可读。

RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS（正式入口、冻结计划生成器、查询 wrapper、部署身份绑定器、审计器、交付构造器和测试均纳入本次 Algorithm Git 提交；ROS 镜像、部署探针、C1/C2/C3 大型原始目录为外部已记录依赖）。

ACCEPTANCE_EVIDENCE_INTEGRITY: PASS（真实批次状态、关系覆盖、源身份、独立复算和边界声明均由对应生产入口及结构化证据支持；未把空测试或文件存在替代运行行为）。

Skill：`SKILL_SOURCE_PATH=/home/robot/.agents/skills/tag-ch2-delivery/SKILL.md`；`SKILL_ACTIVE_PATH=/home/robot/tag_ch2_ws/.agents/skills/tag-ch2-delivery/SKILL.md`；两者内容 SHA 已核对一致；`SKILL_RUNTIME_ACTIVATION=UNVERIFIED`。

## 下一步边界

允许 GPT 审查后再决定是否开展实验一风险评价；不自动开展实验二或实验三。该参考数据不证明旧决策在更新地图下严格最优，也不证明算法性能优越性。
