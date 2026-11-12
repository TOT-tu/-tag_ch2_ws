# TAG_CH2 D-Fix-3.2-C-CLOSEOUT-1 报告

基准：算法仓库 `7af9f1e3df959561ff234d893ce0d2752f0e05b5`；探索器仓库只读
`43c2d60b926190d615670d38f7d765124f42b037`，未修改。

## 修复

- A：`ros_request_stop()` 以 `command_mutex_` 原子禁止后续入队并取出未派发队列；每个
  等待者得到 `NOT_SUBMITTED`、无提交事实和停止原因。已派发 Action 不清空 `active_`，仍经
  `request_stop()`/`tick()` 完成既有 cleanup。`ros_shutdown()` 同样在锁外通知等待者。
- B：probe 工作线程改用可测试的 `run_real_probe_worker()`，捕获标准与未知异常、保存原因、
  始终置位 `decision_done_`。ROS 线程随后请求停止、drain、join、审计、关闭；工作线程不
  操作执行器或 ROS shutdown。
- C：新增运行期外部证据字段，不篡改核心算法的合成测试口径：`runtime_source`、真实
  Action 尝试/完成、Admission、`C_work`、最终 DP 与 achieved level。LEVEL-1/2/3 分别
  需要实际完成 Action、合法接纳并更新矩阵、以及最终在线 DP；关闭或未提交均为
  `NOT_VERIFIED`。
- D：冻结成功后用 `RosFrozenDecisionBundle::effective_horizon` 覆盖本次
  `DecisionCycleConfig::horizon`；审计同时记录 configured/effective horizon 与候选数。

## 测试

Jazzy Debug 镜像
`autonomous-exploration-benchmark:jazzy-harmonic`
(`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`)：

- C1：`test_tag_ch2_real_decision_oracle` B7 实际入队后停止，确认唤醒、`NOT_SUBMITTED`、
  0 次发送及 `ros_idle()`；B5 保留已提交 Action 的 cleanup 回归。PASS。
- C3--C6：新增 `test_tag_ch2_real_decision_probe_support`，覆盖异常捕获、合成/未提交/
  LEVEL-1/2/3 分级、`K_config=8,M=3,K_eff=3` 与 `K_config=3,M=8,K_eff=3`。PASS。
- Debug 构建三个包成功；adapter CTest **9/9 PASS**；
  `test_tag_ch2_decision_cycle` **1/1 PASS**。编译数据库未定义 `NDEBUG`。

证据为 `SYNTHETIC_TEST`/`STATIC_REVIEW`。真实 Nav2 Action、真实 Admission、真实
`C_work` 更新与最终 DP均为 `NOT_VERIFIED`；未运行 bookstore。OI-02、OI-05、OI-06、
OI-07、OI-09 保持开放。

下一阶段仅可为 `TAG_CH2-D-Fix-3.2-C-REAL-VERIFY`：先部署核对，再关闭查询预检查，
最多三次独立单边真实查询；本次不进入该阶段或 D-Fix-3.3。
