# TAG_CH2-C4-3-A-PATCH-1 报告

状态：`C4_3_A_PATCH_1_IMPLEMENTED_AND_TESTED`（等待 GPT 源码与证据审查）

基准提交：`14ec3ad7257aabe7a46def8cd0b6dda4b69821ed`。本阶段未启动 ROS、Docker、Nav2 或 Explorer，未提交 Action。

## 修复摘要

- `heuristic_rows()` 直接复用 `scripts/c3/reference_data.py::relation_identity()`，不再对 canonical case 载荷计算关系身份。历史 M=2 四条关系实际为 `a1953450…fddd4`、`f420056d…d726`、`e6a8af61…e29b`、`4186cbdf…44e0`，四条启发式代价保持不变。
- 正式 CLI 已区分 `--registrations` 与 `--historical-pilot`。登记记录严格绑定 C1 Problem、采集元数据文件及 SHA；参考不完整的 M=3/M=4 案例保留诊断 pending 记录，不伪造资格或固定 M²=4。
- 可信清单固定绑定工作区文件 SHA-256 `191476ae0d02d942a2d5012c2095d5ec7d2a0cb18bdf42ee5d544b61c1535df0` 及 Git 对象 `14ec3ad:TAG_CH2_C4_3_ACCEPTED_EVIDENCE_V1.json`；任意替换清单被拒绝。
- 风险特征绑定为 `STRATEGY_INPUT`，参考矩阵为 `EVALUATOR_ONLY`，写入实际 occupancy/costmap 内容身份、风险实现内容摘要、资格 SHA 及 `case_binding_sha256`。
- 输出通过私有 staging、fsync、`rename_noreplace` 和父目录 fsync 发布；既有目标和受保护来源拒绝覆盖。

## 测试矩阵

执行命令：

```bash
python3 scripts/c4/tests/test_c4_3_a_case_assembly.py \
  --accepted-evidence TAG_CH2_C4_3_ACCEPTED_EVIDENCE_V1.json \
  --m3-problem /home/robot/TAG_CH2_C4_1_C1_REAL_M3_CAPTURE_20261122.HkiXyB/attempt_01/c1_export/problem_5eea582d2cba674b2832e1409d4923d867d9f60ec5f43313b83095b45dcb1126 \
  --output TAG_CH2_C4_3_A_PATCH_1_TEST_RESULT.json
```

| 测试 | 结果 | 证据 |
|---|---|---|
| P-T1 关系身份及代价回归 | PASS | 测试结果 JSON，4/4 身份匹配 |
| P-T2 通用登记 CLI、M² 计数与重复绑定 | PASS | 正式 `--registrations` 入口及 C1 读取路径 |
| P-T3 A/B 独立资格及参考排除 | PASS | A-only、B-only、无风险、参考未完成分支 |
| P-T4 固定可信清单及证据篡改拒绝 | PASS | 清单、风险 SHA 负例 |
| P-T5 风险/案例绑定和访问角色 | PASS | 实验输入字段及 case binding SHA |
| P-T6 M=2/M=3 历史离线回归 | PASS | 新 `c4_3_a_patch_1_output/` |
| P-T7 原子发布、来源保护、旧产物不变 | PASS | 重复目标、受保护目录和源码前后检查 |

测试类型为 `STATIC_REVIEW`、`SYNTHETIC_TEST` 和 `HISTORICAL_REAL_DATA_OFFLINE_VALIDATION`；没有新的真实 ROS 证据，标记 `NOT_VERIFIED`。M=2 采集元数据仍为 `UNRESOLVED`，M=3 保持 `BLOCKED_GRAPH_SOURCE_IDENTITY`，数据集准入仍为 `NOT_GRANTED`。

## 产物与依赖覆盖

新历史离线产物位于 `c4_3_a_patch_1_output/`，旧 `c4_3_a_output/` 未修改。生产入口、测试、格式说明、测试结果和小型 JSON/CSV 产物均纳入本次 Git 提交；真实地图、ROS 原始数据、外部已验收证据目录和构建产物留在仓库外并以固定路径/SHA 记录。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`

影响 C4-3-B 的遗留问题：尚无采集元数据完整且经真实流程认证的新案例；本阶段不授予正式 dataset 或 selection protocol 资格。
