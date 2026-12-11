# TAG_CH2-E2-LIGHTWEIGHT-PRODUCTION-IMPLEMENTATION-AND-BOOKSTORE-PILOT

工程结果：`LIGHTWEIGHT_BOOKSTORE_FULL_EXPLORATION_COMPLETED`。
交付状态：COMPLETE（正式交付；等待独立审查）。

## 真实结果

运行身份 75001，独立 Preflight 身份 75002。Bookstore 启动尝试 1 次、Explorer Start 确认送达 1 次、工程 Episode 1 次，正式论文 Episode 0 次。没有第二次 Bookstore。

自然完成链为 `FRONTIER_EXHAUSTED → RETURN_SUCCEEDED → STOP(IDLE) → CLEANUP`。原始边界事件的仿真时间分别为 Start=29.55 s、耗尽=117.71 s、返航成功=140.64 s。探索 88.16 s / 47.0359 m，返航 22.93 s / 13.0588 m，总计 111.09 s / 60.0947 m；距离来自原始 odometry 与边界时间插值。外层执行约 239.76 秒墙钟（包括准备、运行及清理）。

| 项目 | 本次实际观察 |
|---|---:|
| Ours Decision | 17 |
| 有效最终输出 / Working Matrix 采用 | 10 |
| 最终 Strict Currency 输出 | 4 |
| 最终 Lightweight 非认证输出 | 6 |
| Planner 实际提交 / 终态 | 27 / 27 |
| B3_CURRENT 采用 | 12 |
| LIGHTWEIGHT_NONCERTIFIED_ESTIMATE 采用 | 15 |
| Phase 1 / Phase 2 查询 | 15 / 12 |
| 代价接纳记录 / 实际数值变化 | 27 / 22（另 5 次代价值相同） |
| Input Refresh 重入 | 6 |
| 其它未提交的查询失败 | 1（Decision 8） |
| 导航 Goal | 11：10 个前沿 Goal + 1 个返航 Goal |
| NavigateToPose 终态 | SUCCEEDED 1、CANCELED 9、ABORTED 1 |
| Baseline fallback / refreeze | 0 / 0 |
| 连续恢复耗尽 | 未发生 |

27 条 Planner 查询均为成功 Action 的结果；B3 原始资格为 SUCCESS 12、STALE 15。STALE 被独立 Lightweight 门禁接纳，保留旧 Snapshot 身份和 Raw 变化记录。没有将它们标记为 B3_CURRENT。全部 Decision 的实际提交数不超过 Bq=3；Bdp=32、alpha=0.4、M=12、K=8、max_refreezes=0 及原 Input Refresh 配置均通过现有参数/预算门禁。候选不足时沿用现有有效视距规则。

## Ours 两阶段方法的实际参与

12 次 Phase 2 均记录为 `RISK_SENSITIVITY`，有非空 Candidate 风险、敏感性、优先级及 selected edge。12 个实际选中关系的 Risk×Sensitivity 与记录优先级在日志精度范围内一致。

例：Decision 12、关系 7→6，risk=0.369221、sensitivity=120.658、priority=44.5495；同一选择记录中其它有限候选优先级为 4.42143、11.3453、21.1448，选中关系优先级最高。该 Decision 的矩阵更新和 Final DP 采用均有原始 trace。10 次成功输出采用 `FINAL_DP_RESULT / WORKING`；最终 DP 使用已经计算的 CACHE_HIT 结果，不能把缓存复用误写为又执行了一次 DP。

`OURS_METHOD_PARTICIPATION=OBSERVED`。这证明本次工程运行实际执行了风险—敏感性精化并参与排序；不证明旧路径当前最优、首目标质量或论文性能优势。

## Currency 与导航异常

Raw 变化有 45 条门禁观测记录（含同一 Decision 的多个时点）。6 次最终输出在 Raw 变化后获得非认证资格并实际派发，表明本次 Raw-only 连续废弃已被绕开；没有发生 Currency 恢复耗尽。7 次未输出 Decision 中，6 次按原机制进入 Input Refresh，另一次是提交前 Occupancy 变化，未提交规划 Action，后续重决策恢复。

不能将全部变化合并为 Raw-only：Decision 3/10 为 Occupancy+Geometry 变化，6/13 为 Occupancy 变化，11 为 Geometry 变化，14 为提交前 Occupancy+Raw 变化；Decision 8 为提交前 Occupancy 变化。相关请求均被拒绝或刷新，没有放宽这些硬条件。

9 次取消有原 Preemption/自然结束流程记录。前沿 dispatch 3 出现 ABORTED：benchmark.log 中 BT Navigator 记录 `Timed out while waiting for action server to acknowledge goal request for compute_path_to_pose`，随后记录 Goal failed；Explorer 保留终态并重新决策，后续 dispatch 4 正常派发。该日志支持直接失败阶段，尚不足以确定确认超时的深层根因，不能归因于 Currency 或宣称已修复 Nav2。

原有 PRE_SUBMIT_CURRENCY 诊断仍保存 Strict 转换视图，部分 Raw-only 获准提交同时记录 decision_hard_invalid=true。因此 JSON 中 21 条 hard-invalidation 观测不等于 21 次实际拒绝；实际拒绝和结果接纳以 query trace、Decision audit 及派发记录判定。原始 closure 的 Stop 摘要是在控制 Stop 前采集，仍显示 INITIALIZATION；实际 Stop/Idle 依据 cleanup_stop.log 与后续 Explorer 控制事件，不用旧摘要替代。

## G0—G8 与身份

G0 历史对照、G1 宿主 xdpyinfo/容器 glxinfo、G2 SHA/Manifest/二进制、G3 独立 Bookstore、G4 Persistent GetState 与 10 秒稳定复查、G5 唯一节点及记录器、G6 实际参数回读与一次 Start、G7 原有监控与预算、G8 Stop/Oracle/进程/容器清理均有本次原件。

- Algorithm 运行 SHA：`eef5fb82be31e2970b41e5d54d00cec9ae3e2388`。
- Explorer 运行 SHA：`710f176b0d9be26884a2e92ab73b613b6922eb30`。
- 镜像 ID：`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`；Jazzy Debug。
- runc、bridge、1 GiB shm、Domain 223、ROS_LOCALHOST_ONLY=0。图形探测为 llvmpipe，不宣称 GPU 加速。
- CONFIGURED_RMW=<unset>；ACTUAL_RMW=rmw_fastrtps_cpp（Capture 现场查询）。
- 参数 readback=PASS，Lightweight=true；Start 回读先于发送，返回 accepted=true。
- 运行 UID/GID=0/0，证据宿主 UID/GID=1000/1000；Capture 完成限定目录所有权导出，原件可读。
- application_stop=CONFIRMED，IDLE confirmed，ORACLE_IDLE_CONFIRMED，所有受控进程清理确认；docker rm=0，删除后 inspect=1，无运行容器残留。

74003 使用 host networking，本轮按运行指南冻结配置采用 bridge；独立一次工程运行不构成同条件性能比较。可以保留此默认关闭的受控工程实现，但不能据此批准论文统计结论。

## 证据与下一步

原始目录：`/home/robot/TAG_CH2_E2_LIGHTWEIGHT_BOOKSTORE_75001_EVIDENCE/attempt_01`。
小型原件、测试日志和派生统计：`TAG_CH2_E2_LIGHTWEIGHT_BOOKSTORE_PILOT_EVIDENCE/`。
全量运行证据归档：[GitHub Release](https://github.com/TOT-tu/-tag_ch2_ws/releases/tag/lightweight-bookstore-75001)。归档 SHA-256：`097af1231fedbb346d21a782799086b923a67bfc7565a95aabdaee5b66062d80`。

归档已实际从 GitHub 下载、解包并与原始 attempt_01 逐文件比较一致；仅排除 Unix socket。CORE_READINESS_EVIDENCE_COMPLETE=true。FULL_DIAGNOSTIC_EVIDENCE_COMPLETE=false：原始索引中九个旧版文件名未生成；其中 per-decision traces 替代独立 Currency/Selection/Working JSONL，navigation status/feedback 位于 nav_diagnostic，readiness-only 结果在正式探索中不适用。另未连续采样 CPU/内存；运行中单次 Docker 采样约 CPU 815%、内存使用 3.51 GiB。这些限制不被包装为缺失文件 PASS，也不替代当前任务已具备的原始门禁、方法、导航和闭合证据。

唯一最小修改建议：让 PRE_SUBMIT_CURRENCY 的诊断明确标记本次实际策略资格，避免 Strict 诊断视图被误读为实际拒绝；保持现有准入与导航行为冻结。本轮不自动实施此后续建议，也不启动第二次 Pilot 或论文实验。
