# TAG_CH2-E2-LIGHTWEIGHT-PRODUCTION-IMPLEMENTATION-AND-BOOKSTORE-PILOT

状态：COMPLETE（正式交付；等待独立审查）。

## 验收矩阵（由开始开发前清单逐项更新）

| 要求 | 生产入口/实现 | 输入及实际断言目标 | 状态 |
|---|---|---|---|
| T1 Strict | admit_cost / RealRosDecisionOracle / run_decision_cycle | 默认关闭；Raw-only 仍拒绝；原 B3_costmap_change_hard_invalidates + LW_T1 | PASS |
| T2 Lightweight | 集中 Raw-only predicate、risk/cost admission、Oracle bridge、Final DP | LW_T2/initial freeze/Final Output 反例；非认证资格进入 Working Matrix，保留 Raw=true；真实 6 次输出 | PASS |
| T3 硬反例 | 同上生产路径 | LW_T3：Candidate、Occupancy、Epoch/Geometry、Action、Cleanup、Fence、超龄、NaN 拒绝 | PASS |
| T4 正常回归 | Oracle / Decision Cycle | LW_T4：相同首目标、查询数、DP 数、矩阵版本；Strict 行为保留 | PASS |
| T5 预算/接口 | 在线 node、launch、E1/E2、Explorer | 参数/转发/Explorer 回归 + 实际参数回读；实际接收带非认证标记结果；Bq3/Bdp32/refreeze0/refresh 不变 | PASS |
| Jazzy Debug | 当前镜像与双仓源码 | 三包构建，编译数据库无 NDEBUG；核心17/17、Adapter6/6、节点链3/3、Explorer11/11 | PASS |
| G0—G8 / 唯一 Pilot | Capture→E2→E1 | Preflight、Persistent、稳定检查、一次 Start、自然完成、Stop/Idle、Cleanup | PASS |
| Git 交付 | 双仓 main/tag-ch2-dev | 显式提交、普通推送、远端身份回读；原始证据 Release 内容回读 | PASS |

起始 Algorithm 本地与远端：2b0674b3ed93d80d77c9ea3634cd6e1f063bf219。
Explorer：ec26b870c93dc75aa5c8e33da1f51a1a8bfa81e5。

实现边界：仅稳定 Raw-only 观测允许非认证估计；不确定 Fence 一律拒绝。

## 当前实现与验证进度

- 生产开关默认 false；E2、E1、Launch、Node 及实际参数回读链已接入。仅 TWO_STAGE_OURS_ONLINE 可显式启用。
- 集中 `lightweight_raw_only_eligible()` 要求 Raw=true、STALE、稳定 Fence，以及所有其它硬条件满足。
- `admit_cost()` 保留真实观测，新增独立非认证资格；`admit_risk()` 明确返回冻结风险证据等级；Oracle 初始 Freeze、查询前、查询完成和最终输出均已接入策略。
- Working Matrix 的更新原因保存证据等级；Final Output 在 Raw 更新后降为非认证，即使旧查询原先 B3_CURRENT。
- Explorer 消息携带 `lightweight_noncertified_estimate`，原身份、当前目标有效性及 Cleanup 门禁继续执行。
- 冻结源码后实际完成核心 17/17、受影响 Adapter 6/6、额外生产节点链 3/3、Explorer 11/11；Oracle 内新增四项行为测试，合计 34/34；均为 SYNTHETIC_TEST，不冒充真实 ROS 探索。
- 参数回读测试 12/12、CLI 合同 2/2、E2→E1 转发 6/6、Pilot 原始证据分析器 1/1 通过。

运行源码冻结提交（与最后报告/证据提交 HEAD 分开）：
Algorithm `eef5fb82be31e2970b41e5d54d00cec9ae3e2388`；Explorer `710f176b0d9be26884a2e92ab73b613b6922eb30`。
构建与原始测试日志：`/home/robot/TAG_CH2_LIGHTWEIGHT_VALIDATION_jUPUmL`。
Pilot 证据父目录：`/home/robot/TAG_CH2_E2_LIGHTWEIGHT_BOOKSTORE_75001_EVIDENCE`。

## 复验命令与实际证据

构建：在冻结 Jazzy 镜像中只读挂载双仓源码，以 `bash scripts/e2/verify_lightweight_production.sh /validation` 构建；容器内 /validation 对应上述宿主构建目录。核心与 Explorer 使用完整 CTest；Adapter 使用脚本内明确的受影响 6 项，再执行 `ctest --test-dir /validation/build/tag_ch2_ros_adapter -R 'test_tag_ch2_(deterministic_ros_chain|two_consecutive_currency_recovery|six_consecutive_currency_recovery)$' --output-on-failure`。

原始结果分别为 `core_ctest.log`、`adapter_ctest.log`、`node_chain_ctest.log`、`explorer_ctest.log`；`oracle_cases.log` 含 34 个实际案例名称及 PASS 输出。小型原件均收入本仓库 `TAG_CH2_E2_LIGHTWEIGHT_BOOKSTORE_PILOT_EVIDENCE/`。Python 验证入口为 `scripts/e1/test_prestart_parameter_gate.py`、`scripts/e1/test_prestart_parameter_gate_cli.py`、`scripts/e2/test_preflight_forwarding.py`、`scripts/e2/test_analyze_lightweight_pilot.py`。

恢复记录：开发中修复了旧测试总数断言；一次验证脚本运行中更新导致 Shell 读取偏移错误，稳定脚本后重跑通过；扩展节点测试曾与身份重建重叠而观察到混合旧新身份，构建结束后串行 3/3 通过。无论这些开发验证失败还是修复，均未增加 Bookstore 次数。没有改动已验收数学公式、Nav2 参数或刷新预算。

正式运行命令：`bash scripts/e2/run_lightweight_bookstore_pilot.sh --preflight /home/robot/TAG_CH2_LIGHTWEIGHT_VALIDATION_jUPUmL /home/robot/TAG_CH2_E2_LIGHTWEIGHT_BOOKSTORE_75001_EVIDENCE/preflight_75002 75002`；随后同入口使用 `--real-execution-authorized`、输出 `attempt_01`、身份 `75001`。入口实际使用 Capture→E2→E1。结果详见 Pilot 报告与 JSON。

## 交付完整性

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

正式入口、两仓 C++ 源码/消息、Launch、E1/E2 参数转发及验证器、固定 YAML/预算配置、测试和后处理分析器均受 Git 跟踪；原有依赖来自基准提交，新修改来自运行冻结提交，后处理及报告来自最终证据提交。构建/install/原始数据位于仓库外，获取与重建方式、镜像 ID、双仓完整运行 SHA、二进制 Manifest 和 Release 已记录；无正式流程依赖未提交的自编写临时脚本。开始时的五个无关未跟踪文件保持不变。

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`

当前任务要求分别由合成生产回归与唯一真实 Pilot 覆盖；真实方法参与、自然完成、返航、Idle、Oracle 和容器删除均有本次原始证据。质量验证仍为 REFERENCE_NOT_AVAILABLE，工程成功不授予论文结论。Release 归档远程下载 SHA 一致，并将下载解包后的 attempt_01 与原始目录逐文件比较一致；唯一排除项是不能归档的 control_session.sock。

SKILL_SOURCE_PATH=`/home/robot/tag_ch2_ws/.agents/skills/tag-ch2-delivery/SKILL.md`；SKILL_ACTIVE_PATH=`/home/robot/.agents/skills/tag-ch2-delivery/SKILL.md`，realpath 指向同一已跟踪文件。两者 SHA-256=`1f5869bfe21f08498673e081fb62416ffa93b826e05d0a3b28a773772c2007f2`，已完整读取并核对策略标记及内容一致性。SKILL_READ_IN_THIS_SESSION=true；SKILL_RUNTIME_ACTIVATION=UNVERIFIED（无法独立验证自动插件加载机制）。
