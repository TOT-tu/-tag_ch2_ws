# TAG_CH2 Experiment 1：新采集可行性审查

结论：`PARTIAL`，对应总状态 `EXPERIMENT1_DESIGN_FROZEN_WITH_ENGINEERING_BLOCKERS`。本轮只读审查，不启动 Bookstore/Corridor、Gazebo、Explorer 或 Nav2 Action。

## 1. C1/C4 现状

现有 C1 runner `scripts/c3/run_c4_1_c1_real_capture.py` 的边界支持最多 3 个 Navigate goal、最多 3 个导出 Problem、90 秒窗口，严格验证每个 Problem 的候选和 (M^2) 关系；代码也能保留多个导出 Problem。历史 R12 工程证据还显示单个会话曾导出三个 M=2 Problem。

但当前 C4-3 选择协议 `scripts/c4/c4_3_selection_protocol.py` 明确 `one_case_per_episode=True`，其冻结协议是按目标 M 选择每个 Episode 的第一个合格案例。它不支持本任务要求的“每 Episode 最多 3 个入选 Problem”的研究选择语义，也不能仅靠修改字符串证明支持。

因此最小工程改动是新增独立 Experiment 1 选择/冻结入口：保留事件顺序、允许最多 3 个不同 Candidate Batch、绑定 Problem/地图/候选身份、保存未命中原因，并禁止读取参考、风险或首目标结果。不得改写旧 C4 协议。

## 2. M/K 和历史可行性

历史 C1 inventory 已有 M=5/6/7，但全部历史 K=4；新配置要求 K=8，且现有验证过的 C4 配置冻结的是 `configured_planning_horizon=4`、`effective_horizon=min(4,M)`。因此“代码字段可表达”不等于“已验证的 M=4..7,K=8 入口”。需要一次离线配置/导出器专项验证，再申请真实采集。

C1 的 M² 有向关系结构已经在 21 个历史 Problem 中逐项核对；这证明结构生成能力，不证明新 K=8、部署身份和在线时间开销已经通过。

## 3. Bookstore、Corridor、起点

- Bookstore：已有 S0 和历史 M=5/6/7 Problem，作为下一阶段优先场景有工程基础；但 M=5 的历史风险存在 9 条截断，90 秒内连续获取 3 个主要范围 Problem 没有事件级证据。
- Corridor：仓库外 benchmark 中存在 `simulation/worlds/corridor/corridor.world`，并有通用 spawn/launch 入口；本轮没有发现绑定 Experiment 1 的 C1 Candidate Batch、M 分布、固定起点、Costmap/Planner 参考矩阵或成功清理证据。因此必须报告 `CORRIDOR_CANDIDATE_DISTRIBUTION_NOT_VERIFIED`，不能宣称 Corridor 能产生 M=4..7。
- 起点：不能依据当前证据批准第二起点。先用同一固定起点完成事件/候选分布审计；若重复 Problem 或 M<4 被证实，再提出第二起点候选并另行授权。当前 Q13 为 `NOT_VERIFIED`，不是“需要”。

## 4. 90 秒和采样间隔

90 秒是旧 C4 运行上限，不是新设计的成功概率保证。现有审计材料没有完整、可绑定的冻结事件时间线，无法比较 5/10/15 秒间隔下的入选数量、候选重复度、地图状态差异和导航目标间隔。因此：

- `90 秒内 3 个 M=4..7 Problem`：`NOT_VERIFIED`；
- `SAMPLING_INTERVAL_NOT_YET_JUSTIFIED`；
- 不能为凑足 3 个 Problem 选择相邻近重复状态；
- 若补齐时间线后 90 秒不足，应提出统一有界窗口，但本轮不改真实上限。

## 5. 选择、停止和清理条件

后续若获独立运行授权，单 Episode 只允许一个新身份和最多三个选中 Problem；每个入选 Problem 必须有唯一 Problem ID、Candidate Batch、地图/Costmap 版本、真实事件时间和配置身份。达到 3 个合格 Problem、达到窗口、收到终止条件或出现安全门禁失败时停止；必须确认 Action 终态、Explorer Stop、环境清理和证据可读性。失败不补跑凑数。

最小阻断不是“再增加运行次数”，而是：新选择入口 + M/K=8 离线资格验证 + 事件时间线/重复性审计 + Corridor 候选分布证据。

证据：`scripts/c3/run_c4_1_c1_real_capture.py`、`scripts/c4/c4_3_selection_protocol.py`、`TAG_CH2_C4_3_C1_CLOSEOUT_1_REPORT.md`、`TAG_CH2_C4_3_C2_A_EXPLORER_READINESS_RECOVERY_REPORT.md`、`/home/robot/autonomous-exploration-demo-benchmark/simulation/worlds/corridor/corridor.world`。
