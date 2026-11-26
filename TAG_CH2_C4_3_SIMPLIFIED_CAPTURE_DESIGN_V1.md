# TAG_CH2-C4-3-SIMPLIFIED-CAPTURE-DESIGN-V1

## 1. 研究决策与边界

本设计暂停旧的九槽自动化路线。`FIRST-SLOT-GATE-PATCH-1`保留为
`PARTIALLY_ACCEPTED`，其历史报告中的`ACCEPTANCE_EVIDENCE_INTEGRITY_FAILED`
不被覆盖；旧九槽路线状态为`SUSPENDED_BY_RESEARCH_DESIGN_DECISION`。

本设计只定义单 episode 先导采集和逐案例核验，不授予真实运行或参考查询授权。

```text
场景                 Bookstore
计划正式 episode      6（每个独立冷启动）
每 episode            最多一次 Explorer Start、最多一个 Problem、最多一次采集窗口
允许候选规模          2 <= M <= 4
K                     min(4, M)
采集时长上限           90 s
成功导出上限           3
导航目标上限           3
采样模式               DISTINCT_CANDIDATE_BATCH_FIRST_SUCCESS
```

六个 episode 是先导技术规模，不是统计独立样本；同一 episode 的多个 Problem 不能
作为多个独立样本。失败或未命中不追加替代 episode，也不根据风险、参考代价或策略
效果挑选案例。

## 2. 单 episode 协议

1. 运行前固定 protocol/configuration、算法 HEAD、冻结 Explorer revision、Docker
   image、部署文件摘要和有效参数来源。
2. 创建唯一 `episode_id`、`run_id` 和仓库外证据目录；启动 benchmark、等待稳定
   SLAM/Nav2/TF/时钟/Costmap/Action server 门禁。
3. 仅启动一个 Explorer；Exporter 使用显式 `start_capture` 窗口和
   `DISTINCT_CANDIDATE_BATCH_FIRST_SUCCESS`。
4. 按 `capture_events.jsonl` 的实际成功发布顺序读取 Problem。逐个执行严格 C1、
   来源 revision、原始事件绑定、M/K/关系数量和配置复验。
5. 选择同一 episode 中首个满足全部条件且 `2<=M<=4` 的 Problem；不合格记录保留
   原因（M 不符、C1 失败、来源不符、配置不符、窗口/安全失败等）。
6. 在采集窗口结束后立即 Stop，确认目标终态、无 Stop 后新派发、进程清理和容器
   删除事实。正常无合格 Problem 与系统性安全故障分开记录；系统性故障停止后续
   运行授权。

选择条件不包含参考路径代价、风险特征或策略评价。`strict C1 PASS` 只产生
`EXPLORATORY_TECHNICAL_CASE`候选，不自动产生参考或数据集资格。

## 3. 生产入口可行性核查

| 能力 | 实际入口 | 当前状态 | 简化路线结论 | 必要最小修改 |
|---|---|---|---|---|
| 单 episode benchmark/Explorer 冷启动 | `scripts/c3/run_c4_1_c1_real_capture.py::run_capture` | 门禁、唯一 Explorer、Stop/清理已有 | REUSABLE | 下一运行复核实际部署身份 |
| 显式采集窗口 | `tag_ch2_fixed_problem_exporter.launch.py` + `start_capture` | 参数类型显式；窗口由 exporter 控制 | REUSABLE | 无 |
| 候选批次采样 | `capture_sampling_mode` | `DISTINCT_CANDIDATE_BATCH_FIRST_SUCCESS` 已接入 | REUSABLE | 无 |
| 任意合法 M | `--target-candidate-count`、`inspect_problem` | 工程模式可接受任意有限 M；正式选择需额外执行 `2<=M<=4` 过滤 | MINIMAL_PATCH_REQUIRED | 单 episode 选择器明确范围，不使用旧 slot 目标 |
| 导出/导航/时长限制 | runner 参数与 dispatch 日志 | 上限有界；最终时长、成功导出和安全资格已由离线修复定义 | REUSABLE | 真实运行前核对 runtime 证据 |
| 严格 C1 Problem | `validate_c1_problem.py` + `inspect_problem` | 已在历史 M=2/M=3/XR 证据中通过 | REUSABLE | 逐案例复验 |
| 配置及来源身份 | `validate_deployment`、`validate_explorer_parameters`、`validate_problem_configuration` | 可重算，不信任 metadata PASS | REUSABLE | 运行时保存有效参数 |
| Stop/清理 | runner `finally`、runtime `process_cleanup.json` | 路径和删除事实已在 PATCH-1 修复 | REUSABLE | 真实运行验证 |
| 九槽批次暂停/恢复 | `c4_3_run_pilot_capture.py` | 与本设计无关 | NOT_REQUIRED_IN_SIMPLIFIED_ROUTE | 不继续修复旧自动编排 |

`engineering_verification`只改变目标 M 的匹配语义，不能替代正式案例范围过滤，不能
把工程证据直接标记为正式 pilot。新的单 episode 任务应显式传入一个唯一 run_id 和
采集目录，不调用旧九槽入口。

## 4. 最小案例证据合同

每个 episode 的仓库外目录至少包含：

- episode 注册、场景、参数和 protocol/configuration 身份；
- Docker image ID、Explorer/Exporter/Control 二进制 SHA-256、冻结源码 revision；
- Explorer 有效参数、SLAM/Nav2 配置来源及部署复验；
- Start 响应、候选批次和 publisher/source identity 观察；
- `capture_events.jsonl`、全部 Problem 目录、严格 C1 日志；
- capture window 起止、终止原因、导航派发和 Stop/Action 终态；
- `runtime/process_cleanup.json`、宿主机 `container_cleanup.json`；
- 选择/排除记录及每个文件的 SHA-256；
- 最终案例身份和原始文件摘要。

案例资格分层：

```text
ENGINEERING_EVIDENCE
  -> EXPLORATORY_TECHNICAL_CASE
  -> PRE_QUERY_SELECTED_PILOT_CASE
  -> REFERENCE_QUALIFIED_CASE
  -> DATASET_ADMITTED_CASE
```

每一级均需新的合同检查；严格 C1、非空记录或历史参考结果不能跳级。

## 5. 历史证据与参考工具链

- M=2 Problem `2c5ed...cc7478`：原始目录、严格 C1、配置和完整 M² 参考/L3
  证据可读取；已有 `REFERENCE_DATA_VALID`，可作为历史探索性技术案例。不得重复
  查询或把历史结果当作本轮事前盲选。
- M=3 Problem `5eea...b1126`：历史九关系记录包含 `NO_VALID_PATH`，不是完整有效
  参考矩阵；只能作为失败状态/查询覆盖诊断案例。
- XR 的 `fe634...`、`f552...`、`f8df...` 三个 Problem 均来自同一 episode，虽
  严格 C1 和配置复验可通过，不得作为三个独立正式样本；可按原始事件顺序登记为
  一个历史工程 episode 的探索性案例集合。

后续单案例参考顺序固定为：

```text
案例清单冻结
 -> deployment/Context/H0 复验
 -> C2 受控环境恢复
 -> C3 有向关系逐边查询
 -> 原始 Action 与 Costmap 恢复证据
 -> 独立路径长度/统一代价复算
 -> L3 完整性和身份验证
 -> A/B 风险导出及独立验证
 -> D0-EVAL 离线评价
```

`validate_frozen_selection()`不再作为唯一准入入口；任何参考计算前仍必须满足
来源、Context、完整 M²、独立代价复算和 L3 门禁。

## 6. 仍需保留的问题

真实采集前仍须验证有效参数、来源身份、时钟/进程故障边界、地图同源及恢复证据。
`SOURCE_MAP_ASSOCIATION=NOT_VERIFIED`，`DATASET_ADMISSION=NOT_GRANTED`。
本设计不修改生产代码、协议 V1/V2 或配置 V2/V3，不启动真实环境。
