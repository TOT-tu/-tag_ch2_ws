# TAG_CH2-C4-3-CASE-REFERENCE-AND-RISK-5

状态：`INCOMPLETE（工程执行与证据交付完成；真实不可达关系使完整有限 L3 矩阵不具备资格，Policy A/B 风险验证未执行）`

本轮只使用指定的 EP01 `RUN3_ATTEMPT_02` M7 Problem。没有启动 Explorer、
Benchmark/Gazebo 或 `NavigateToPose`；受控参考环境启动一次，正式执行 49 条
`ComputePathToPose`，未重试、未重复关系、未更换 Problem。

## 1. 案例、授权与源码身份

| 项目 | 实际值 |
|---|---|
| Problem ID | `73424c9c765d2b6b791379f40a003f0ebd801f8b90c9b038141feff235867432` |
| Manifest SHA-256 | `aca52f5fe388fe7b32822e35ce517b5e0d2a8d5783fbc2645868a62193bb0a89` |
| M / K / 合法关系 | 7 / 4 / 49 |
| 采集身份 | EP01 / RUN3_ATTEMPT_02 / run 43002 / session `frontier-explorer-1795694823250373807-1` / batch 3 / capture line 3 |
| 运行源码 `SHA_cr5_run` | `5297b5eec8ab6fadf6d0a37e8901d037935fc011` |
| 运行后证据包装修复 | `b798e167b36115efbb52d6b84f8024dd878423a6`、`f67e85b00c45e7e219efdae7b5fe99ca86d91c76` |
| Explorer 生产 revision | `37db975e0ec26cba504a194b0d5dad2a22d6d012` |
| Docker image ID | `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59` |
| Controlled / Graph probe SHA | `34d364c...ac2db` / `26314abc...e2424e8b` |

授权文件同时绑定了 episode、attempt、session、capture event、Problem 和 Manifest，未以
`run_id` 单独识别 EP01。正式入口固定使用
`/home/robot/TAG_CH2_REFERENCE_AUTHORIZATION_REGISTRY.json`；授权以 Problem ID 与
Manifest 组合登记为 `CONSUMED`，改变任务号、输出目录或 Batch 不会恢复权限。查询循环
期限由冻结授权传入实际 Coordinator，值为 4800 秒。

## 2. 生产门禁与 EP05 离线诊断

G1—G5 均实际通过，结构化结果见
`TAG_CH2_C4_3_CASE_REFERENCE_AND_RISK_5_ARTIFACTS/CR5_PRODUCTION_GATE_TEST_RESULT.json`：

- G1：正式 Shell 的 M7 预检冻结同一授权字节；缺失/损坏台账及跨任务重复 Problem 被拒绝；
- G2：M6 预算错误被拒绝，Coordinator 期限耗尽后不再调用 Runner；M7 正式入口得到49和4800；
- G3：正式清理脚本只接受成功 Docker 列表查询，查询失败的空输出被拒绝；
- G4：风险包装器拒绝双向目录重叠，实际 `docker run` 参数使用核验后的镜像 ID；
- G5：无效 SUCCESS 代价通过实际 Coordinator 证据门禁传播为失败且不提交 attempt。

受影响回归 `test_c3_batch_coordinator.py` 的 T1—T8/F1/F2 及
`test_c3_full_m2.py` 的 T1—T6 全部通过。

EP05 M6 离线诊断读取11条原始 attempt：6条进入节点6的关系均为 SUCCESS，5条从节点6
出发的关系均为终态 ABORTED、错误码208、`L2_BASELINE_VERIFIED` 的
`NO_VALID_PATH`。节点6在原始 OccupancyGrid 为 `-1`，原始及受控 Costmap 均为255；成功
进入节点6的保存路径末端偏差均为0。每条关系查询前后 H0、Map Source 与 Planner 存活
证据均正常，因此当前结论为 `SUPPORTED_HYPOTHESIS`：未知/255端点与规划方向不对称
相关，但保存证据不能独立证明 Navfn 内部拒绝机制。新增 Action 数为0。

## 3. 真实参考查询结果

| 指标 | 实际结果 |
|---|---:|
| 受控环境启动尝试 | 1 |
| Coordinator 调用 | 1 |
| Runner 调用 | 49 |
| 已确认 Action 提交 | 49 |
| `SUCCESS` | 43 |
| 可信 `NO_VALID_PATH` | 6 |
| 其他失败 / `NOT_RUN` | 0 / 0 |
| 重复提交 | 0 |
| 查询循环耗时 | 313.44527696300065 s |
| 期限耗尽 | 否 |
| Batch 完成 / recovery required | 是 / 否 |
| 受控环境内清理 | PASS |
| 外层容器清理 | PASS（删除后成功查询确认不存在） |

6条不可达关系为 `1→2`、`1→3`、`1→4`、`1→5`、`1→6`、`1→7`。它们均保留真实
Action终态、原始Audit、H0恢复和进程存活证据，未被改写、删除或重跑。

## 4. L3 与风险资格

正式 C3 构建器在完整49条证据上实际返回非零并拒绝：

`REFERENCE_COSTS_INCOMPLETE: formal candidate requires every directed relation to have a finite cost`

因此：

- `relation_accounting_complete = true`；
- `query_coverage_complete = true`；
- `all_reference_costs_valid = false`（43/49）；
- L3：`NOT_QUALIFIED_REFERENCE_COSTS_INCOMPLETE`；
- Reference Matrix ID：`null`；
- Policy A/B Worker、独立 Audit 与资格：`NOT_RUN_L3_BLOCKED`。

没有用启发式值补齐关系，也没有修改 L3 合同或为风险资格强行放行。离线证据整理修复
只修正 ROS domain 的实际提取、正式清理状态文件和错误文本的 M² 表述；运行源码身份仍为
`5297b5e...`，原始49条 Action 结果未修改。

## 5. 归档与交付

EP04 M7 的16个正式 Reference/L3/风险内容文件已从稳定归档逐字节复制到本轮 Git
artifacts，并与原归档 `SHA256SUMS` 中对应内容摘要全部一致。原归档清单包含一个历史
自引用条目：清单内记录自身为 `c50a3c...`，实际清单字节摘要为 `6f297f...`；本轮不修改
历史清单，仅如实记录该元数据异常，其他16项均匹配。

EP01 原始路径点、完整49份 attempt、ROS日志和地图保留在仓库外：

- `/home/robot/TAG_CH2_C4_3_CASE_REFERENCE_AND_RISK_5_20261128_EP01_M7_RUN1`；
- `/home/robot/TAG_CH2_C4_3_CASE_REFERENCE_AND_RISK_5_FORMAL_EVIDENCE_20261128_V3`。

Git 中提交紧凑逐关系 CSV、部署/清理/L3拒绝摘要、原始文件 SHA-256 索引、完整验收追溯
以及 EP04 小型正式数据。最终结构化结论为
`TAG_CH2_C4_3_CASE_REFERENCE_AND_RISK_5_TEST_RESULT.json`。

`RUNTIME_DEPENDENCY_GIT_COVERAGE=PASS`：正式 Shell、授权/台账、Coordinator期限、清理、
风险包装、离线诊断、摘要工具和测试均纳入 Git；第三方镜像/ROS与大型原始证据按规范保留
仓库外并记录身份。

`ACCEPTANCE_EVIDENCE_INTEGRITY=PASS`：CR5-T1—T6 的逐项入口、断言、实际观察、证据范围
和路径见结构化结果 `acceptance_trace`。T5 的 PASS 表示“对真实不完整参考关系正确拒绝
资格”，不表示 L3 或风险 READY。

持续保持：

`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`

`DATASET_ADMISSION=NOT_GRANTED`

`FORMAL_THESIS_STATISTICS=NOT_AUTHORIZED`

最终 evidence commit 为包含本报告的 Git 对象；完整 SHA、远端 HEAD 和双仓工作区状态在
任务最终交付回复中报告，避免文档自引用提交摘要造成不可解的循环。
