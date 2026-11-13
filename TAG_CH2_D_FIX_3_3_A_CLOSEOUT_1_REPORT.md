# TAG_CH2-D-Fix-3.3-A-CLOSEOUT-1 报告

## 状态

`COMPLETE（正式交付）`

## C1：严格 selection_trace JSON

- `priority_tier` 改为可选整数；未评价候选序列化为 `null`，不再与 `STRICT_FLIP` 的0混淆。
- `critical_delta`、`sensitivity_score`、`risk_score`、`priority_score` 统一经过有限性检查；NaN/±Inf 输出 JSON `null`。
- `test_tag_ch2_real_decision_probe_support` 通过生产 `write_selection_trace_json()` 生成含 NaN/Inf 的输入。
- `test_tag_ch2_selection_trace_json` 使用 Python `json.load(parse_constant=...)` 拒绝非标准数字并验证 `null` 语义。

## C2–C4 测试补强

- A2 使用4候选和高代价首条路径，实际观察初始序列 `[1,2]` 到更新序列 `[2,1]` 的变化；第二次查询为新序列产生的 `0→2`，矩阵版本承接首轮 Admission。
- A3 在 `test_tag_ch2_query_selection` 中分别验证 `RISK_SENSITIVITY` 和缺失风险后的 `SENSITIVITY_ONLY`；结果写入 `tag_ch2_dfix_3_3_a_selection_cases.json`。
- A4-F 验证失败Action已提交预算不退款、无合法代价更新、关系不重复；A4-S验证 raw Costmap变化导致的STALE/硬失效不进入 `C_work`。
- A5 保留清理未确认测试，并新增延迟完成测试；第一条结果确认前最大在途数为1，确认后才允许第二条查询。

## 门禁

执行命令：

```bash
bash scripts/verification/verify_stage.sh --stage dfix_3_3_a
```

最近一次门禁结果：
`/tmp/tag_ch2_verification/dfix_3_3_a/20261113T094404Z-107962/verification_result.json`

结果为 `PASS`：8/8 必需 CTest、10/10 结构化案例通过；Debug 配置、`NDEBUG`、测试注册和本轮二进制来源检查通过。

结构化案例包括：A1、A2、A3、A3-R、A3-S、A4、A4-F、A4-S、A5、A5-delay。

真实 bookstore 多边验证仍为 `NOT_VERIFIED`；本轮不启动真实 ROS/Nav2，不进入D-Fix-3.3-B。
