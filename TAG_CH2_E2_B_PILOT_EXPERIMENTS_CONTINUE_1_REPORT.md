# TAG_CH2-E2-B-PILOT-EXPERIMENTS-CONTINUE-1

状态：`PARTIAL_PENDING_GPT_REVIEW`

## C1 部署身份修复

上轮 `embedded revision mismatch` 的实际根因是构建时没有传入已存在的 `TAG_CH2_BUILD_SOURCE_REVISION_OVERRIDE`，导致安装二进制不包含可核验的完整算法 HEAD。本轮使用冻结算法提交 `2d00fd061bb17c1677fda3e5655d0acfd139983a` 重新构建 `tag_ch2_ros_adapter`，CMakeCache、ELF 字节和 Deployment Manifest 均使用该同一 SHA；`runtime_guards.py validate-manifest` 实际返回 `MANIFEST_VALID`。没有删除或放宽 revision 检查。随后提交的 `9823ef4` 只包含离线分析、台账、报告和证据文件；按 Runner 的完整 HEAD 规则，下一次正式运行必须以最终 HEAD 重新构建/生成 Manifest，不能把本轮 `2d00fd0` 产物直接当作 `9823ef4` 的部署身份。

## C1 运行入口修复

`run_e1_online.sh` 的 lifecycle readiness 循环改为单调墙钟 deadline（180 秒），每个 lifecycle 查询使用短超时，避免单次查询超时在循环中累加。`collect_episode_metrics.py` 已接入 Explorer 就绪后的实际 Runner 路径，启动前保存 PID 身份并在清理阶段有界终止；采集器只记录实际 `/clock`、`/map`、`/odom`，缺失值不填零。

## C2 真实在线尝试

| 尝试 | 结果 |
|---|---|
| 上轮 Original | Manifest 阻断，因构建未嵌入 revision |
| 本轮 Original R2 | 发现 Runner 工作区存在本轮未提交脚本修改，安全阻断，未启动 Benchmark |
| 本轮 Original R3 | 身份修复通过并启动 Benchmark；readiness 持续报告 `Invalid frame ID "odom"`，未确认 SLAM/TF/Nav2完整就绪，`start_request_state=NOT_SENT`，安全清理 |

R3 外部证据目录：`/tmp/e2b_evidence/BOOKSTORE-PILOT-01-R3`。其中保留 `benchmark.log`、`cleanup_stop.log`、`process_cleanup_summary.txt`、`episode_request.json` 及 SHA-256 清单。未发送 Explorer Start、ComputePathToPose 或 NavigateToPose，因此不计正式 Episode。Heuristic 和 Ours 未运行；不得把 readiness 失败替换为在线结果。

本轮计数：`FORMAL_CONTAINER_START_ATTEMPTS=2`（含一次身份修复后的环境启动），`BENCHMARK_START_COUNT=1`，`EXPLORER_START_REQUEST_COUNT=0`，`FORMAL_EPISODE_COUNT=0`，`COMPUTE_PATH_SUBMISSIONS=0`，`NAVIGATE_TO_POSE_SUBMISSIONS=0`。

## C3 离线修订

D1 已按 `risk_input_policy` 分开统计。实际结果与独立复算一致：Core A/B 各12条、各9个无向走廊组；Extended A/B 各102条、各68个无向走廊组；风险—绝对代价偏差 Spearman 分别为 Core A 0.6010628359、Core B 0.5167031396、Extended A 0.4251162126、Extended B 0.4210672175。Extended 风险区间计数为86/16/0，Core为12/0/0。恒定特征相关性保留为 `null`，未写成0。新统计和图表在 `TAG_CH2_E2_B_PILOT_CONTINUE_1_ARTIFACTS/d1_corrected/`。

D2 保留 EP05_M2 和 EP06_M2 的84次既有生产评价结果，新增查询预算—损失、首目标一致率和查询/DP开销图表，未删除负结果或改变Phase 1比例。EP03 本轮未重新执行，未取得可独立归档的完整原始目录，保持此前复用边界。

完整21个固定Problem采集库存已通过 `capture_inventory.csv`（21行）与 `relation_inventory.csv` 交叉筛查，得到14个 `4<=M<=8` 候选。EP01_M5、EP05_M6、EP01_M7保留已有有限参考及可信不可达计数；EP04_M7因来源复验失败排除；其余关系缺口按关系身份计算并保留 `NOT_VERIFIED`。

## 验收矩阵

| 项目 | 状态 | 证据 |
|---|---|---|
| T1 部署身份 | PASS | `MANIFEST_VALID`、CMake override 构建日志（仓库外） |
| T2 生产入口 | PARTIAL | 参数预检通过；真实采集器已接入，但未达到 Explorer Start |
| T3 停止/统计真实性 | PARTIAL | R3 未发送 Start，清理记录真实；完整在线Oracle状态未验证 |
| T4 离线分析修订 | PASS | `d1_corrected/`、D2图表及脚本 |
| T5 三组在线预实验 | NOT_RUN/BLOCKED | Original readiness 阻断；Heuristic/Ours未运行 |
| T6 数据与证据交付 | PARTIAL | readiness 原始日志及结构化摘要已归档；无正式地图/位姿Episode数据 |

`COVERAGE_REFERENCE=NOT_VERIFIED`，`FORMAL_THESIS_STATISTICS=NOT_AUTHORIZED`。剩余阻断是 Bookstore 启动后 `odom` TF/SLAM readiness 未建立；不能通过放宽门禁或重复同一启动解决。探索器仓库未修改。

`RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS`（本轮新增 Runner、采集器、分析脚本、配置和报告均纳入算法仓库；Docker/ROS/Benchmark及完整原始日志保留仓库外并记录身份）。

`ACCEPTANCE_EVIDENCE_INTEGRITY: FAIL`：T5 未完成，不能标记 COMPLETE。
