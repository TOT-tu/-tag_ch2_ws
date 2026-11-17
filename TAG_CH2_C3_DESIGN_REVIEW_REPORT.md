# TAG_CH2-C3-DESIGN 设计审查报告

状态：`COMPLETE（纯设计交付）`

## 1. 核查范围与证据类型

基准：算法仓库 `02717338cfbd3196f317a840f5ff47c227d69520`，探索器 `37db975e0ec26cba504a194b0d5dad2a22d6d012`。本轮只进行 `STATIC_REVIEW`，未修改生产源码、未构建ROS、未启动Nav2、未执行Action、未生成C3正式矩阵。

已核查C阶段合同V1.1、C1格式、C2技术设计、C2-3报告，以及正式C1 loader、VerifiedC1Problem、Context验证/发布、受控环境、C2-3验证器、ControlledQuery adapter与Probe实际接口。

## 2. 关键技术选择

1. `edge_reference_costs.csv` 是M²合法有向关系的规范主表；数值矩阵和状态矩阵只从主表确定性派生。
2. `(M+1)×(M+1)`矩阵显式保留节点0；结构性无效格用状态矩阵中的 `NOT_APPLICABLE` 表示，不在主表伪造边。
3. `reference_matrix_id` 只哈希problem、Context、schema、排序关系身份、最终状态/L2资格和有效有限代价；attempt、时间、日志和路径位置属于provenance。
4. 严格L3同时要求 relation accounting、实际query coverage和全部有限代价有效；失败边可以保留L2控制资格，但不能以heuristic补值。
5. C3不重写Action生命周期。批调度复用现有 `ControlledPlannerEnvironment`、Probe和 `PlannerActionExecutor`，仅新增通用关系/attempt/停止/持久化层。

## 3. C2-3验证器缺口

当前 `scripts/c2/check_c2_qualification.py` 是C2样本检查器，不是C3正式验证器：

- `EXPECTED` 硬编码run6105的四条边，未从任意M的正式loader生成E；
- 直接读取manifest/CSV且使用Python `assert`，未调用完整C1 loader及source fence；
- 未调用 `validate_context(controlled=True)` 重算Context/H0/参数/实现身份；
- 未逐字段复核relation identity、start/goal/yaw、G、planner和统一代价配置；
- 只复算path polyline length，未复算端点偏差、refined length和reference cost；
- 未完整交叉检查Action终态、失败分类、cleanup、Costmap差分和证据哈希；
- 未实现正式schema、矩阵往返、matrix ID、原子发布或同ID冲突保护；
- 没有系统负例测试或不可变attempt/provenance模型。

C3-1按技术设计第3节补齐；验证器必须返回显式错误码而不是依赖可被 `python -O` 关闭的断言。

## 4. 兼容性与合同审查

C阶段V1.1与本设计没有不可兼容冲突：M²集合、节点语义、C1/Context只读、统一代价、null失败、L1/L2/L3边界和A/B风险口径均可直接延续。无需修改历史合同或C1 schema 1。

本设计具体化但不回写历史合同的内容包括：正式CSV字段、矩阵维度/状态矩阵、matrix ID payload、attempt关联、严格L3三项布尔量和原子发布目录。后续若决定“部分资格包”也作为正式可发布数据，应在C3-1 schema审查时增加明确的dataset status枚举，而不是改写V1.1。

## 5. 静态验收矩阵

| 检查项 | 结果 | 证据 |
|---|---|---|
| 正式schema、字段、类型、单位、缺失规则 | PASS | `TAG_CH2_C3_REFERENCE_DATA_FORMAT_V1.md` |
| M²、矩阵排序、重复/遗漏/对称拒绝 | PASS | 格式第1/4节 |
| 内容身份与provenance分离 | PASS | 格式第5节 |
| L3资格、状态和失败策略 | PASS | 格式第6/7节 |
| 独立验证与负例方案 | PASS | 技术设计第3节 |
| 复用现有C2执行链的批量方案 | PASS | 技术设计第2/4节 |
| C3-1/2/3可执行边界 | PASS | 技术设计第6节 |
| A/B风险与科学边界 | PASS | 两份设计文档末节 |
| 生产代码/ROS未触碰 | PASS | Git差异仅三份Markdown |

## 6. 待ChatGPT审定的问题

1. 严格L3失败时，是否允许原子发布 `REFERENCE_DATA_INCOMPLETE` 诊断包，或只保留运行证据、不进入正式dataset命名空间。
2. Python独立代价复算器采用公式规范实现并与C++黄金fixture交叉验证，还是新增可调用的纯C++验证CLI作为唯一数值实现；推荐后者减少双实现漂移，但C3-1需评估接口成本。
3. 多attempt的正式选择政策：建议默认首个合同有效attempt，且只有预先授权的可重试状态才能产生后续attempt。
4. 正式C3数据的归档位置：普通Git、Git LFS或仓库外论文数据目录；必须保留内容哈希与获取方式。
5. C3-3进入前需确定数据集纳入/排除政策，以及A/B风险口径的论文主方案；不能只挑选全成功问题。

## 7. 开发条件与限制

C3-1具备工程启动条件：现有C2-3四关系样本可作为正例，C1/Context loader和纯代价接口已存在。C3-2/3仍依赖C3-1 schema与验证器先验收；不得并行绕过正式验证层直接批量生产矩阵。

方法学限制保持：C2/C3离线证据不能独立证明历史ROS运行没有未记录外部行为；受控Context不等同原在线地图；参考路径代价不是真实全局最优；L3不等于风险模型或策略效果验证。

## 8. Git交付完整性

本阶段正式入口即三份Markdown设计文档，无代码、配置、测试脚本或外部自编写运行依赖。三份文档均纳入本次显式暂存和提交；未跟踪的大型证据、构建目录或日志不属于本任务。

```text
RUNTIME_DEPENDENCY_GIT_COVERAGE: NOT_APPLICABLE
```

提交与推送信息在Git交付后由最终回复给出。
