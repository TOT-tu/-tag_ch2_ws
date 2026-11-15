# TAG_CH2 C2 受控规划环境技术设计 V1

状态：设计完成，待审定和分别授权实施。本轮未实现本文的 proposed 接口，未运行ROS。配套合同为 [C阶段V1.1](TAG_CH2_C_STAGE_DATA_CONTRACT_V1_1.md)，C1格式仍按 [schema 1](TAG_CH2_C1_FORMAT_V1.md)。源码基准 `c50e1049e3edc5b8adf999c3135081d892119a4b`。

## 1. 架构与职责

推荐“C1只读问题→严格loader→固定OccupancyGrid发布端→独立Nav2 Planner→实际H0→受控单边执行及恢复”。Python负责现有loader包装、固定地图/TF与进程监督；C++负责唯一Action客户端、复用现有执行器、异步Costmap服务及只读结果适配。二者使用同一已验证问题/环境描述，不重建正式候选或在线冻结快照。

运行在独立容器/ROS domain，逻辑namespace建议 `/reference`，不加载探索器、SLAM、NavigateToPose或传感器。固定输入仅来自指定C1目录，源目录只读挂载。每个环境最多一条Action在途；C2只输出环境和资格审计，C3才负责正式矩阵生成。

```text
validate C1 → retain immutable bytes/rows → fixed map + fixed TF
            → Planner configure/activate → runtime params/ownership audit
            → GetCostmap twice → M0/H0 + context_id
            → pre-query fence → existing Action lifecycle → terminal/cleanup
            → full post-map diff → ClearEntireCostmap → two full M0 reads
            → BASELINE_READY or STOP_INVALID
```

## 2. 已核查的接口、缺口与新增边界

| 功能 | 当前实际接口 / 语义 | C2处理 |
|---|---|---|
| C1读取 | `scripts/verification/validate_c1_problem.py::load_problem(directory, check_hashes=True, require_report=True)`；返回dict含 maps/candidates/configuration/relations，并非C++对象 | 复用严格校验；新增包装读取manifest、planner JSON及两份bin并再次核对哈希，保留immutable bytes |
| C1导出 | `export_fixed_problem(...)` 仅写出/校验/发布，没有C++加载API | 不把它当loader；C1导出节点保持不变 |
| 地图适配 | `adapt_occupancy_map()`、`adapt_raw_costmap()`，返回validated grid+metadata；保留yaw与int8/uint8 | 复用来校验重建/接收消息；新增固定消息发布入口，不新增地图算法 |
| 地图发布 | 仓库内未发现C1二进制→固定OccupancyGrid发布器；C0用Nav2 map_server读PGM/YAML | 新增小型只读发布器，直接恢复bin+metadata，无图像中转 |
| B3请求 | `build_planner_query_request(shared_ptr<const JointDecisionSnapshot>,...)`、`build_frozen_planner_query(...)` | C1已保存其输出，C2按已验证CSV选择行；不重写yaw，不假造JointDecisionSnapshot |
| Action | `PlannerActionExecutor::start/tick/request_stop/can_start_next` + `make_rclcpp_planner_action_transport` | 优先复用同一生命周期/transport，增加明确的受控请求分支，见§5 |
| 终态/路径 | `adapt_nav2_action_result()`、`adapt_planner_execution_result()` | 复用Nav2错误映射；后者依赖在线snapshot，受控输入需最小显式适配，不能直接调用冒充B3 |
| 统一代价 | `path_polyline_length()`、`compute_unified_edge_cost()` | 原函数直接使用，既有REQUEST_ENDPOINT_ADJUSTED及下界检查不变 |
| Costmap读取/恢复 | C0实际发现GetCostmap与ClearEntireCostmap；后者调用resetLayers，空响应无成功布尔 | 新增本实例异步service封装；发现类型/节点/进程归属后绑定，不硬编码根namespace |
| 摘要 | C0脚本的full-content+geometry SHA，C1 `canonical/encoded/sha` | 复用规范化规则，正式定义costmap_content_v1；保留C0旧哈希口径标签，不混比 |
| 实例管理 | C0仓库外 `run_closeout.py`：直接二进制、PID/PGID、try/finally、生命周期+有界信号退出 | 最小参数化移植，避免重写完整进程框架；核查实际服务端数量而非含客户端的名称列表 |

### 关键不兼容点

当前 `PlannerActionExecutor::start()` 的请求类型固定为 `PlannerQueryRequest`。虽然start只初步检查非空，但 `on_result()`/Goal拒绝分支调用 `adapt_planner_execution_result()`；该函数严格核对在线JointDecisionSnapshot、候选关系和参数。离线loader没有还原这些在线对象的API。**不能给旧start塞一个空snapshot并借transport能发Goal便认定复用成功**，也不能用合成正式批次或伪造来源版本建立snapshot。

此外 `PlannerActionExecutionResult::action_terminal_confirmed` 由当前完成分支和cleanup推导，并非独立原始rclcpp ResultCode字段。C2必须同时记录实际Goal/Result回调及其分类（成功、拒绝、取消、超时）与执行器输出，不把单个终态布尔当作路径成功。

## 3. C2-1：读取、地图、TF与环境身份

以下接口签名为**建议新增**，不是当前已存在的函数：

```python
def read_c1_problem(path: Path) -> VerifiedC1Problem: ...
def restore_occupancy(problem: VerifiedC1Problem) -> OccupancyGrid: ...
class FixedMapSource(Node): ...        # publish-once transient-local + fixed TF
class ControlledPlannerEnvironment: ...
    def start(self, problem, policy) -> InitializedReferenceContext: ...
    def close(self) -> CleanupAudit: ...
def validate_reference_context(path: Path) -> ContextValidation: ...
```

`VerifiedC1Problem` 包含原目录/文件哈希绑定、manifest与source_identity、完整不可变bin、独立地图元数据、有序候选、冻结机器人、已验证关系行、解析cost/risk配置及声明planner配置。创建只能通过现有loader后再次核验实际读入字节，不能允许调用方写入 VERIFIED标志。载入后使用内存内容，不在每边重新读取“最新”文件或ROS地图。

### 无损地图/时间/TF

恢复原OccupancyGrid的所有已保存字段，int8按有符号单字节解码，绝不将255作为合法occupancy正值；0xff恢复为-1。比对 W×H、每个原字节、geometry、frame、quaternion。实际发布为RELIABLE/TRANSIENT_LOCAL、depth=1，保持一个存活发布端，无增量发布者。若要重复发布，仅同一不可变内容，次数必须有界并记录。

map frame沿用C1，受控robot_base_frame建议独立名称 `c2_reference_base`，固定TF为C1机器人 `(x,y,yaw)`、受控planar z=0，不从TF读取新位姿，不随查询边变换。C1没有结构化导出原robot_base_frame字段，不能声称已经还原原物理TF链；新frame名称、z政策、footprint与StaticLayer的footprint_clearing设置进入context。

源header/map_load时间保持，受控ROS时钟use_sim_time=false，steady用于期限；不向当前墙钟套用C1原MapSnapshotStore的新鲜度门槛。Action用受控当前stamp；静态TF是无时间变化的变换。原时间策略是否可直接被Static Layer接受、Nav2对origin旋转/z的行为均标 `TO_VERIFY_IN_C2`。C2-1初始仅接纳解析yaw=0且origin_z=0的geometry，仍保留原quaternion，不能“修正”为零、重采样或换地图。此受控支持限制不改变现有map adapter。遇到时间不兼容停止设计审查，不静默重发时间。

### 启动、实值认证与实例隔离

推荐直接启动拥有的Nav2 planner_server二进制并传入专用YAML，不启动benchmark或SLAM。configure后查询实际参数，核对planner_plugins及每个plugin类型、NavFn tolerance/use_astar/allow_unknown/use_final_approach_orientation、expected_planner_frequency、costmap_update_timeout；核对global_frame/base_frame、geometry、Static/Inflation类型与顺序、unknown、footprint/padding、clearing、rolling、filters、map_topic、subscribe_to_updates、频率、use_sim_time和全部解析默认值。

候选基线沿用 C0：GridBased/NavfnPlanner、Dijkstra、.5m容差、allow_unknown=true；footprint `[[.22,.19],[.22,-.19],[-.22,-.19],[-.22,.19]]`、padding=.01m；global inflation_radius=.7m、cost_scaling_factor=3.0，track_unknown_space=true。它们是C2待验证配置，不代表C1声明包含这些Nav2实值。只有实际dump匹配才认证；禁止根据名字推定插件。

隔离检查包括唯一固定地图发布端的GID/类型/QoS/本轮PID、唯一Planner进程与Action服务端、唯一GetCostmap/Clear服务端及所属Costmap节点。源topic可用 `/reference/map`，Action预期 `/reference/compute_path_to_pose`，Get/Clear服务按发现结果绑定，具体namespace下名称为 `TO_VERIFY_IN_C2`。同一容器内进程表与ROS图联合核查，内部TF listener允许但必须归属本实例；无Explorer/SLAM/scan输入，runtime参数事件监测不允许外部写入。

初始H0需在ACTIVE后两次完整读取稳定，间隔至少1个已认证update周期、总期限有界。保存完整GetCostmap metadata/data及typed runtime参数/实现哈希；不要用C1raw_costmap当M0。应用§4的版本化摘要，构建并离线校验context后原子只读发布。随机domain/PID/GID是审计信息；固定TF、构造、逻辑绑定、时钟与超时政策进入身份。

所有退出路径共用清理：查询若存在先由原执行器停止/推进到终态或有界UNCONFIRMED；再按实际生命周期状态关闭Planner；对本轮记录的进程组TERM→有界等待→必要KILL→wait，组长退出也检查组内进程；最后检查地图发布者、实际服务端、Action服务端及本轮PID无残留。不能用不限定目标的pkill。C2-1自身零Action。

## 4. 上下文数据和双地图比较

H0/context_id精确定义采用V1.1 §3，代码拟放 `tag_ch2_reference_context.py/.hpp/.cpp`：完整bin文件hash加frame/geometry的canonical对象，时间另存；runtime所有参数保留ROS类型并参与配置身份，库/二进制/镜像/控制器代码参与实现身份。

从C1原raw与C2实际M0分别生成同一种content hash，保存 `c1_original_costmap_hash`、`c2_controlled_costmap_hash`、两份geometry。初始直接索引比较要求规范化geometry/frame完全相同；浮点容差等价只有在明确验证单元中心世界坐标对应并记录规则后才允许，不能用一个任意epsilon掩盖换网格。不同geometry默认NOT_COMPARABLE_GEOMETRY，不能填差分0；这不妨碍相对于自身H0建立L1/L2，但阻断对A口径环境等价的推断。

相同几何下输出全局差异、差分分布、未知/障碍分类转移、每端点邻域和所有M²走廊内外差分。复用现有grid geometry、corridor、cost/occupancy feature接口；比较只诊断，不改变在线currency或筛选候选。A/B风险政策按V1.1 §6保存，C2不计算正式风险统计，不替论文选择主实验地图。

派生目录布局：

```text
reference_context_<context_id>/       # 只读基准，与C1目录分开
  context_manifest.json
  controlled_occupancy_identity.json
  controlled_costmap.bin
  controlled_costmap_identity.json
  planner_runtime_configuration.json
  map_comparison.json
  baseline_validation.json
  validation_report.json
qualification_run_<attempt_id>/       # 可追加，引用两个内容ID
  query_audit.jsonl
  paths/  map_diffs/  cleanup_audit.json
```

C2不创建 reference_matrix.csv。失败环境保留在明显的 failed-attempt 目录，不能用有效context前缀假装L1。context数据文件逐一hash，manifest不自哈希，验证报告/运行审计不进入context_id。初始化/恢复改变H0、实际参数或构造政策时，原context停止；只有明确审定的另一方案可建立新context，不能自动换H0逃避失败。

## 5. C2-2：复用执行器的最小显式适配

建议新增受控类型（签名为设计提案）：

```cpp
struct ControlledEdgeRequest {
  std::string problem_id, reference_context_id, baseline_hash;
  Edge edge;
  PlannerPose start, goal;       // 直接复制已验证C1行
  std::string action_name, planner_id;
  bool use_start;               // 当前C2要求true，否则明确拒绝
  double target_information_gain;
  UnifiedCostConfig unified_cost;
};
ControlledEdgeRequest make_controlled_edge_request(
  const VerifiedC1ProblemHandle &, const InitializedContext &, Edge);

// 拟向原执行器添加命名清楚的受控重载，旧start接口及行为保留。
PlannerActionStartResult PlannerActionExecutor::start_controlled(
  uint64_t query_id, std::shared_ptr<const ControlledEdgeRequest>, Clock::time_point);

class ControlledQuerySession { /* proposed */
  SubmitResult request_edge(Edge);
  void tick(SteadyTimePoint);   // 编排读取/Action/恢复，不复制取消状态机
  void stop(SteadyTimePoint);
};
```

VerifiedC1ProblemHandle 是新加载包装产生的本地只读描述，不是已有的JointDecisionSnapshot。C++入口需核验它的C1文件绑定和descriptor哈希，选边只能引用原行；不得重新筛选、排序候选、求yaw或填写虚构source identity。

**建议实现缝隙**：在原执行器增加显式 `ONLINE_FROZEN/CONTROLLED_REFERENCE` 请求来源与结果验证策略。transport可继续使用内部只携带start/goal/planner/action/use_start的几何carrier，从现有 `make_compute_path_goal()` 生成Goal；这个carrier不作为合法B3请求对外暴露，不填假版本/批次，不向在线结果路径传递空snapshot。成功路径的纯frame/几何/端点调整/统一代价校验可最小提取共用；online分支仍首先执行现有严格snapshot身份检查，controlled分支以验证过的C1行+context/H0身份为前置证据。

受控完成事件应带 typed controlled identity 与原始PlannerExecutionResult；不得伪造 PlannerQueryResult 的在线身份、B3_CURRENT/Admission或当前地图资格。实际改法和差异在C2-2编码前核对为 `TO_VERIFY_IN_C2`；若不能在小范围内保留旧语义，应先提交接口审查，不能退而给旧start传空snapshot。最低预计修改原executor hpp/cpp，以及必要的纯结果校验接缝；不修改DecisionOracle、Admission、DP、选边预算或重冻结。

所有start/tick/stop及ROS回调在同一个SingleThreadedExecutor（或等价互斥回调组）串行执行；当前Executor的owner回调不是通用并发API。仅hash/文件I/O允许工作线程，结果回到ROS状态机后再改变状态。每实例只创建一个planner client，不并行启动另一个Python Action客户端。

### 服务封装与提交门禁

新增 `ControlledCostmapClient::read()` / `clear_entirely()` 为异步、有界调用，读取后保留完整消息；客户端超时绝不意味着服务未执行。若恢复服务超时、几何变化或源不唯一，停止并使实例无效。获取服务名称时检查类型与**服务端数量**，不把参数客户端名称判为服务端残留。

before_submit回调只能快速消费预先取得的 `BaselinePermit{context_id,H0,param_fingerprint,instance_id,sequence}`；不在回调中阻塞等待service。受控源与配置隔离、单线程无在途操作使permit期间无许可写入者；若参数事件、进程/服务变化或其他清图发生，撤销permit。每边新读完整H0，不重复使用上一边permit。实际调用序列及steady时刻记入审计，不宣称分布式原子快照。

## 6. 状态与主要失败路径

| 状态 | 进入/退出条件 | 失败动作 |
|---|---|---|
| LOAD_C1 | strict loader、所有文件绑定及只读内存就绪 | 拒绝启动，不创建有效context |
| START_PLANNER | 唯一map/TF、配置configure→activate | 有界清理拥有进程，记录失败 |
| WAIT_COSTMAP_STABLE | 实值与实现核验、两次完整读取一致 | 不建立H0，禁止Action |
| BASELINE_READY | L1有效、上次可信终止且恢复完成 | 任一身份/配置变化则STOP_INVALID |
| VERIFY_BEFORE | 本次实际Costmap=M0，签发一次permit | BASELINE_MISMATCH，无提交 |
| QUERY | 复用Executor WAITING/GOAL_PENDING/ACTIVE | 超时/stop转原CLEANUP；继续tick，不清图 |
| ACTION_TERMINAL | 原始终态/拒绝分类+Executor清理确认 | UNCONFIRMED直接STOP_INVALID |
| POST_MAP_CHECK | 获取后map，差分只允许已识别NavFn起点清格 | 非预期变化否决本次资格并停止 |
| RESTORE_BASELINE | 唯一Clear服务完成后，两次M0读取匹配 | 超时/不匹配停止，不能放行 |
| STOP_INVALID | 所有permit失效，数据query_validity无效 | 有界结束owned实例，保留全部原始失败 |

成功、NO_VALID_PATH、可信reject/abort、CANCELED分别记录；有可信终态且清理确认才允许恢复，恢复成功可记录失败边后处理下一必要边。TIMEOUT即使迟到成功也仍是超时，不提升参考代价；取消确认不是终态。SUBMISSION_UNCERTAIN保守占用提交事实，不能退还或立即发下一边。CLEANUP_UNCONFIRMED不可通过Clear服务或强制清空active“修复”。服务端不可用且确认未提交时可零提交结束，但不得写假路径。

后差分预测使用实际NavFn worldToMap，不能直接用常规Costmap floor。C0定位为round((world-origin)/resolution)，仍要核对C2安装实现及二进制；允许集合是预测起点格到FREE_SPACE的本次已知处理（或无变化），不是“所有局部变化”。不直接调用clearRobotCell，不人工改master数组。恢复依赖实际Static/Inflation重建，经完整比较确认。

## 7. 分阶段文件、测试和Git范围

以下均为**计划**；本轮状态不是这些未来测试的PASS。

### C2-1 固定读取与环境（零Action）

建议新增 `scripts/c2/c1_problem_reader.py`、`fixed_map_source.py`、`planner_environment.py`、`reference_context.py`、`scripts/verification/validate_c2_context.py`，以及专用controlled planner YAML/Launch和相关小型测试；若放入ROS包只作新target/install/依赖注册。复用C0进程管理与摘要政策，不复制整个benchmark。

| 计划测试 | 内容 | 方式/验收 |
|---|---|---|
| E1 | C1损坏、未知schema、缺revision、加载期间文件变化拒绝 | 确定性，源文件不改 |
| E2 | bin→OccupancyGrid字节、-1、独立geometry/时间恢复 | 确定性，逐字段相同 |
| E3 | 原机器人TF、非零yaw/不支持geometry显式拒绝 | 单测+ROS接口检查 |
| E4 | 实值与期望不符、plugin/Layer错、重复发布者阻断 | 确定性fixture+最小ROS |
| E5 | 两次读稳定、H0/contextID重复一致；内容/配置变化改变ID | 确定性，严格解析 |
| E6 | 单源正常/异常退出完整清理，参数客户端不误判残留 | 实际隔离ROS，零Action |
| E7 | run6105真实C1输入建立L1，保存实际完整Costmap和双图比较 | 实际ROS，ComputePathToPose提交=0 |

Git仅加载/环境新工具、必要配置/注册、测试和报告；不改C1schema、已发布目录或执行器。若E7时间/geometry不支持，保留具体拒绝证据后审查，不自行换输入。预期参考context格式必须通过新离线验证器。

### C2-2 查询基准控制

建议新增 `tag_ch2_controlled_query.hpp/.cpp`、`tag_ch2_controlled_query_probe.cpp`、`tag_ch2_controlled_costmap_client.hpp/.cpp`、受控请求/结果类型和测试；最小修改 `tag_ch2_planner_action_executor.hpp/.cpp` 的显式请求分支，必要时提取 `tag_ch2_planner_query_contract` 的纯路径验证helper。修改CMake/Launch限新入口注册；旧B3语义必须回归等价。

| 计划测试 | 内容 | 方式/验收 |
|---|---|---|
| Q1 | C1已验证关系→受控请求，端点/yaw/G/配置严格相同 | 单测，不伪造snapshot |
| Q2 | 无H0/参数变更/重复服务/实例变化before_submit阻断 | FakeTransport，提交0 |
| Q3 | 成功/无路径/失败终态→后差分→恢复→双次M0→下一边 | 确定性事件队列，单在途 |
| Q4 | timeout、迟到Goal/Result、取消只响应无终态 | 复用生命周期fixture，无不安全清图/放行 |
| Q5 | SUBMISSION_UNCERTAIN及CLEANUP_UNCONFIRMED | 保留事实、持续tick、有界停止 |
| Q6 | Clear返回但地图不恢复、仅一次匹配、geometry变更 | 全部阻断，不重定义H0 |
| Q7 | 受控/B3请求来源隔离及共同纯代价验证 | 旧planner_query_contract/executor/admission必要回归 |
| Q8 | run6105至少两条不同起点关系（建议0→1、1→2）真实终态及恢复 | 实际ROS小规模，所有前hash=H0 |

若不同起点请求获得可信NO_VALID_PATH，仍记录安全闭环，但不标路径代价验证成功；成功路径处理分支需至少一个真实成功样本，否则该能力NOT_VERIFIED，不能移动候选制造成功。恢复失败停止，不默认改成每边重启。测试断言NDEBUG未定义，按范围执行Debug/CTest，可新增最小门禁，不改通用框架。

### C2-3 真实C1最小闭环

优先problem `2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478`（run6105，M=2），按实际已验证CSV测试0→1、0→2、1→2、2→1。主计划4次Action；若仅需最小重复性诊断，额外最多2次且预先说明原因。所有请求沿用原坐标/yaw/容差；失败日志不删除，不换位置/地图/插件。

建议新增小型 `scripts/c2/run_c2_qualification.py` 与 `check_c2_qualification.py`（复用前两阶段接口），仅在确需时注册资格启动配置；本阶段原则上不改生产算法或已冻结C2接口。

| 计划测试 | 内容 | 验收 |
|---|---|---|
| R1 | 验证问题ID、C1全部源文件与加载前后哈希 | 原目录字节不变 |
| R2 | 4个真实有向关系身份/端点与CSV一致 | 不缺边、不去重、无目标0 |
| R3 | 每次H0、runtime配置/实现、唯一来源证据 | 符合L1/每边L2条件 |
| R4 | 原始Action/错误码/Path/代价及恢复证据 | 成功路径才有有效cost，失败不填启发式 |
| R5 | 只读双Costmap比较/风险来源标注 | 无数据环境混淆，A/B未获论文主方案资格 |
| R6 | 追加审计可离线重算context及查询资格，安全关闭 | 无未确认Action放行或残留 |

完整安全流程且全部必要资格检查通过，才报告C2环境/基准控制验收通过；路径失败边仍保持失败，不把“4行记录齐”解释为4个有效参考代价。若安全门禁触发致后续NOT_QUERIED，则报告部分验证并停止。此阶段即使M²恰好只有4边，也只输出 `C2_QUALIFICATION_SAMPLE`，不授予L3、不写C3正式矩阵。

## 8. 工程证据、科学边界和待审定项

C0证明特定测试地图/NavFn配置下可出现起点清格，并能用既有Clear服务恢复完整基准；未在C1地图上验证，不能直接复用其H0。C1证明完整固定问题可导出/重载及零Action，不证明其raw Costmap是Nav2内部规划状态。C2工程证据将支持指定context每查询同基准；不证明规划器全局最优、A口径风险外推有效、或不同策略性能差异。

建议保留A输入并保存B受控变体的必要来源，先进行双Costmap差异审查，再由ChatGPT审定D主实验口径和差异接受标准。不预设差异比例阈值，也不为获取成功样本修改风险、currency、DP、端点或规划器规则。

必须在后续核实/审定：受控请求接缝最小实现与旧B3回归范围；原地图时间策略与旋转支持；实际namespace下服务/内部master归属；C1地图上的恢复稳定期限；A/B主实验与环境差异准入标准。它们不是本轮已验证能力。C2-1/2/3分别交付后等待审查，不自动串行启动后续阶段。
