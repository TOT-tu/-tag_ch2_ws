# TAG_CH2-C4-3-C2-A-NEW-PILOT-CAPTURE

## 状态

`INCOMPLETE`：九个正式 slot 均完成一次真实探索并安全清理，协议和冻结目录可独立复验，但没有产生可选的正式 Problem。不得进入 C4-3-C2-B。

## 身份与边界

- 源码冻结 SHA：`e79a6f2894a520c3577d83865128fff295c2aaa4`
- `origin/main`：`e79a6f2894a520c3577d83865128fff295c2aaa4`
- Explorer SHA：`37db975e0ec26cba504a194b0d5dad2a22d6d012`（未修改）
- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`
- 镜像 ID：`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`
- Protocol V2：`306bbeedb5fe9e8f29207dd7b39be357996bec02c8785a6578531ceb3c4e261e`
- Configuration V3：`ac4475c1f9e5ee3e80057f487ac75f74e02f596d9afae8bbd405f316723ea72a`
- 采样模式：`DISTINCT_CANDIDATE_BATCH_FIRST_SUCCESS`
- Pilot batch：`TAG_CH2_C4_3_C2_A_NEW_PILOT_CAPTURE_20261126_NP3`

历史 V1/V2 文件未修改，核心算法参数未修改；C1 Action、C3 查询和正式风险导出提交数均为 0。

## NP-A/NP-B

V2/V3 身份采用仓库现有规范化 SHA 方法生成。Exporter 增加成功候选批次集合、重复批次统计、失败尝试统计和采集窗口相对时间；Runner 使用桥接网络、1 GiB shm、`:0`、Xauthority、NVIDIA 能力和软件 OpenGL 设置，并移除 offscreen Qt 覆盖。NP-T1 至 NP-T5 均为 `PASS`（`SYNTHETIC_TEST_ONLY`）。Jazzy Debug 构建成功，ROS adapter CTest 21/21 通过。

## NP-C 实际九 slot

运行根目录：`/home/robot/TAG_CH2_C4_3_C2_A_NEW_PILOT_CAPTURE_20261126_NP3`。

PILOT-01 至 PILOT-09 各执行一次 Explorer Start（共 9），每个 slot 的 Start 响应为 accepted/RUNNING，导航目标均由原 Explorer 正常派发；每个 slot 均以 `NO_ELIGIBLE_CAPTURE` 结束，Stop PASS、无停止后新派发、容器删除确认通过。Exporter 均收到非空候选批次，但所有批次的 `source_revision` 为 `UNKNOWN`，Exporter 以 `source_revision is malformed or not in the audited revision allow-list` 拒绝冻结，因此成功导出 Problem 数为 0，严格 C1 有效数为 0，选中数为 0。

这不是通过放宽身份规则修复的：UNKNOWN 未被标记为正式来源，未伪造任何 Problem。原始证据仍保存在仓库外各 slot 的 `attempt/` 目录，尤其是 `c1_export/capture_summary.json`、`capture_events.jsonl`、`runtime/explorer.log`、`real_execution_summary.json` 和清理记录。

## NP-D 冻结与独立复验

唯一选择目录：`/home/robot/TAG_CH2_C4_3_C2_A_NEW_PILOT_CAPTURE_20261126_NP3/selection/`，证据类型为 `REAL_ROS_EVIDENCE`，包含固定四文件。磁盘复验命令：

```bash
python3 scripts/c4/c4_3_validate_pilot_freeze.py \
  --freeze /home/robot/TAG_CH2_C4_3_C2_A_NEW_PILOT_CAPTURE_20261126_NP3/selection \
  --protocol TAG_CH2_C4_3_SELECTION_PROTOCOL_V2.json \
  --configuration TAG_CH2_C4_3_PILOT_CAPTURE_CONFIGURATION_V3.json
```

结果 `PASS`，`source_revalidation=DISK_RELOADED`，`record_count=0`，`selected_count=0`。冻结 Manifest SHA 为 `23658f98df135d3b3dd8921c1f5644ea1daf42ab51f8f275c8f7a405819020d1`。因此本轮分类为 `PILOT_CAPTURE_PROTOCOL_EXECUTED / SELECTION_FREEZE_VERIFIED / NO_SELECTED_PROBLEMS`，而不是 `NONEMPTY_SELECTION_ESTABLISHED`。

## 测试矩阵

| 项目 | 结果 | 证据 |
|---|---|---|
| NP-T1 批次采样状态 | PASS | `scripts/c4/tests/test_c4_3_c2_a_new_pilot_capture.py` |
| NP-T2 部署/就绪/异常分类 | PASS | 同上及既有 recovery tests |
| NP-T3 记录/选择资格 | PASS | 同上 |
| NP-T4 四文件/磁盘复验 | PASS | 同上，及外部 selection 复验 |
| NP-T5 部署预检/身份 | PASS | 同上，Jazzy Debug deployment |
| ROS adapter CTest | PASS 21/21 | 外部 Debug 构建日志 |
| 真实九slot正式采集 | PASS（执行完成） | 外部 NP3 原始证据 |
| 正式入选案例 | NOT_OBTAINED | `selected_count=0` |

## 未解决问题

部署构建的 Explorer 二进制在 CMake 找不到其 Git 元数据时编译为 `FRONTIER_EXPLORATION_SOURCE_REVISION=UNKNOWN`，与 Exporter 的严格 allow-list 不匹配。该问题在正式运行中被正确拒绝，不能通过修改身份规则或重跑已执行 slot 解决。本阶段因此保持 `INCOMPLETE`；需要新的、明确授权的部署重建和新批次采集才能取得正式案例。

`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`、`DATASET_ADMISSION=NOT_GRANTED`，不进入 C4-3-C2-B。

## Git完整性

`RUNTIME_DEPENDENCY_GIT_COVERAGE=PASS`：本阶段正式入口、V2/V3配置、采样修复、独立验证器和NP测试均已纳入Git；大型ROS原始日志、地图、容器和构建产物留在外部运行根目录。
