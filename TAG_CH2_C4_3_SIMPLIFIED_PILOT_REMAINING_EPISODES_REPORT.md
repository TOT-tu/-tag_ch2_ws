# TAG_CH2-C4-3-SIMPLIFIED-PILOT-REMAINING-EPISODES

## 状态

`INCOMPLETE`：经用户明确授权，已对身份冲突的 EP02 执行一次独立重试。重试使用唯一 `run_id=43020`，真实就绪、严格 C1 和安全清理均通过，并取得一个 M=2 的范围合格案例。由于用户只授权了这一次重试，本轮不自动启动 EP03—EP06；六 episode 计划仍未完成。

## Episode 结果

| Episode | Attempts | Start | Observed M | Exports | Strict C1 | Selected | Termination | Safety |
|---|---:|---:|---|---:|---:|---:|---|---|
| EP01（历史） | 2 | 1 | 1,5,7 | 3 | 3 | 0 | `NO_ELIGIBLE_CAPTURE` | PASS |
| EP02 | 2 | 2 | 2,6,7 | 3 | 3 | 1（待审查） | `NO_ELIGIBLE_CAPTURE` | PASS |
| EP03 | 0 | 0 | — | 0 | 0 | 0 | `NOT_RUN` | NOT_RUN |
| EP04 | 0 | 0 | — | 0 | 0 | 0 | `NOT_RUN` | NOT_RUN |
| EP05 | 0 | 0 | — | 0 | 0 | 0 | `NOT_RUN` | NOT_RUN |
| EP06 | 0 | 0 | — | 0 | 0 | 0 | `NOT_RUN` | NOT_RUN |

EP02 初次尝试因复用 EP01 的 `run_id=43002` 被身份门禁阻断。用户随后明确授权一次重试；重试使用 `run_id=43020`，真实就绪为 PASS，Explorer Start 一次，原 Explorer 派发 3 个 NavigateToPose 目标，Exporter 导出 3 个 Problem，Stop、进程和容器清理均 PASS。三条 Problem 严格 C1 验证通过，M 依次为 2、6、7，首条 M=2 在范围上合格；该案例仍需 GPT 逐案例审查，未执行任何参考查询。

## EP01 记录补齐

EP01 三个 Problem 的 Manifest SHA-256 已从实际文件计算并写入 `TAG_CH2_C4_3_SIMPLIFIED_PILOT_CASE_INVENTORY.csv`：

- M=1：`f14556c7541d61b0336a71bd28b4bfacc2313e73c997363bf609be027fb0b583`
- M=5：`174568bcff885d5fa48c1782db82be50c919b63af8f2a5c9d209f37afc61de05`
- M=7：`aca52f5fe388fe7b32822e35ce517b5e0d2a8d5783fbc2645868a62193bb0a89`

EP01 已消费 1 个正式 episode，成功导出 3 个，严格 C1 有效 3 个，范围合格 0 个，选择 0 个；不启动新的 EP01。

## 证据与边界

- EP02 原始证据：`/home/robot/TAG_CH2_C4_3_SIMPLIFIED_PILOT_REMAINING_20261126/EP02/attempt_01`
- EP02 重试原始证据：`/home/robot/TAG_CH2_C4_3_SIMPLIFIED_PILOT_REMAINING_20261126/EP02/attempt_retry_02`
- EP01 原始证据：`/home/robot/TAG_CH2_C4_3_SINGLE_EPISODE_CAPTURE_20261126_EP01_RUN3_ATTEMPT_02_200650`
- 机器结果：`TAG_CH2_C4_3_SIMPLIFIED_PILOT_REMAINING_EPISODES_TEST_RESULT.json`
- Episode 汇总：`TAG_CH2_C4_3_SIMPLIFIED_PILOT_EPISODE_SUMMARY.csv`
- Problem 清单：`TAG_CH2_C4_3_SIMPLIFIED_PILOT_CASE_INVENTORY.csv`

```text
REFERENCE_QUERY_SUBMISSION_COUNT = 0
NEW_L3_QUALIFICATIONS = 0
NEW_RISK_EXPORTS = 0
SOURCE_MAP_ASSOCIATION = NOT_VERIFIED
REFERENCE_QUALIFICATION = NOT_RUN
DATASET_ADMISSION = NOT_GRANTED
```

RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS。正式入口和本轮文档/清单均纳入算法仓库；大型 Problem、地图和 ROS 日志继续保留仓库外。`ACCEPTANCE_EVIDENCE_INTEGRITY: FAIL`，因为六 episode 计划尚未完成，且 EP02 实际发送了两次 Start（初次身份错误后按用户授权重试）；选中案例仍待 GPT 审查。Explorer 仓库未修改。
