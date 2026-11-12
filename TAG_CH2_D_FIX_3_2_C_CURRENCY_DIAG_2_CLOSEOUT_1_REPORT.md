# TAG_CH2-D-Fix-3.2-C-CURRENCY-DIAG-2-CLOSEOUT-1 报告

## 修复

- 最终处理不再以 `FINAL_OUTPUT_CURRENCY_CHECK` 覆盖已标记的冻结/决策/查询后阶段；只有最终观察首次发现硬失效才设置该阶段。
- `currency_diagnostics` 现输出原始 reasons、全部要求的变化布尔值、版本 fence 前后值、整数及布尔 JSON 字段。
- 诊断维持 32 条上限，并提供截断/丢弃计数接口；身份失配使用独立 `CURRENCY_IDENTITY_MISMATCH` 事件，未进行额外 Store 读取或 Action。

## 构建与回归

Jazzy Debug（`BUILD_TESTING=ON`）构建三个包成功，`NDEBUG` 未定义。`test_tag_ch2_decision_cycle`、`test_tag_ch2_online_admission` 和 `test_tag_ch2_real_decision_oracle` 实际通过；后者首次直接 CTest 因未 source overlay 缺少 `libnav2_msgs__rosidl_generator_c.so`，source `/tmp/diag/install/setup.bash` 后同一测试通过。

T1--T6 与 JSON 解析专用新增测试尚未补齐，故本收尾提交不应被视为 DIAG-2 完整验收；真实 Nav2、Admission、C_work 与最终在线 DP 仍为 `NOT_VERIFIED`。未启动 bookstore 或真实 Action。
