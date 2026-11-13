# TAG_CH2-D-Fix-3.3-A 报告

## 状态

`COMPLETE（正式交付）`

## 实施内容

- `tag_ch2_real_decision_probe` 的 `query_budget` 已支持 1–3，默认仍为 1；非法值拒绝；`phase1_alpha` 显式校验有限且位于 `[0,1]`；Launch 参数使用显式整数/浮点类型。
- `QuerySelectionResult` 增加只读候选评价审计；`DecisionResult` 增加逐轮 `selection_trace`，记录冻结身份、矩阵版本、阶段/模式/依据、预算计数、风险/敏感性和 PHASE2 候选评价。
- 生产审计节点与离线支持测试共用 `write_selection_trace_json()`，保留现有 query/cost/revocation/currency/Action 字段。
- 新增 A1–A5 合成集成回归及结构化证据 `tag_ch2_dfix_3_3_a_cases.json`。
- 仅按任务要求更新 OI-05；探索器仓库未修改。

## 专项测试矩阵

| 用例 | 实际验证 | 结果 |
|---|---|---|
| A1 | `query_budget=2`，两次串行提交、两次Admission、唯一边和预算 | PASS |
| A2 | 第二轮 `matrix_revision_before` 读取首轮 `C_work` 更新 | PASS |
| A3 | PHASE1→PHASE2 转换及 PHASE2 候选审计 | PASS |
| A4 | 提交后 raw Costmap 硬失效不退款、不重复，未接纳代价不进矩阵 | PASS |
| A5 | HANG/清理未确认时仅一条在途查询，阻止第二次提交 | PASS |

结构化证据由生产测试进程生成并由门禁 Python `json.load` 解析；最近一次证据目录见下文。

## Debug 构建与门禁

环境：`autonomous-exploration-benchmark:jazzy-harmonic`，镜像
`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`，ROS Jazzy，Debug，`NDEBUG` 未定义。

执行命令：

```bash
bash scripts/verification/verify_stage.sh --stage dfix_3_3_a
```

最近一次门禁结果：
`/tmp/tag_ch2_verification/dfix_3_3_a/20261113T084409Z-69579/verification_result.json`

该次结果为 `PASS`，7/7 必需 CTest、5/5 A1–A5 结构化用例通过，且测试注册、Debug 配置、编译数据库和本轮二进制来源检查通过。必要回归包括：

- `test_tag_ch2_decision_cycle`
- `test_tag_ch2_query_selection`
- `test_tag_ch2_real_decision_oracle`
- `test_tag_ch2_real_decision_probe_support`
- `test_tag_ch2_planner_action_executor`
- `test_tag_ch2_online_admission`
- `test_tag_ch2_currency_diagnostics_json`

## 验证边界

本阶段证据为 `SYNTHETIC_TEST`。未启动 bookstore，未提交真实 Nav2 `ComputePathToPose` 或 `NavigateToPose`；真实多边在线闭环仍为 `NOT_VERIFIED`，待 D-Fix-3.3-C。

## 交付

门禁通过后，按 `tag-ch2-delivery` 规则完成 Git 暂存审查、提交并推送算法仓库；探索器仓库保持原 SHA 和干净状态。
