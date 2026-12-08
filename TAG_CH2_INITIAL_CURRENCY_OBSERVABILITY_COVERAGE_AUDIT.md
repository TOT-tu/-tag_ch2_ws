# Initial Currency observability coverage audit

状态：`PASS`

生产入口 `OnlineDecisionNode::process_request()` 现在在 Oracle 创建前完成 observer 初始化，并在同一个 `observe_ros_decision_currency()` 返回值上提交诊断；没有重新调用 `maps_->observe()`。提交记录包含 decision/freeze、attempt sequence、frozen/current cost versions、stage、terminal/retry classification 和 immutable CostRecord 引用。

初始失效仍由原有 Currency eligibility 计算决定；observer 只记录，不改变资格、重试、Result 或预算。Preparation retry 使用 `(decision, freeze, versions, terminal-stage)` 去重；相同版本/阶段不会重复保存，不同冻结身份或最终 terminal 阶段可分别保存。没有 Frozen/Current 合法记录时，observer 事件保留 `FROZEN_PAIR_NOT_AVAILABLE` 或 `FROZEN_PAIR_IDENTITY_MISMATCH`，不会伪造 COMPLETE pair。

生产路径确定性证据：`test_tag_ch2_deterministic_ros_chain` 在 `TAG_CH2_INITIAL_CURRENCY_TEST_SEAM=1` 下通过；开启 raw observer 时生成 `INITIAL_CURRENCY_PREPARATION_RETRY`、完整 BIN+JSON，关闭时业务结果相同且无 pair。该 seam 仅编译进测试目标，不属于真实 Bookstore 运行。
