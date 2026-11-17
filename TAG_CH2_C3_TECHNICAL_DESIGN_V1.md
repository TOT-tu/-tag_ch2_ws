# TAG_CH2 C3 技术设计 V1

状态：设计基线。C3尚未实现、未运行Nav2、未生成正式参考矩阵。

## 1. 总体架构

```text
C1 VerifiedC1Problem（只读）
        │ official loader / source fence
        ▼
C2 reference_context（只读L1）
        │ validate_context(controlled=True)
        ▼
C3 Batch Coordinator
  关系集合/attempt/停止策略/追加审计
        │ 每边复用 ControlledPlannerEnvironment
        │ + tag_ch2_controlled_query_probe
        ▼
PlannerActionExecutor / Nav2 / H0恢复（既有单在途生命周期）
        │ 不可变attempt证据
        ▼
C3 Independent Validator
  C1 + Context + 关系 + Action + 路径/代价 + 矩阵
        │ PASS才允许发布
        ▼
Atomic Dataset Publisher
  edge_reference_costs.csv → 两个确定性矩阵 → manifest
```

职责边界：Batch Coordinator只串行选择C1已有关系、分配attempt并处理停止；不复制Action取消状态机、不重算候选、不改变H0。Probe继续负责每查询最终提交门禁、Action执行、Costmap差分与恢复。Independent Validator不信任生成器输出的派生数值，独立加载源和证据复算。Publisher只接受已验证内存模型。

## 2. 当前接口核查与复用

已存在且可复用：

- `validate_c1_problem.load_problem()`：严格校验C1七个文件、M²关系、端点/yaw/收益/heuristic、problem ID；`VerifiedC1Problem`增加运行前后source fence。
- `reference_context.validate_context(..., controlled=True)`：重算内容、参数/实现/context ID、H0稳定性与实例证据。
- `ControlledPlannerEnvironment.run_controlled_query()`：每边重验Context、完整参数和ROS图，生成绑定关系的请求。
- `PlannerActionExecutor::start_controlled()` 与 `tag_ch2_controlled_query_probe`：显式受控请求、单客户端/单在途、可信终态、Costmap变化分类、双读恢复。
- `adapt_controlled_execution_result()`：调用现有 `compute_unified_edge_cost()`，验证frame、非退化路径、端点调整和lower bound。

当前不存在而C3必须新增：通用M²批调度器；稳定的attempt schema/追加索引；正式C3 loader/validator；数据模型与确定性CSV生成器；矩阵ID/manifest；原子发布器；负例fixture。不得假设现有 `check_c2_qualification.py` 已承担这些职责。

## 3. 独立验证器

建议入口：

```text
scripts/c3/reference_data.py          # typed loader/model/canonical writer
scripts/verification/validate_c3_reference.py
scripts/c3/build_reference_dataset.py # 验证后派生/发布
```

验证流水线：

1. 调用正式C1 loader并在结束时执行source fence，拒绝损坏、schema错和运行中变化。
2. 调用 `validate_context(controlled=True)`，核对problem/context/H0、参数与实现身份；不从attempt复制这些结论。
3. 由C1候选数生成通用E和M²；逐行复核关系编号、`relation_identity`、start/goal x/y/yaw、frame、G、heuristic、planner/use_start和统一代价参数。
4. 按attempt索引加载审计及哈希，检查提交、Goal接受、原始终态/错误码、取消/cleanup、`query_validity`、查询前H0、后变化分类和两次恢复。失败attempt同样保留并验证状态一致性。
5. 成功边从 `path_xy_polyline` 独立复算折线长度；从C1请求端点复算首尾偏差与 `refined_length`；调用与C++定义一致的共享规范实现复算统一代价。C3-1可实现Python规范复算器，但公式和容差必须逐项对照 `compute_unified_edge_cost()`，并用C++黄金fixture交叉验证，不能另创公式。
6. 生成规范化M²主边模型，检查重复、遗漏、错误对称复用、多个成功attempt的选择规则和所有未选attempt的provenance。
7. 从主模型确定性生成数值/状态矩阵，再反向核对主表、矩阵与ID。
8. 验证所有文件SHA、manifest、provenance和资格计数。任一非法数据禁止发布有效矩阵。

浮点比较：读取C1 binary64原值；长度与代价以绝对+相对容差比较，建议 `abs<=1e-9 + 1e-9*max(1,|expected|)`，最终值仍保存17位有效数字。容差是验证规则，不参与ID前的模糊量化；语义ID使用实际验证后数值。

### 3.1 负例测试

每个fixture复制到临时目录，修改后必须返回非零且不生成正式发布目录：

| 负例 | 必须触发的拒绝 |
|---|---|
| 修改路径点或保存代价 | 折线/端点/统一代价不一致 |
| 修改target gain | C1关系绑定不一致 |
| 修改start/goal或yaw | relation identity/端点合同不一致 |
| 删除一条关系 | M² accounting不完整；严格L3拒绝 |
| 复制一条关系 | duplicate edge/attempt绑定拒绝 |
| 修改Context ID | context binding拒绝 |
| 删除恢复证据 | L2证据不完整 |
| 把失败改成SUCCESS | Action终态、Path和状态交叉验证失败 |
| 在失败/NOT_APPLICABLE矩阵格填数 | 矩阵反向核对失败 |

另测重复JSON key、NaN/Infinity、错误排序、转置矩阵、同ID不同内容、发布目标已存在。离线验证只能证明保存证据满足合同；不能仅凭审计文件独立证明历史运行时不存在未记录外部行为，该限制写入validation report。

## 4. M²批量查询

Coordinator从正式loader取得有序E，不接受手写边列表。一个批次只使用一个Context/H0和一个受控Planner实例；每条边创建不可复用 `attempt_id`（建议由 `batch_id + relation_identity + monotonic_sequence` 的provenance标识组成，不进入矩阵语义ID）。顺序默认 `(source,target)` 升序。

每边状态机：

```text
VERIFY_SOURCE_AND_CONTEXT
→ VERIFY_BEFORE / consume one permit
→ start_controlled / executor tick
→ TRUSTED_ACTION_TERMINAL
→ POST_MAP_CLASSIFICATION
→ CLEAR_AND_DOUBLE_H0_RESTORE
→ APPEND_ATTEMPT_AND_EDGE_STATUS
→ next edge
```

每次保存requested pose、关系身份、Planner/config/implementation、H0、Action、path XY、Costmap差分、恢复hash和时间。文件先写attempt私有staging并fsync，再原子发布attempt目录，随后只追加批次索引；后一次不得覆盖前一次。

可信 `NO_VALID_PATH`/明确失败在Action终态可信、变化合法、恢复通过时可记录并继续；其cost为null。`SUBMISSION_UNCERTAIN`、`CLEANUP_UNCONFIRMED`、非预期Costmap变化、H0/配置/实例变化或恢复失败属于安全阻断：当前边无效，后续合法边均写 `NOT_QUERIED` 及阻断原因，关闭拥有的Planner。

默认不重试。只有阶段指令显式授权且给出可重试状态、最大次数和选择政策时，才创建新attempt；原失败记录保留，不能挑选成功结果掩盖失败。相同配置的重复诊断不改变主结果，除非预先定义的确定性选择规则（例如首个合同有效attempt）允许。运行统计记录Action提交数、各终态、累计规划时间/墙钟时间、Clear次数和失败数。

Python外层期限必须大于C++ server/query/cleanup及服务恢复总期限；超时强杀记录无效、禁止Clear与下一边。所有Action生命周期仍由现有执行器管理，不新增Python Action客户端，不自动复用反向代价。

## 5. 数据发布与失败策略

正式发布以主边模型为单一来源：先验证源、attempt与状态，再生成 `edge_reference_costs.csv`，再由它生成两个矩阵和identity object。严格L3失败时仍可发布带 `REFERENCE_DATA_INCOMPLETE` 的部分资格包用于诊断，但不能命名或宣称有效完整参考矩阵；是否保留此类正式诊断包由C3-3任务明确授权。

同一ID重复发布时，只有所有正式文件和源/provenance绑定完全一致才返回existing；否则拒绝覆盖。运行时间和原始日志在provenance，不改变语义ID。C1问题和C2 Context始终只读，不向其目录写C3报告。

## 6. C3-1 / C3-2 / C3-3

### C3-1：schema、独立验证器与确定性导出（不运行ROS）

- 预计文件：`scripts/c3/reference_data.py`、`scripts/c3/build_reference_dataset.py`、`scripts/verification/validate_c3_reference.py`、负例fixtures/测试、CMake/阶段门禁（仅必要时）、格式实现报告。
- 复用：C1 loader/canonical编码、C2 `validate_context`、C2-3四关系样本、统一代价合同。
- 新增：typed schema 1、relation/attempt loader、独立复算器、ID、CSV/矩阵与原子发布。
- 测试：C2-3正例；第3.1节全部负例；相同语义ID稳定、不同内容ID变化、矩阵往返。
- 验收：不启动ROS；正例可生成临时 `C2_SAMPLE_DERIVED` 数据但不得冒充C3正式矩阵；负例全部拒绝。
- Git边界：验证/生成代码、测试、小fixture、schema/报告；不提交大型C2证据。
- 未验证前提：Python复算与C++纯函数逐位/容差一致性；C2样本字段是否足以覆盖所有失败状态。

### C3-2：通用M²批调度与安全状态管理

- 预计文件：`scripts/c3/run_c3_batch.py`、batch/attempt schema、对 `planner_environment.py` 的最小复用接缝、调度测试、阶段门禁与报告。
- 复用：现有Planner启动、Probe、Executor、每边H0/恢复；不改在线DP/Admission。
- 新增：通用E生成、attempt原子持久化、停止/NOT_QUERIED补记、统计和显式重试政策。
- 测试：合成调度成功/可信失败继续/安全失败停止/中断恢复/重复关系拒绝；最小真实测试验证至少两条不同起点边和停止清理。
- 验收：提交数与attempt一致；阻断后零新增Action；所有M²边均有记录状态；运行依赖入Git。
- Git边界：批量调度及测试、最小必要C2接缝、配置/报告；不生成正式矩阵。
- 未验证前提：较大M时运行期限、磁盘量与Nav2长期稳定性。

### C3-3：正式数据生成与L3验收

- 运行run6105固定问题作为优先首个数据集；重新建立与当前实现绑定的新Context，不能复用旧二进制身份。
- 执行全部M²有向边，保留全部attempt；调用C3-1验证器与publisher生成正式文件。
- 测试/验收：C1/Context、M²、Action/L2、复算、矩阵往返、文件哈希、原子发布全部PASS；严格三项资格布尔值与状态计数准确。
- Git边界：生产所需配置/清单/小型manifest与阶段报告；大型路径/ROS证据和正式数据按论文数据管理政策保存并记录获取方式。
- 未验证前提：样本选择和排除政策、正式数据是否纳入Git/LFS/外部归档、A/B风险主口径。

## 7. 科学边界与数据集选择

C3只给出指定受控Context下的Planning Path Reference Cost，不是理论最短路真值。必须同时保留 A `ORIGINAL_FROZEN_INPUT` 和 B `CONTROLLED_INPUT_VARIANT` 的地图身份与比较；不得默认等价或修改风险公式。L3不证明在线风险模型、查询策略优势或跨环境外推。

数据集选择日志应列出所有尝试问题及纳入/排除原因。不能只公布全部路径成功的场景；NO_VALID_PATH、TIMEOUT和安全阻断必须保留并纳入覆盖统计。进入D前由ChatGPT审定论文主风险口径、环境差异准入与不完整矩阵的下游政策。
