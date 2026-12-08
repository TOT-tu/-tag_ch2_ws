# TAG_CH2-E2-OURS-BOOKSTORE-FIRST-POST-RECOVERY-PILOT-CONTINUATION

状态：`INCOMPLETE（真实 Pilot 已执行并安全清理；完整探索验收未通过）`

正式 Run：`TAG_CH2-E2-OURS-PILOT-CONTINUATION-20261208-01`  
原始证据：`/home/robot/TAG_CH2_E2_PRESTART_PARAMETER_RECOVERY_EVIDENCE/continuation_episode_01/`

真实链条结果：`G0–G6 PASS`，Start accepted；`OURS_METHOD_PARTICIPATION=PASS`；`G7 INCOMPLETE`，运行以 `TIME_LIMIT_REACHED` 结束，`FRONTIER_EXHAUSTED` 和 `RETURN_SUCCEEDED` 均未发生；`STOP=CONFIRMED`、`CLEANUP=CONFIRMED`。

运行使用冻结参数 M=12、K=8、Bq=3、Bdp=32、alpha=0.4。9 次决策中可见 Phase 1；决策 3、5、7 进入 Phase 2 证据，其中 3、5 明确以 `RISK_SENSITIVITY` 作为选择依据。共 10 次 Planner 查询提交，9 次可信 admission；Working Matrix revision 2/3 被最终 DP 采用，未使用 Baseline。2 个 NavigateToPose 均有真实终态 5（CANCELED）和运动观测；Currency stale、Input Refresh、重新冻结预算耗尽均有原始 trace。

首个连续运行异常是第二个已接受导航目标进入 CANCELED 后，出现 `POST_QUERY_CURRENCY_CHECK:INPUT_REFRESH_REQUIRED`；随后多个决策在 Currency 检查/恢复重新冻结处终止。最终由 Runner 有界时间门禁停止。该证据同时证明 Planner、Risk/Sensitivity、Working Matrix 和 Ours 生产路径实际参与，不能将失败概括成参数服务或单一 Currency 失败。

本次不构成完整探索样本，不证明算法性能优越性；按合同不进行第二次 Start、不自动进入下一轮或正式论文实验。结构化结果见 [TAG_CH2_E2_OURS_PILOT_CONTINUATION_RESULT.json](TAG_CH2_E2_OURS_PILOT_CONTINUATION_RESULT.json)，统一时间线和五类 CSV 已提交；大型原始日志留在仓库外。
