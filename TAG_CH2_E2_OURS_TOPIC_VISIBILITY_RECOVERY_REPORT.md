# TAG_CH2-E2-OURS-TOPIC-VISIBILITY-RECOVERY-AND-RUNTIME-PROFILE-VERIFY

## 结论

本任务已完成正式交付。Stage A 的 topic audit JSONL 写入失败门禁已修复并通过专项测试；随后按合同仅执行一次 Bookstore `readiness-only` 真实运行。运行结果为 `READY_NO_START`：Explorer Start 未发送，NavigateToPose、Planner 查询和正式探索均为 0，运行后完成清理。

本次运行确认当前 Debug 部署中的 Ours 配置和两条决策 topic 可见性有效。历史 attempt_03 的 `Unknown topic` 首个异常已被当前部署复现性检查消除，但现有证据不足以把历史故障唯一归因于某一个 ROS 机制；历史故障分类保留为 `ROOT_CAUSE_UNDETERMINED`，不能改写为确定的 RMW、Domain 或参数错误。

## 身份与配置

| 项目 | 值 |
|---|---|
| Algorithm runtime/build SHA | `33a448416f0f3c123dd694ade997cf12a11c4ae0` |
| Explorer SHA | `ec26b870c93dc75aa5c8e33da1f51a1a8bfa81e5` |
| 分支 | Algorithm `main`; Explorer `tag-ch2-dev` |
| 模式 | `TWO_STAGE_OURS_ONLINE` |
| Ours 参数 | strategy=`two_stage_ours`, M=12, K=8, Bq=3, Bdp=32, alpha=0.4 |
| ROS/image | Jazzy; `autonomous-exploration-benchmark:jazzy-harmonic@sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59` |
| Domain/RMW | `ROS_DOMAIN_ID=222`; actual `rmw_fastrtps_cpp`; `ROS_LOCALHOST_ONLY=0` |
| Deployment manifest | `/home/robot/TAG_CH2_E2_OURS_TOPIC_VISIBILITY_RECOVERY_74002_DEPLOYMENT/deployment_manifest.json`，SHA256 `4774d83767410c165639fd335789050b299c4e3d96e8ff157e688fd74a8c83bb` |

Parameter readback verified all 76 required parameters. The production identities were `/frontier_explorer` and `/tag_ch2_online_decision_node`; their executable and mapped project artifacts were captured.

## Stage A：门禁修复与验证

`scripts/e1/prestart_topic_check.sh` now checks the Python JSONL writer exit status. A failed write emits `PRESTART_TOPIC_AUDIT_WRITE_FAILED`, returns nonzero, and stops before the second topic, parameter gate, or Start. The deterministic directory/file-path conflict test is included in `scripts/e1/test_prestart_topic_checks.py`.

Executed evidence:

- `python3 -m unittest scripts/e1/test_prestart_topic_checks.py -v`: 6/6 PASS.
- Existing affected regression tests: 9/9 PASS.
- `bash -n` on the modified shell scripts: PASS.
- `git diff --check`: PASS.

## Stage B：唯一 readiness-only 运行

Run identity `74002`, episode `TAG_CH2_E2_OURS_TOPIC_VISIBILITY_RECOVERY_20261210`; official `capture_e2_runner → run_e2_experiment.sh → run_e1_online.sh` path, persistent lifecycle gate.

| Evidence | Result |
|---|---|
| E2 runner / deployment manifest | PASS |
| Persistent Nav2 GetState gate | PASS; bt_navigator/controller_server/planner_server all active |
| Prestart parameter gate | PASS; 76/76 required parameters match |
| `decision_request` topic | PASS; expected type; publisher count 1; subscription count 1 |
| `decision_result` topic | PASS; expected type; publisher count 1; subscription count 1 |
| Explorer Start | NOT SENT |
| real ROS start count | 0 |
| NavigateToPose submissions | 0 |
| Planner submissions | 0 |
| cleanup | PASS; all started process identities confirmed terminated |

The topic checks are the production prestart records in `episode/prestart_topic_checks.jsonl`, not a synthetic assertion. The corresponding stdout records contain the ROS-reported message type and endpoint counts. A separate verbose topic query was attempted only after the short readiness run had already cleaned up; it returned `Unknown topic` and is explicitly excluded from acceptance evidence.

## 历史异常与根因分类

历史 `readiness_attempt_03/outer_capture/runner_stderr.log` 的首个异常为 `Unknown topic '/explore/tag_ch2/decision_request'`。直接停止原因为 prestart topic gate 拒绝，因而未进入 parameter gate/Start；后续无法恢复的原因是 E1 合同要求 topic gate 失败即终止，且当时没有允许重启的清理后新诊断证据。

本次使用当前源码、Debug 二进制、部署 manifest、Domain/RMW 和完整参数回读后，两条 topic 均成功发现。因此可确认当前部署链路有效；但没有历史运行中同时存在的 endpoint、直接 graph snapshot 或参数/二进制反证，不能把历史异常进一步唯一判定为 `WRONG_EFFECTIVE_PARAMETER`、`WRONG_DEPLOYMENT_OR_BINARY`、`ROS_GRAPH_DISCOVERY_FAILURE`、`ROS_DOMAIN_OR_RMW_MISMATCH` 或 `TRANSIENT_DISCOVERY_DELAY`。最终分类：`ROOT_CAUSE_UNDETERMINED`。

## 方法边界

本轮是 readiness-only，不执行 Phase 1/Phase 2 查询、Risk×Sensitivity 优先级、Working Matrix、Final DP、Fallback、Currency refresh、NavigateToPose 或导航恢复。因此 `OURS_METHOD_PARTICIPATION` 为 `NOT_TESTED`，不能从本轮声明两阶段方法已参与，也不能声明算法性能优越性。

## 证据路径

完整原始证据保留在仓库外：

`/home/robot/TAG_CH2_E2_OURS_TOPIC_VISIBILITY_RECOVERY_74002_EVIDENCE/readiness_attempt_01/`

关键文件包括 `outer_capture/runner_exit_status.json`、`episode/prestart_topic_checks.jsonl`、`episode/prestart_parameter_readback.json`、`episode/prestart_start_gate_audit.json`、`episode/persistent_lifecycle_gate_validation.json`、`episode/explorer_process_identity.json`、`episode/tag_ch2_process_identity.json`、`runtime_environment_fingerprint.json`、`episode/process_cleanup_summary.txt` 和 `evidence_manifest.json`。`evidence_manifest.json` SHA256 为 `7a4559c386610040937ac202766f06d6c4cbf75e894bc3e6be4bded4094acf73`。

运行身份登记在 `/home/robot/TAG_CH2_RUN_ID_REGISTRY.json`。本仓库交付的 runtime profile 为 `TAG_CH2_OURS_RUNTIME_PROFILE_CANDIDATE_V1.json`，状态为 `READINESS_VERIFIED`，明确 `full_exploration_verified=false`。

不自动启动下一轮 Bookstore 或正式论文实验。

## 交付自审

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`。正式入口为 `capture_e2_runner.py → run_e2_experiment.sh → run_e1_online.sh`；本轮修改的 prestart gate、专项测试、E2 配置和 launch 依赖均纳入本次提交。Docker/Jazzy/Nav2/Explorer 原始日志、部署产物和完整运行证据按合同保留在仓库外，并以运行时 fingerprint、deployment manifest SHA 和 evidence manifest SHA 记录身份；不存在仅依赖仓库外自编写脚本才能复现的项目自有正式入口。

`ACCEPTANCE_EVIDENCE_INTEGRITY: PASS`（仅针对本任务的 Stage A 修复、配置传播审计和 readiness-only 验收）。完整探索、Phase 1/Phase 2、导航、Planner、Currency、Fallback 及性能结论均为 `NOT_RUN`/`NOT_TESTED`，不属于本轮 PASS。

验收映射：

| requirement_id | production_entrypoint / implementation | actual test or observation | status | evidence |
|---|---|---|---|---|
| A1 | `scripts/e1/prestart_topic_check.sh` JSONL writer | directory/file-path conflict causes `PRESTART_TOPIC_AUDIT_WRITE_FAILED` and nonzero return before second topic | PASS | `scripts/e1/test_prestart_topic_checks.py`; 6/6 |
| A2 | `run_e1_online.sh` prestart ordering | topic gate remains before parameter gate and Start | PASS | same test suite; ordering assertion |
| A3 | E2→E1→Launch→ROS parameter chain | 76 required parameter results match in the real readiness run | PASS | external `episode/prestart_parameter_readback.json` |
| B1 | production prestart topic checks | both decision topics report expected type and 1 publisher/1 subscription | PASS | external `episode/prestart_topic_checks.jsonl` and stdout files |
| B2 | persistent lifecycle admission | all three Nav2 lifecycle nodes active through Persistent GetState | PASS | external `episode/persistent_lifecycle_gate_validation.json` |
| B3 | Start boundary and cleanup | Start not sent; action/planner counts 0; all started identities terminated | PASS | external `episode/readiness_only_result.json`, `process_cleanup_summary.txt` |
| B4 | Ours method participation | no exploration was authorized in readiness-only scope | NOT_TESTED | external `episode/episode_request.json` |

Skill self-check: `SKILL_SOURCE_PATH=/home/robot/.agents/skills/tag-ch2-delivery/SKILL.md`; `SKILL_ACTIVE_PATH=/home/robot/tag_ch2_ws/.agents/skills/tag-ch2-delivery/SKILL.md`; both resolve to SHA256 `1f5869bfe21f08498673e081fb62416ffa93b826e05d0a3b28a773772c2007f2`; `SKILL_POLICY_MARKER_FOUND=PASS`; `SKILL_CONTENT_MATCH=PASS`; `SKILL_RUNTIME_ACTIVATION=READ_AND_USED`。
