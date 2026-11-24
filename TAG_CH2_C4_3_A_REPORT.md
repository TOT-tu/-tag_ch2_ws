# TAG_CH2-C4-3-A 阶段报告

## 状态与边界

- 任务：`TAG_CH2-C4-3-A`
- 开发基准：`76e95f4c31e7ac52060efcf1621e23aaafd6974a`
- 探索器：`37db975e0ec26cba504a194b0d5dad2a22d6d012`，未修改
- 状态：`C4_3_A_CASE_ASSEMBLY_IMPLEMENTED_AND_TESTED`，等待 GPT 审查
- 本阶段不启动 ROS/Docker/Nav2，不提交 Action，不进入 C4-3-B/C/D 或 C4-4

## 案例身份与登记

实现位于 `scripts/c4/c4_3_assemble_cases.py`。`case_id` 使用 `tag_ch2_c4_case_v1` 规范载荷（environment、episode、capture_sequence、problem_id）经 C1 canonical SHA-256 生成；路径、时间、重试、风险状态和 Reference ID 不进入身份。CLI 不接受调用方直接填写资格状态，只从 `TAG_CH2_C4_3_ACCEPTED_EVIDENCE_V1.json` 绑定并核对实际文件。

M=2 的 `capture_summary.json` 仅提供 `run_id=6105`，没有可核验的 environment/episode 元数据。因此按合同记录为 `C4_CASE_METADATA_PENDING`，不猜测 case_id，不生成正式 registry 行；A/B 技术组装样例保留在 pending case 目录，明确不是正式采样案例。

M=3 Problem `5eea582d2cba674b2832e1409d4923d867d9f60ec5f43313b83095b45dcb1126` 经严格 C1 loader 验证为3个候选、9条合法关系、`planning_horizon=3`。无完整 M² reference/L3，登记为 `C4_DIAGNOSTIC_ONLY`，排除原因 `BLOCKED_GRAPH_SOURCE_IDENTITY`，未生成 M=3 experiment input。

## 资格绑定

固定受检清单绑定：

- C1 Problem：`2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478`
- Context：`0920e0f836a0fe42e225b65ffbe6a8a1984b2bf114b56241d0043fb5b6f84b9c`
- Matrix：`cd5b9de54e422c4b65ba9c2a89636d93527cb17542e16cb3a55ebcd093ec43ae`
- L3：`ACCEPTED_HISTORICAL_L3`，当前 `STRUCTURE_VERIFIED`，`FULL_EVIDENCE_RECHECK_NOT_PERFORMED`
- C4-2 风险：A=`C4_RISK_READY_A`，B=`C4_RISK_READY_B`
- 风险配置：`87e5728cb4259e3910b564f7a5de494bae25cb83d4766b327c6064d3274e6453`
- 风险实现：`8e2535f1c2fc801287c520ae7b0e113a696a432f`

M=2 的 A/B 输入分别绑定 `risk_features_A.csv` 和 `risk_features_B.csv`。参考矩阵全部标为 `access_role=EVALUATOR_ONLY`，没有并入策略侧启发式代价；`dataset_admission_status=NOT_GRANTED_PENDING_C4_4`。

## 组装产物

目录：`c4_3_a_output/`

- `case_registry.csv`：空正式 registry，SHA-256 `796fe98429c7b90d6797167dfb44ef5087a3c859f8e0c35558eb5e6cc7e444c4`
- `pending_registrations.json`：2条（M=2 metadata pending、M=3 diagnostic only），SHA-256 `89107d588d560df7b64520ed5202ecaf020333627caa945abbe5ad7b5c5a5009`
- `assembly_report.json`：SHA-256 `45a397eb1d3487dc689c2ea65bfa427fa9b8b050da79fcf874534971d7b28db3`
- pending M=2 A 输入：SHA-256 `a617bcff7b73e263a633aebddade3eaaa3f9234170fe751c8c51f8a2dacf81a8`
- pending M=2 B 输入：SHA-256 `550cb0bc056678e15afae3c62c0cbc7557878f00777dda5934afc6f914739523`
- M=2 启发式边表：SHA-256 `26614259f7263d25bb5edb8c7999498d231c40bd25fa41be2d9344f406c66c0b`

结构化测试结果：`TAG_CH2_C4_3_A_TEST_RESULT.json`，SHA-256 `5e9d76b1c6574fc309ce16294d7ee83f504f55c10c3e7ad957e66bb253e43b62`。

## 测试矩阵

|测试|结果|实际验证|
|---|---|---|
|A-T1|PASS|C1 canonical case_id 确定性、字段/采集序列变化、非路径身份|
|A-T2|PASS|真实 M=2 C1/C2/C3/L3/C4-2 证据绑定，M²=4，A/B 输入与增益/启发式一致|
|A-T3|PASS|正式 assembly 控制流覆盖双口径、仅A、仅B、无口径四种生成结果|
|A-T4|PASS|风险CSV SHA、Matrix ID 篡改拒绝，不产生有效输入|
|A-T5|PASS|真实 M=3 C1 严格读取，3候选/9关系/视距3，未授予参考资格|
|A-T6|PASS|不可覆盖、源保护、输入 inventory 不变，失败不发布伪合格目录|

执行命令：

```bash
python3 scripts/c4/tests/test_c4_3_a_case_assembly.py \
  --accepted-evidence TAG_CH2_C4_3_ACCEPTED_EVIDENCE_V1.json \
  --m3-problem /home/robot/TAG_CH2_C4_1_C1_REAL_M3_CAPTURE_20261122.HkiXyB/attempt_01/c1_export/problem_5eea582d2cba674b2832e1409d4923d867d9f60ec5f43313b83095b45dcb1126 \
  --output TAG_CH2_C4_3_A_TEST_RESULT.json
```

结果退出码为0，A-T1—A-T6 全部 PASS。证据类型为 `STATIC_REVIEW`、`SYNTHETIC_TEST`、`HISTORICAL_REAL_DATA_OFFLINE_VALIDATION`；真实 ROS 能力为 `NOT_VERIFIED`。

## 交付边界

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`。正式入口、验证器、测试、格式说明、受检证据清单和小型组装摘要均纳入 Git；真实地图、原始 ROS 数据、历史证据目录和大型日志留在仓库外并以 SHA/固定路径绑定。原始 C1/C2/C3/L3/C4-2 输入在前后核对未变化。下一阶段仍需补齐可核验 M=2 采集元数据，并由 C4-3-B 冻结案例选择协议；本阶段不生成 dataset_manifest/dataset_id。
