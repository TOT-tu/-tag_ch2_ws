# TAG_CH2-D-Fix-3.3-A-CLOSEOUT-2 报告

## 状态

`COMPLETE（正式交付）`

## 修改范围

本轮仅修改：

- `src/tag_ch2_path_refinement/test/test_tag_ch2_query_selection.cpp`
- `src/tag_ch2_ros_adapter/test/test_tag_ch2_real_decision_oracle.cpp`
- `scripts/verification/stages/dfix_3_3_a.json`
- 本报告

未修改生产选择器、决策循环、DP、Admission、currency、ActionExecutor、ROS Oracle或探索器。

## A3风险—敏感性排序

旧测试给全部候选配置0风险，只能证明进入 `RISK_SENSITIVITY` 模式，不能证明风险参与排序。

新测试保留4候选与生产敏感性计算，得到两个同属 `STRICT_FLIP` 层级的PHASE2候选：

| 关系 | 风险 | 敏感性 | 联合评分 | 结果 |
|---|---:|---:|---:|---|
| `2→3` | 0.9 | 2.19488 | 1.97539 | 未选中 |
| `3→4` | 0.2 | 57.1069 | 11.4214 | 选中 |

测试使用独立实现的“状态层级→同层评分→关系编号”比较规则计算期望关系，未再次调用生产选择器产生期望答案。将 `3→4` 的风险从0.2改为0.01、保持相同敏感性条件后，期望及实际选择均翻转为 `2→3`，证明非零风险实际影响排序。

风险缺失回归进入 `SENSITIVITY_ONLY`：`3→4`的风险保持JSON `null`，两候选均完成敏感性评价，独立期望及实际选择均为 `3→4`。

结构化证据：

- `tag_ch2_dfix_3_3_a_selection_cases.json`
- A3-R：`ranking_verified=true`、`risk_flip_verified=true`
- A3-S：`ranking_verified=true`、`missing_risk_preserved=true`

## A5延迟结果与单在途

旧测试使用独立线程固定睡眠5ms后访问FakeTransport的待回调、请求及计数器，与ROS pump线程之间没有同步。

新测试为 `run_with_ros()` 增加仅测试使用的tick hook。Goal发送、状态检查和结果释放全部发生在调用 `oracle->ros_tick()` 的同一测试/pump线程：

1. 观察query 1已发送、未完成，连续保持三个tick；此时发送1、完成0、活动1。
2. 在hook内显式释放query 1，确认其完成后才允许query 2出现。
3. 观察query 2已发送且query 1已完成，再在hook内显式释放query 2。

实际结果：

- `sent_query_ids=[1,2]`
- `completed_query_ids=[1,2]`
- `send_count=2`
- `completion_count=2`
- `max_active_count=1`
- `submitted_q=2`
- 两条`query_trace`均具有完成时间且原始B3状态为`SUCCESS`

既有HANG/`CLEANUP_UNCONFIRMED`测试保留，仍验证未确认清理阻止第二条查询。

## Jazzy Debug门禁

执行：

```bash
bash scripts/verification/verify_stage.sh --stage dfix_3_3_a
```

结果：`PASS`

- 必需CTest：8/8
- 结构化案例：10/10
- A3-R、A3-S、A5-delay：PASS
- Debug与`NDEBUG`检查：PASS
- 当前源码、构建和测试二进制身份检查：PASS

机器报告：

`/tmp/tag_ch2_verification/dfix_3_3_a/20261113T115715Z-114046/verification_result.json`

## 验证边界

本轮为 `SYNTHETIC_TEST`。真实bookstore多边查询仍为 `NOT_VERIFIED`；未启动真实Nav2或进入D-Fix-3.3-B。OI-05、OI-09保持OPEN。
