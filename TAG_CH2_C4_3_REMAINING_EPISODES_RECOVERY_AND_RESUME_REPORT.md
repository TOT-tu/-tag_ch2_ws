# TAG_CH2-C4-3-REMAINING-EPISODES-RECOVERY-AND-RESUME

## 状态

`COMPLETE`（本任务授权的 EP03—EP06 采样执行及有界恢复已完成；选中案例仍须 GPT 逐案例审查，未授予参考数据或数据集资格）。本报告不是 C3/C4 参考查询或风险数据资格结论。

## 1. 身份与范围

| 项目 | 实际值 |
|---|---|
| 算法运行源码 SHA | `0ae91a1d5b61f89af9ca9c78c02e8a5dd46ab2e9` |
| Explorer 冻结 revision | `37db975e0ec26cba504a194b0d5dad2a22d6d012` |
| 算法仓库本地 HEAD（本报告提交前） | `0ae91a1d5b61f89af9ca9c78c02e8a5dd46ab2e9` |
| 正式入口 | `scripts/c4/run_c4_3_single_episode_capture.sh` |
| 身份登记器 | `/home/robot/TAG_CH2_RUN_ID_REGISTRY.json`（外部运行状态，不提交） |
| 运行身份策略 | `TAG_CH2_BOUNDED_RECOVERY_POLICY_V1` |

本轮只复用既定 Jazzy Docker/Explorer 部署；不重建 Explorer，不修改生产算法，不执行 `ComputePathToPose`、参考查询、风险导出或 L3 认证。

## 2. 有界恢复与身份门禁

EP02 初次运行错误复用了 EP01 的 `run_id=43002`。该次运行的 3 条记录和原始日志完整保留为 `IDENTITY_CONFLICT_PENDING_REVIEW`，没有覆盖或重写。用户随后明确授权一次重试，使用唯一 `run_id=43020`；重试取得 3 条严格 C1 有效 Problem（M=2、6、7），并完成 Stop、进程和容器清理。

新的身份门禁 `scripts/c4/check_and_reserve_run_identity.py` 在正式 Docker 创建前登记 run ID，扫描历史证据和外部登记器；重复 ID 返回非零并阻断启动。EP03—EP06 使用 `43003`—`43006`，均为唯一登记。没有机械重试；本轮只有 1 次经用户授权的 EP02 恢复重试，EP03—EP06 均首次正式执行。

规范变更已落在算法 `AGENTS.md`、探索器 `AGENTS.md`、`.agents/skills/tag-ch2-delivery/SKILL.md` 和 `TAG_CH2_ROS_RUNTIME_GUIDE.md`。仓库 Skill 与 Codex 活跃路径为同一文件；本会话运行时自动重新加载状态无法由磁盘检查证明，故 `SKILL_RUNTIME_ACTIVATION=UNVERIFIED`。

## 3. Episode 执行结果

| Episode | 实际 run ID | Start/尝试 | M 序列 | 导出/严格 C1 | 范围合格 | 结果与清理 |
|---|---|---:|---|---:|---:|---|
| EP01（历史） | 43002 | 1/历史记录 | 1,5,7 | 3/3 | 0 | 排除；安全清理 PASS |
| EP02 初次 | 43002 | 1 | 2,5,7 | 3/3 | 原始 1 | 身份冲突，保留，不计身份有效 |
| EP02 重试 | 43020 | 1 | 2,6,7 | 3/3 | 1 | 用户授权恢复；清理 PASS |
| EP03 | 43003 | 1 | 2,5,7 | 3/3 | 1 | 完成；清理 PASS |
| EP04 | 43004 | 1 | 1,6,7 | 3/3 | 0 | 完成，无范围合格案例；清理 PASS |
| EP05 | 43005 | 1 | 2,5,6 | 3/3 | 1 | 完成；清理 PASS |
| EP06 | 43006 | 1 | 2,5,7 | 3/3 | 1 | 完成；清理 PASS |

汇总：6 个计划 episode 槽位均已消费；包含 EP01 历史记录和一次 EP02 授权重试在内，共 7 次实际探索执行；本次恢复阶段正式 Start 请求 5 次、pre-start retry 0 次。共保留 21 条 Problem 记录，严格 C1 有效 21 条，原始范围合格 5 条，身份有效的待审查选中案例 4 条（EP02 重试、EP03、EP05、EP06 的 M=2）。EP04 的无范围结果和所有 M=1/5/6/7 记录均保留在清单中，不通过删记录改变分布。

## 4. 选中案例与资格边界

| Episode | Problem ID | M | 当前状态 |
|---|---|---:|---|
| EP02 retry | `953adcdeb742154d6fa5ad861cbffa400247560cd2cca26b9778c91b3cbd9f7a` | 2 | `AUTHORIZED_TECHNICAL_CASE_PENDING_REVIEW` |
| EP03 | `0b7702fcf09a7f4edeb4d9043cc3e0df23f7f231f84fc4e8d604024215cfdaf6` | 2 | `AUTHORIZED_TECHNICAL_CASE_PENDING_REVIEW` |
| EP05 | `c024e065f6c9d8e379854446cae78a682976d1828895457d3b698c006212f366` | 2 | `AUTHORIZED_TECHNICAL_CASE_PENDING_REVIEW` |
| EP06 | `d23bdd3c84aed1f19adc3a404d1516b4122cb8844387430c8a03cb409e1f51c2` | 2 | `AUTHORIZED_TECHNICAL_CASE_PENDING_REVIEW` |

这些状态只表示先导采样选择结果，不是正式 C1/C2/C3 资格。当前仍为：

```text
REFERENCE_QUERY_SUBMISSION_COUNT = 0
NEW_L3_QUALIFICATIONS = 0
NEW_RISK_EXPORTS = 0
SOURCE_MAP_ASSOCIATION = NOT_VERIFIED
REFERENCE_QUALIFICATION = NOT_RUN
DATASET_ADMISSION = NOT_GRANTED
```

## 5. 可核查证据

- 小型命令与身份摘要：`TAG_CH2_C4_3_SIMPLIFIED_PILOT_REMAINING_EPISODES_ARTIFACTS/commands_and_identity.txt`
- 结构化派生统计：`TAG_CH2_C4_3_SIMPLIFIED_PILOT_REMAINING_EPISODES_ARTIFACTS/recovery_summary.json`
- 完整 Problem 清单：`TAG_CH2_C4_3_SIMPLIFIED_PILOT_CASE_INVENTORY.csv`
- Episode 汇总：`TAG_CH2_C4_3_SIMPLIFIED_PILOT_EPISODE_SUMMARY.csv`
- 机器结果：`TAG_CH2_C4_3_SIMPLIFIED_PILOT_REMAINING_EPISODES_TEST_RESULT.json`
- 原始证据根目录（仓库外）：
  - `/home/robot/TAG_CH2_C4_3_SINGLE_EPISODE_CAPTURE_20261126_EP01_RUN3_ATTEMPT_02_200650`
  - `/home/robot/TAG_CH2_C4_3_SIMPLIFIED_PILOT_REMAINING_20261126`

原始 Problem、地图、ROS 日志、容器输出和身份登记器留在仓库外；它们不是通过清单或摘要重新构造的。提交前将对新增小型文件执行 JSON/CSV 解析、SHA-256 和 `git diff --check` 检查。

## 6. 验收映射

| requirement_id | 实际入口/实现 | 实际观察 | 状态 | 证据 |
|---|---|---|---|---|
| RECOVERY-01 | canonical launcher + identity helper | EP02 仅一次授权重试，EP03—EP06 无重试 | PASS | commands_and_identity.txt, registry |
| IDENTITY-01 | `check_and_reserve_run_identity.py` | 43002 冲突被保留；43020/43003—43006 唯一 | PASS | 外部 registry、各 `container_state.json` |
| EPISODES-01 | canonical launcher | 六个计划槽位均有正式结果 | PASS | episode summary, raw roots |
| C1-EXPORT-01 | C1 exporter/validator | 21/21 严格 C1 有效 | PASS（采样范围） | case inventory, machine JSON |
| SAFETY-01 | Start/Stop/cleanup lifecycle | EP02 retry、EP03—EP06 清理均 PASS | PASS | raw `post_cleanup_verification.json` |
| QUALIFICATION-01 | 先导选择规则 | 4 个 M=2 仅标待 GPT 审查 | PASS（选择记录） | inventory |
| REFERENCE-BOUNDARY-01 | no reference entry invoked | 0 queries, 0 L3, 0 risk exports | PASS | machine JSON |

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS` 仅针对本任务“有界恢复并完成 EP03—EP06 采样执行”的声明；不扩展为参考数据、风险数据或数据集准入通过。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`：正式入口、身份门禁脚本、运行规范、报告和小型清单均属于算法仓库 Git；Docker/ROS/地图/原始运行证据属于已记录的外部依赖或大型原始数据，未被伪装为仓库文件。

## 7. Git 交付边界

本任务授权提交：身份门禁及规范变更（已在前一提交 `0ae91a1d5b61f89af9ca9c78c02e8a5dd46ab2e9`）以及本报告、汇总 JSON/CSV 和小型证据摘要。不得提交构建目录、大型日志、地图、ROS bag 或外部登记器。探索器源码仓库未修改。

本报告完成后停止，等待 GPT 逐案例审查；不自动执行参考查询、C3/C4 数据集生成或下一阶段任务。
