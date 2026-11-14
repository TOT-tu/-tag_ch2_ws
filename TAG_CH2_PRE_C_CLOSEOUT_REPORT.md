# TAG_CH2-PRE-C-CLOSEOUT 报告

任务：`TAG_CH2-PRE-C-CLOSEOUT`
状态：`COMPLETE（正式交付）`

## PCC-1：生产审计与专项测试

`write_revocation_trace_json()` 已加入共享生产审计支持层，并由真实验证节点对 `DecisionResult::revocation_trace` 直接输出。每项包含 `freeze_id`、边、old/new cost、撤销后的 `matrix_revision` 和 reason；无事件时输出空数组。`query_trace` 新增 `submitted_at_offset_ns`、`completed_at_offset_ns`、`used_at_offset_ns`，均为 QueryTrace 中已记录的 steady time 减本决策 `decision_started_`；未记录即 JSON `null`，未用当前时间或 Action 诊断补值。

矩阵版本语义如下：遗留 `decision.matrix_revision` 是最后一条历史接纳更新的 revision（无 update 为 0）；`final_matrix_revision` 是最终冻结 `C_work` revision；`last_cost_update_matrix_revision` 是最后接纳更新；`revocation_trace[*].matrix_revision` 是对应撤销完成后的 revision。因此接纳→过期撤销→最终 DP 时 final revision 可大于最后接纳更新 revision，revision 次数不能解释为有效在线代价数。

| PCC 测试 | 实际命令 / 证据 | 结果 |
|---|---|---|
| T1 接纳、过期撤销、最终 revision | `test_tag_ch2_real_decision_probe_support` 真实 `run_decision_cycle`，随后生产 serializer 写 `tag_ch2_pcc1_audit.json` | PASS |
| T2 查询生命周期 null/顺序 | 同一测试生产 `query_trace` serializer 写 `tag_ch2_pcc1_lifecycle.json` | PASS |
| T3 严格 JSON 结构 | `test_tag_ch2_refreeze_trace_json`，Python `json.load(..., parse_constant=reject_constant)` | PASS |

T1 验证同 freeze/edge 的接纳与撤销、revision `1→2`、旧值等于接纳值、撤销后恢复下界以及 `final_matrix_revision=2`。T2 逐项验证完整、未提交、仅提交、完成但未使用四种状态。以上均为 `SYNTHETIC_TEST`；本任务未重做真实 Nav2 实验。

## PCC-2：历史复核

完整复核见 [TAG_CH2_PRE_C_HISTORICAL_EVIDENCE_REVIEW.md](TAG_CH2_PRE_C_HISTORICAL_EVIDENCE_REVIEW.md)。结论：B3 小型摘要可靠证明 `N_stale=3`、`N_b3_current=0` 和当前精化接纳为零；无法可靠恢复 `N_action_success`、路径对象、端点、path length 或 Nav2 error code，均如实标为 `NOT_VERIFIED`/`NOT_AVAILABLE`。没有改写历史 CSV 或重新规划。

C-1 原始生产审计显示第二次确实以 `RISK_SENSITIVITY` 运行，风险值实际区分候选；第三次所有候选 `risk_valid=false`，于是按实际 `SENSITIVITY_ONLY` 选择。现有审计无法进一步区分风险资格为何失效，不能推断为过期、缺失或身份不一致。

R4/C-1/C-2 参数对照也在该复核中：C-1/C-2 的预算、horizon、alpha、有效期与 GridBased/use-start 有报告实证；大量代价与风险权重仅有源码默认值，明确标为 `DEFAULT_ONLY`，没有冒充运行时事实。当前统一访问代价没有已移除的起点运动时间项。

## PCC-3：C 阶段合同

[TAG_CH2_C_STAGE_DATA_CONTRACT_V1.md](TAG_CH2_C_STAGE_DATA_CONTRACT_V1.md) 已定义固定问题 identity、`C^lower`/`C^ref`、节点 0、非对称有向边、失败/不可达编码、文件格式、64 位身份、策略复用、有效性等级与 5--10 问题预实验。特别保留：冻结两个 ROS 地图快照不证明 Nav2 内部地图固定；在受控 planner-map 方案与一致性证据实现前，`PLANNER_MAP_CONSISTENCY_VERIFIED` 不能声明。

## Debug 回归与环境

镜像：`autonomous-exploration-benchmark:jazzy-harmonic`，`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`；ROS 2 Jazzy。两次均使用独立、只读源码挂载的 Debug overlay，`-DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON -DCMAKE_EXPORT_COMPILE_COMMANDS=ON`，实际 `compile_commands.json` 未发现 `-DNDEBUG` 或 `/DNDEBUG`。

| 门禁 | 实际命令 | 机器结果 |
|---|---|---|
| 3.3-B | `bash scripts/verification/verify_stage.sh --stage dfix_3_3_b` | PASS，10/10 tests、8/8 cases；`/tmp/tag_ch2_verification/dfix_3_3_b/20261114T150652Z-26929/verification_result.json` |
| 3.3-A | `bash scripts/verification/verify_stage.sh --stage dfix_3_3_a` | PASS，8/8 tests、10/10 cases；`/tmp/tag_ch2_verification/dfix_3_3_a/20261114T151100Z-30907/verification_result.json` |

未解决项保持既有状态：严格地图同源、真实跨冻结闭环及 C 阶段受控 planner-map 一致性尚未验证；本任务没有运行 bookstore、真实 Nav2 Action 或正式参考代价矩阵生成。提交 SHA 与远程 HEAD 见本次交付后的 Git 状态；算法和探索器工作区均已核查。
