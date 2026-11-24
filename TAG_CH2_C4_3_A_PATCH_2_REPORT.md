# TAG_CH2-C4-3-A-PATCH-2 报告

状态：`C4_3_A_PATCH_2_IMPLEMENTED_AND_TESTED`（等待 GPT 源码与证据审查）

## G1—G6 修复与自审

| 门禁 | 生产函数 | 实际断言 | 结果 | 证据类型 |
|---|---|---|---|---|
| G1 | `assemble_multiple` | 多案例 registry=4、pending=1、ready=3、experiment inputs=4；M=3 关系9、M=4关系16 | PASS | SYNTHETIC_TEST |
| G2 | `assemble_case_tree` | 五种参考/A/B资格组合；参考未授予时 A、B 均不存在 | PASS | SYNTHETIC_TEST |
| G3 | `validate_registration` | schema、环境、episode、序号、Problem ID 内容逐项比较；缺失/旧格式 unresolved；矛盾拒绝 | PASS | SYNTHETIC_TEST |
| G4 | `load_trusted_catalog`、`verify_evidence`、`experiment` | 固定清单、四个风险输入摘要、40位实现 Git SHA、CSV绑定 | PASS | STATIC_REVIEW + SYNTHETIC_TEST |
| G5 | `historical_output`、`publish` | M=2 A/B技术输入、null身份、M=3无输入、旧产物不覆盖 | PASS | HISTORICAL_REAL_DATA_OFFLINE_VALIDATION |
| G6 | `publish` | 文件 fsync、目录 fsync、不可覆盖、受保护来源拒绝 | PASS | SYNTHETIC_TEST |

## 专项测试

执行：

```bash
python3 scripts/c4/tests/test_c4_3_a_case_assembly.py \
  --accepted-evidence TAG_CH2_C4_3_ACCEPTED_EVIDENCE_V1.json \
  --m3-problem /home/robot/TAG_CH2_C4_1_C1_REAL_M3_CAPTURE_20261122.HkiXyB/attempt_01/c1_export/problem_5eea582d2cba674b2832e1409d4923d867d9f60ec5f43313b83095b45dcb1126 \
  --output TAG_CH2_C4_3_A_PATCH_2_TEST_RESULT.json
```

T1/T2/T3/T4/T5/T6 全部实际 PASS。机器结果见 [TAG_CH2_C4_3_A_PATCH_2_TEST_RESULT.json](TAG_CH2_C4_3_A_PATCH_2_TEST_RESULT.json)。

合成多案例结果：`registry_count=4`、`pending_count=1`、`assembly_ready_count=3`、`experiment_input_count=4`、M3=9 条关系、M4=16 条关系。五种资格组合分别产生 A+B、A-only、B-only、无输入、无输入。

## 历史回归

新产物位于 `c4_3_a_patch_2_output/`。M=2 技术组装目录包含：

```text
cases/pending_2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478/
  case_binding.json
  heuristic_edges.csv
  A/experiment_input.json
  B/experiment_input.json
```

该技术样例 `case_id=null`、`capture_metadata_status=UNRESOLVED`、`technical_assembly_only=true`、`dataset_admission_status=NOT_GRANTED_PENDING_C4_4`。A/B 关系身份仍为历史四条冻结身份，候选信息增益仍为 187/7，风险实现身份来自已验证清单及报告：`8e2535f1c2fc801287c520ae7b0e113a696a432f`。M=3 实际 Problem ID、3 个候选、9 条关系和 `BLOCKED_GRAPH_SOURCE_IDENTITY` pending 记录均保留，不生成实验输入。

历史 `c4_3_a_output/` 和 `c4_3_a_patch_1_output/` 未修改。

## 边界与资格

固定可信清单仍为 SHA-256 `191476ae0d02d942a2d5012c2095d5ec7d2a0cb18bdf42ee5d544b61c1535df0`，绑定 Git 对象 `14ec3ad7257aabe7a46def8cd0b6dda4b69821ed:TAG_CH2_C4_3_ACCEPTED_EVIDENCE_V1.json`。未自动扩充可信案例。没有新的真实 ROS/Nav2 运行，标记 `NOT_VERIFIED`；`DATASET_ADMISSION=NOT_GRANTED`、`ROS_STARTED=NO`、`ACTION_SUBMISSION_COUNT=0`。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`。本阶段仍存在历史采集元数据无法恢复及 M=3 Graph 来源身份未获资格的问题；不进入 C4-3-B。
