# TAG_CH2-C3-3-C-CLOSEOUT-1

正式状态：`C3_L3_FULL_EVIDENCE_CERTIFICATION_CLOSED` / `COMPLETE（正式交付，等待审查）`

本轮仅进行离线来源复验和证书修复；未启动 ROS、Nav2 或 Gazebo，Nav2 Action 提交次数为 0。原始 C1、Context、Batch、Attempt、候选矩阵及 R2 资格包均未修改。

## F1/F2/F3 修复

- `validate_c3_l3_qualification.py` 现在严格区分 `STRUCTURE_VERIFIED` 与 `FULL_EVIDENCE_VERIFIED`。full 模式重新调用 C1 loader、Controlled Context validator、`verify_formal_batch()` 和独立代价比较；结构模式不再冒充完整认证。
- `c3_l3_qualification.py` 增加候选 Manifest 与 verified Batch/Context 身份核对、每条 Attempt 的 relation/attempt/query/request/audit/proof/pre-query SHA 逐项绑定、规范证据路径绑定及 raw path SHA 重算；覆盖统计由实际来源重新计算。
- `dataset_status_at_verification` 修正为 `FORMAL_C3_BATCH_PENDING_L3`，另记录 `candidate_l3_status_at_verification=NOT_GRANTED_PENDING_C3_3_C`。
- `qualify_c3_l3.py` 增加 staging 结构验证、staging fsync、不可覆盖原子发布及发布后 full 独立复验。

正式验证器源码 SHA：`945e285f2a4afe14d6461f35789938e0b215f3b8`。

## 身份与数值结果

- Problem：`2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478`
- Context：`0920e0f836a0fe42e225b65ffbe6a8a1984b2bf114b56241d0043fb5b6f84b9c`
- Batch：`d77dd6dc-a5e3-4039-9ef8-f6d40c31f076`
- Matrix：`cd5b9de54e422c4b65ba9c2a89636d93527cb17542e16cb3a55ebcd093ec43ae`

四条关系独立代价与发布代价 binary64 均一致：

| relation | independent | published |
|---|---:|---:|
| 0→1 | 2.9872943066643423 | 2.9872943066643423 |
| 0→2 | 5.353847585208585 | 5.353847585208585 |
| 1→2 | 1.0810820105672772 | 1.0810820105672772 |
| 2→1 | 1.0127633952712003 | 1.0127633952712003 |

Attempt ID、Query ID、Relation Index、Request/Audit/Proof/Pre-query SHA 和 Path SHA 均逐条绑定通过。三个 M² 覆盖布尔量均由真实验证结果计算为 `true`。

## F4 测试

T1—T11 全部实际通过，日志：`/tmp/tag_ch2_c3_3_c_closeout1_t1_t11.log`，SHA-256：`458d5bc33bbe382bc42ceb01eb89a8a3ee86db5164857efa865cdb2c9e6744d8`。

- T1：full 来源复验 PASS
- T2：结构包与候选六文件绑定 PASS
- T3/T4/T5/T6：Attempt、Query、关系索引、证据 SHA 及来源绑定 PASS
- T7/T8：错误 Batch、矩阵篡改及结构负例拒绝 PASS
- T9：不可覆盖发布 PASS
- T10：独立 Python 进程 full 复验 PASS
- T11：C3-1、C3-3-A、C3-3-B 必要回归 PASS

结构模式输出 `STRUCTURE_VERIFIED / full_evidence_status=NOT_CHECKED`；full 模式输出 `FULL_EVIDENCE_VERIFIED / PASS`。发布前 staging 验证、文件 fsync、`rename_noreplace`、父目录 fsync 和发布后 full 复验均通过。

## R2/R3 与原始数据保护

R2 目录保持原样：`/home/robot/TAG_CH2_C3_3_C_VERIFY_20261121_R2/...`。新 R3 目录：

`/home/robot/TAG_CH2_C3_3_C_CLOSEOUT_1_VERIFY_20261121_R3_FINAL/l3_qualification_cd5b9de54e422c4b65ba9c2a89636d93527cb17542e16cb3a55ebcd093ec43ae`

R3 文件 SHA：

```text
l3_qualification.json   ab86b9e378ed4f9fae05346fed4286aed7e8d735757259049c58ef9d9dfce2be
evidence_index.json     7e4b73173bca3eb6cf5f546983b34276f366f50ab72ea8827d9804e688dda4e7
verification_report.json efd8e82d98dc3ff45b8f662d8c43ceb3c0d1fd991d9e01214a73bff83019d60e
```

候选六文件 SHA 与 C3-3-C 原值一致，未修改。Python 正式环境为 3.10.12；跨版本状态继续为 `DIFF_DETECTED`。

`qualification_status=REFERENCE_DATA_VALID`，`verification_level=FULL_EVIDENCE_VERIFIED`。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`。所有正式验证器、测试和文档均已纳入 Git；原始 ROS 证据、候选矩阵和资格包保留在仓库外并由身份和 SHA 绑定。
