# TAG_CH2-C4-1-C2-VERIFY-4-SERVICE-DISCOVERY-FIX

## 最终状态

`INCOMPLETE`；最终分类：`FULL_M3_EXECUTION_BLOCKED`。

本轮完成 Service 分类修复、离线回放、Debug 构建和必要回归。唯一实际 ROS 环境已启动并完成受控 Map/Planner 进程清理，但在 Context 建立阶段因部署容器缺少 `TAG_CH2_IMAGE_ID` 而停止；没有创建正式 Batch，也没有发送任何 `ComputePathToPose`。根据指令的单次环境硬上限，不再重启或重试。

## 1. 源码与部署身份

- 算法源码冻结 SHA：`d021c8e4391529225430d00c627f681b7d08efcd`
- 证据提交基线 SHA：`1c0f984`；最终 SHA 以本报告勘误提交后的 Git HEAD 为准。
- 探索器 SHA：`37db975e0ec26cba504a194b0d5dad2a22d6d012`
- Docker：`autonomous-exploration-benchmark:jazzy-harmonic`，`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`
- Controlled Probe SHA-256：`6dba757b7b720fba514a692405d520edc5cfa4c7454005f19542d047a7d5cb4a`
- Passive Probe SHA-256：`89d54eda99bc7f4678b7b2018b2750ca75fb33bc12869fb603538b9057e3e4d1`
- Graph：`10000 ms / 50 ms / 2 observations / 100 ms separation`
- 分类版本：`SERVICE_DISCOVERY_V2`

## 2. SF-A/B 修复

`GraphServiceIdentity` 现在按三态处理：服务数量为 0、查询结果尚未确认归属或单个服务暂时未确认时为 PENDING；重复服务、明确错误类型或正向错误归属为 CONFLICT；数量、类型、归属均满足合同才为 VALID。Publisher 缺失时已有明确服务冲突不会被隐藏。Controlled/Passive Probe 同步使用该语义，审计保留原始计数、发现、归属和冲突字段，并写入 `SERVICE_DISCOVERY_V2`。

Graph 失败异常前缀不再把身份冲突包装成 `GRAPH_DISCOVERY_TIMEOUT`。Python 独立验证器同步了 count=0、未确认归属、明确冲突和稳定性重置规则。

历史 VERIFY-3 的 203 ms 原始状态仍为 `GRAPH_SERVICE_IDENTITY_MISMATCH`；离线反事实回放为 `GRAPH_SERVICE_NOT_YET_DISCOVERED`，后续两条恢复观察仅为合成数据。原始 Audit SHA `c76105eedc85d585c2a629b58bc1b6074f1e7235ebc4e8837643a7cb5da3cf33` 未修改。

## 3. SF-C 测试与构建

- SF-T1—SF-T6：PASS，命令及断言记录在 `TAG_CH2_C4_1_C2_VERIFY_4_SERVICE_DISCOVERY_FIX_OFFLINE_TEST_EVIDENCE.json`。
- 历史 Graph 回归：45/2233 ms、15/711 ms、63/3151 ms，PASS。
- Jazzy Debug 构建：PASS；`NDEBUG` 未定义。
- 5 项必要 CTest：5/5 PASS：
  `test_tag_ch2_planner_query_contract`、`test_tag_ch2_planner_action_executor`、`test_tag_ch2_graph_confirmation`、`test_tag_ch2_c4_1_c2_fix_1`、`test_tag_ch2_c4_1_c2_fix_1_patch_1`。
- 构建目录：`/home/robot/TAG_CH2_C4_1_C2_VERIFY_4_SERVICE_DISCOVERY_FIX_BUILD_20261124_R4`。

历史 VERIFY-3 统计勘误：`not_started_relation_count` 原值 4，按 `9 - 4` 更正为 5；`coordinator_run_count=1` 与实际逐边 Runner 调用次数分离；未执行的失败关系 H0 恢复标记为 `NOT_RUN`。历史原始运行文件字节未修改。

## 4. SF-D 实际运行

运行目录：`/home/robot/TAG_CH2_C4_1_C2_VERIFY_4_SERVICE_DISCOVERY_FIX_20261124_R3_PARENT/run`。

首次容器调用在 Git dubious ownership 检查阶段停止；第二次因输出目录预先存在停止；二者均未初始化 ROS。唯一实际启动 ROS 的调用随后完成 Map/Planner 启动及清理，但 `ControlledPlannerEnvironment.establish()` 读取 `TAG_CH2_IMAGE_ID` 时抛出：

`KeyError: 'TAG_CH2_IMAGE_ID'`

本次结果：

- `batch_created=false`
- `coordinator_invoked=false`
- `coordinator_run_called=false`
- `action_submission_count=0`
- `runner_invocation_count=0`
- `cleanup.status=PASS`
- `COMPLETE_PREFLIGHT_STATUS=NOT_REACHED`

这不是 Service 恢复失败证据，而是部署环境变量阻断。由于本轮禁止重新启动环境，`REAL_SERVICE_PENDING_RECOVERY` 为 `NOT_VERIFIED`，`RELATION_1_TO_2_EXECUTION_VERIFIED` 为 `NOT_VERIFIED`。

## 5. SF-E 资格结论

正式来源验证、独立参考代价、9条关系完整性和参考矩阵资格均 `NOT_ELIGIBLE`。没有 Batch ID、没有关系 Attempt、没有真实 Action、没有新的参考代价；不得授予 `FULL_M3_EXECUTION_VERIFIED`、C4 Reference Complete 或 L3。

## 6. 证据与 Git 覆盖

证据目录：`TAG_CH2_C4_1_C2_VERIFY_4_SERVICE_DISCOVERY_FIX_ARTIFACTS/`。

包含当前实际运行的 `run_result.json`、`source_identity.json`、`cleanup_audit.json`，离线测试证据、历史失败回放、部署身份和 SHA-256 inventory。历史失败 Audit/Qualification 作为 `HISTORICAL_REAL_OBSERVATION` 保存；反事实回放明确标为 `OFFLINE_COUNTERFACTUAL_REPLAY`，合成恢复明确标为 `SYNTHETIC_RECOVERY_TEST`。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`。本轮源码、测试、验证器和报告均在算法仓库；Docker/ROS 镜像及原始运行目录为外部依赖，身份和路径已记录。探索器仓库未修改。

## 7. 验收矩阵

| 项目 | 结果 |
|---|---|
| SF-T1—SF-T6 | PASS |
| SF-T7 Jazzy Debug/CTest | PASS |
| SF-T8 同环境完整 PREPARE | BLOCKED（缺少 `TAG_CH2_IMAGE_ID`） |
| SF-T9 真实完整 M=3 Batch | NOT_RUN（安全停止前未创建 Batch） |
| SF-T10 逐边 Action/H0 | NOT_RUN |
| SF-T11 正式来源验证 | NOT_ELIGIBLE |
| SF-T12 参考矩阵/L3 | NOT_ELIGIBLE |
| SF-T13 原始证据/清理 | PASS（清理 PASS；无 Batch 原始证据可导出） |

`NAVIGATE_TO_POSE_SUBMISSIONS=0`，`NEW_PILOT_EPISODE_COUNT=0`，未进入 C4-3-C。
