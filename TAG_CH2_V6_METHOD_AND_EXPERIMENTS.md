# TAG_CH2 V6 方法与实验状态

## 当前功能分支

V6.7 使用 FULL_PLANCOST_DA_DIRECTION_V1。V6.8 的四模式入口仍在验收。下表记录设计与核对范围，不授权真实运行。历史 A1–A4、选择性代价精化、三基线合同和旧版 Ours 报告保留原有适用范围。

1. [候选池](src/tag_ch2_path_refinement/src/tag_ch2_candidate_contract.cpp)使用有效前沿代表点。预筛选按欧氏距离除以前沿簇规模的 α 次幂排序。主配置 α 为 0，0.5 已用于工程对照。只在裁剪时改变成员，再按确定性顺序分配编号。
2. [滚动决策](src/tag_ch2_path_refinement/src/tag_ch2_full_plancost.cpp)对最多 4 个候选解析 M² 条有向关系。使用有效规划路径长度，可信不可达与未知分开处理。未知或不完整矩阵禁止进入求解。
3. [子集 DP](src/tag_ch2_path_refinement/src/tag_ch2_competition.cpp)从 min(3,M) 开始逐层找最长可行访问序列。数量不足与不可行降层分开统计。每层比较相同长度下各首目标的最小序列代价。
4. [首目标选择](src/tag_ch2_path_refinement/src/tag_ch2_da_etpp.cpp)在同层最小总代价的 1.10 倍以内评价候选。联合分数采用归一化相对距离优势与 0.20 倍方向一致性之和。只派发首目标。10% 约束仅适用于本轮序列。

## 方法身份与范围

| 代号 | 策略或算法 ID | 用途 |
|---|---|---|
| J | FULL_PLANCOST_DA_DIRECTION_V1 | 联合模式，原 full_plancost 别名 |
| P | FULL_PLANCOST_DP_V1 | 同层纯 DP |
| A | FULL_PLANCOST_DA_V1 | 带内仅距离优势 |
| D | FULL_PLANCOST_DIRECTION_V1 | 带内仅方向 |
| O | ORIGINAL_MRTSP | 配套 Explorer 的原生对照，保留其自身参数及贪心回退 |

P、A、D、J 的规划参数为 distance_weight=1、sensor_range_m=0、gain_exponent=0，候选参数 candidate_gain_exponent 独立。禁用基线回退与旧决策路径。算法节点 planning_horizon=3，Explorer 的兼容参数 8 不改变该上限。正式入口须核对策略和节点实测值。[配置](scripts/e2/e2_pilot_configuration.json)和[参数门禁](scripts/e1/prestart_parameter_gate.py)随提交变化。

## 证据与计划

- Bookstore S0 的 86811–86816 为收益预筛选工程对照。62 次发布中 61 次派发，9 次受数量限制，未观察到因长序列不可行而降层。静态改选无法证明整局收益。
- 拟在 Bookstore、Corridor 各选 3 个起点，2 次重复，5 种方法共 60 局。联合组在消融和系统对照间共享。多起点准入、场景配准和正式预登记尚待完成。旧三方法合同不适用于该计划。
- 优先报告完成率、固定区域覆盖率、探索里程和时间，另报含返航全程。参考[停止事件身份](TAG_CH2_STOP_EVENT_RUN_SESSION_IDENTITY_CONTRACT.md)和[Bookstore 覆盖口径](TAG_CH2_SIMPLE_MAP_COVERAGE_CONTRACT_V1.md)。Bookstore 的 [192.825 m² 分母](TAG_CH2_BOOKSTORE_SIMPLE_INDOOR_ROI_V1.json)不能直接用于 Corridor。

## 来源与部署

[源码审计](TAG_CH2_SOURCE_VERSION_AUDIT.md)区分 Benchmark 子模块 1992202ecbd464828bf6246c4c8128a799530795 和原作者参考仓 0d611801cfe152dbd5000cf0b1936783b8977bde。两者存在启动与兼容代码差异。实验中另记实际 Explorer 提交、部署清单、进程与参数。文档提交不改变历史部署身份。任何执行均应遵守 [AGENTS.md](AGENTS.md) 与[运行指南](TAG_CH2_ROS_RUNTIME_GUIDE.md)。
