# C阶段数据合同 V1.1

状态：设计合同，供 ChatGPT 审查及后续分阶段授权。以 `c50e1049e3edc5b8adf999c3135081d892119a4b` 的 C1 schema 1 为兼容基准。保留 [V1](TAG_CH2_C_STAGE_DATA_CONTRACT_V1.md)，不修改历史报告、C1格式或已发布目录。本文件没有声明 C2/C3/C4 已实现或达到任何新真实验证等级。

## 1. 目标、固定问题与派生环境

目标仍是在受控地图/规划配置下，对固定候选集取得可复核的 **Planning Path Reference Cost（规划路径参考代价）** `C^ref_ij`，不是理论真实最优代价。`C^lower` 仍为现有统一访问代价模型的快速估计。

一个固定问题由地图、候选顺序/坐标/信息收益、冻结机器人、全部有向关系、统一代价与风险配置、声明规划器身份及有效视距组成。实现身份以 C1 `problem_id` 的现有 SHA-256 规则为准，不用 joint_snapshot_id、随机 UUID 或文件路径替代。`source_identity` 保存运行、session/batch、epoch、接收/内容版本、来源 revision、参数指纹等溯源信息；它与语义内容 ID 分开校验。

C1 的 `planner_configuration.json` 是声明配置，并且 `planner_runtime_configuration_status=NOT_VERIFIED`。C1 `problem_manifest.json` 没有V1建议的 `validity_level` 字段；本合同不补写该字段，而由派生 context 的校验报告保存新等级。C1 schema_version 仍为1，七个数据文件、manifest、validation_report 的现有规则全部保持。

一个 C1 问题可派生多个规划环境，以 `reference_context_id` 分别标识；路径参考代价及比较必须绑定到指定 context，不能仅凭 problem_id 混用不同环境的结果。

## 2. 双 Costmap 与受控地图构造

定义 `M_C1^cost` 为 C1 真实冻结状态导出的 raw Costmap；`M_C2^cost=M0^cost` 为 C2 独立 Planner Server 在固定输入上实际构建的 Global Costmap。二者**不能默认相等**。

C2 先严格验证 C1 目录，再从 occupancy_grid.bin 和 occupancy 元数据恢复原始 int8 行主序 OccupancyGrid：保留 -1、宽高、resolution、origin xyz、原 quaternion/yaw、frame、header/map_load_time 的源语义；不用 PGM、插值、阈值替换或当前 SLAM 输入。C1 raw_costmap.bin 只作为原始环境证据和 A 口径风险输入，不写入 C2 master Costmap，也不以它的摘要冒充 H0。

基线方案：独立容器/ROS domain、单一固定地图发布者、独立 Planner Server；Global Costmap 为 Static→Inflation，非 rolling，无 Obstacle、Voxel、SLAM增量、动态传感器或其他清图调用者。推荐保持 C0 已核实的 NavFn/GridBased、use_astar=false、tolerance=.5 m、allow_unknown=true、footprint 与 inflation 配置，但必须通过 C2 实值认证。基线名称是受控构造策略，不表示等同于历史探索环境。

静态 TF 由 C1 冻结机器人 x/y/yaw 与固定的平面 z=0 策略构建，frame 关系明确记录；它不随待查询边移动。每边 start/goal 及 yaw 直接使用 C1 directed_relations.csv，use_start=true，不能以该 TF 查询的实时机器人位姿替代显式起点。保留 footprint_clearing_enabled=false 的基线意图，并验证实值，避免静态 TF 造成额外清格。

源消息仿真时间、受控系统时间及 steady 时间分别保存，不做跨时基年龄相减。推荐先恢复并发布原始地图 header/map_load_time，受控节点使用系统时钟、固定 TF，Action header 使用受控当前时刻；该旧源时间策略能否被当前 Static Layer 正常接受为 `TO_VERIFY_IN_C2`。若不支持，停止并提交显式重发时间策略供审定，不能静默重写源时间。

现有 map adapter 支持平面旋转，而 Nav2 Costmap2D/Static Layer 对旋转的适配尚无本项目真实证据。C2-1 初始支持范围建议限制为解析 yaw=0 且 origin_z=0 的真实 C1 地图；这是新增受控入口的限制，不是既有 map adapter 的拒绝条件。非零 yaw/z 返回 `UNSUPPORTED_MAP_GEOMETRY`。地图加载仍无损保留原 quaternion，不得把旋转清零后继续；未来若采用刚体 frame 变换，须完整映射机器人/候选/端点、记录策略并形成不同 context，另行授权。

## 3. 摘要与 reference_context_id

所有新摘要明确记录算法名/版本，均以 SHA-256 为基础；不能把 `.bin` 文件 SHA 当作带几何的内容身份。

定义 `costmap_content_v1` 的输入对象为：

```text
schema = "costmap_content_v1"
encoding = "uint8-row-major"
frame_id
geometry = {width,height,resolution,origin_x,origin_y,origin_z,
            origin_yaw,quaternion_xyzw}
raw_values_sha256 = SHA256(完整原始栅格字节)
```

对象包含完整内容的摘要及必要几何。`H0=SHA256(canonical_encode(上述对象))`，同时独立保存 raw file SHA、完整二进制及全部时间元数据。map_load_time、update_time、header stamp、接收时间、目录和查询序号不进入内容摘要。恢复判断同时核对完整几何与原始数组，不只依赖服务返回或时间字段。

同一规则分别计算 `c1_original_costmap_hash` 和 `c2_controlled_costmap_hash=H0`。C0 的 JSON 全数组摘要属于历史 `c0_json_array_sha256` 口径；C2 不直接将它与新摘要字符串比较，可从保存的原始数据重算并记录两种口径。

`controlled_occupancy_content_id` 使用同一对象字段集，但 schema为 `occupancy_content_v1`、encoding为 `int8-row-major`，原始值摘要来自已验证的 occupancy_grid.bin；几何/时间分离规则相同。原始地图时间字段仍在溯源文件中完整保存，时间处理方式进入 construction policy，而非重复进入栅格内容摘要。

参考环境身份输入固定为：

```text
context_identity_schema = "tag_ch2_reference_context_v1"
problem_id
controlled_occupancy_content_id
costmap_baseline_hash = H0
planner_runtime_configuration_identity
planner_implementation_identity
map_construction_policy
query_and_restore_policy
```

`reference_context_id=SHA256(canonical_encode(identity_payload))`。源目录、创建时间、PID、domain编号、GID、进程启动时间和实际等待耗时放在审计区，不参与身份。frame、固定 TF 数值、逻辑话题/Action绑定、时间策略、Static/Inflation构造、Footprint、unknown 处理、所有受控覆盖项属于 construction policy；超时、恢复间隔/次数/总期限及 NavFn允许局部操作策略属于 query_and_restore_policy，必须版本化。

canonical_encode 复用 C1 `canonical()` + `encoded()` 的明确规则：UTF-8、键排序、紧凑分隔符、无 Unicode 正规化；有限 binary64 编为大端 hex 标签，±0 规范为+0，数组保留顺序，null 为 JSON null。对象schema区分问题身份和环境身份；不修改 C1 problem_id 算法。u64身份与整型ROS参数采用十进制字符串；尺寸、节点编号等受限数量为整数，禁止 NaN/Infinity。

完整运行参数保存为带 ROS 类型的节点/参数树：planner 与 global_costmap 的所有解析参数（含 Static/Inflation 子参数、默认值和未使用但已声明值），按逻辑角色及参数名排序生成 configuration identity；int64/数组整数以字符串存值，bool/double/string及数组均保留类型。不能只哈希 YAML 文本或 GridBased 名称。没有隐藏的参数排除清单：任何已记录参数变化都使当前 context 失效；重新认证后生成新身份。

implementation identity 至少包含镜像实际ID、Nav2各相关包完整版本、Planner Server可执行文件、NavFn及Costmap/Layer库SHA-256、C2控制器/加载器/结果适配代码版本或内容指纹。命名空间/GID须可定位服务所属进程，但随机domain/GID不影响同内容初始化的身份复现。

配置ID为上述 typed参数对象的canonical编码SHA-256；实现ID为 `{schema:"planner_implementation_v1",image_id,packages,binaries,controller_files}` 的同规则摘要。packages按包名映射版本；binaries和controller_files按逻辑角色或仓库相对路径映射文件SHA-256，实际安装路径另存provenance。construction/query政策均为带schema的显式JSON对象，不使用自然语言段落作为身份输入。逻辑端点在同一受控namespace内固定；实际参数中的字符串（包括路径型参数）不作暗中删改，若它改变则配置ID也改变。新格式验证器拒绝重复JSON键、非有限浮点及缺少必需身份项，并离线重算所有子ID与context_id。

C1 manifest 文件摘要、七个源文件摘要与 source_identity 另存为 provenance binding 并重新核验，不能因 problem_id相同便省略源文件校验。context 身份只描述受控状态，`attempt_id/query_id` 唯一描述一次执行；失败的 attempt 记录不可覆盖成成功。

## 4. H0 建立与每查询合同

建立 H0 的必要条件：C1验证通过、固定 OccupancyGrid已被接收、Planner ACTIVE、实值配置和实现已认证、唯一拥有的地图发布端/Planner/Costmap服务端、无动态写入来源、至少两次间隔读取 GetCostmap 的完整内容与几何相同。读取间隔至少覆盖配置 update周期；总等待有界。两次一致只是一项条件，不能单独证明规划状态隔离。

合同为 `M_ij^before=M0^cost`。每条查询提交前重新检查 context、参数、源/服务唯一性和完整 H0；ROS执行线程在 before_submit 闸门消费本次未过期的核验凭据（无其他操作可插入）。该凭据仅在受控无外部写入来源的实例内有效，不声称 GetCostmap与Goal提交是跨节点原子事务。

NavFn 本次规划内部的已知起点清格允许存在，必须记录实际 NavFn worldToMap起点格、原值、全部后差分及允许原因。不能允许任意变化：非预期格、几何、配置或来源变化将该查询及当前context标为 INVALID。不同起点即使引起不同局部处理，也必须从相同 M0 开始，其解释是共同基准加规划器规定行为，而非查询内部地图从未变化。

仅当 Action已可信终止、执行器明确允许继续、取消清理状态 NOT_REQUIRED/CONFIRMED 时，才能读取后状态并调用发现且归属本实例的 ClearEntireCostmap。服务成功后有界等待两次完整读取均等于 M0，才恢复 BASELINE_READY；末次查询也要执行恢复和确认。服务成功但不等于 M0为 `RESTORE_SERVICE_SUCCESS_BUT_BASELINE_MISMATCH`，不能移动H0。

超时或停止请求后必须持续推进执行器 tick；Cancel响应成功不等于终态确认。SUBMISSION_UNCERTAIN 保留提交事实，不放行。CLEANUP_UNCONFIRMED 时禁止清图或下一条查询；停止并清理拥有的实例，当前尝试无效。重新初始化是显式新attempt，必须再次核验原H0、配置和context身份，不能隐式延长预算、无限重试或覆盖失败证据。

## 5. 数据资格等级

| 等级 | 名称 | 必须证明 / 不可推断 |
|---|---|---|
| L0 | CONFIGURATION_AND_SNAPSHOT_RECORDED | C1 schema1全部文件/身份/关系合法；Nav2内部状态未知 |
| L1 | CONTROLLED_PLANNER_INITIALIZED | 实际固定输入、配置/实现、进程隔离与H0建立；不需要任何Action |
| L2 | CONTROLLED_PER_QUERY_BASELINE_VERIFIED | 对记录覆盖的每条已认可查询，提交前H0、可信清理、后差分受控、恢复确认闭环全部通过；未查询边不获得该资格 |
| L3 | REFERENCE_DATA_VALID | C3/C4 在L2上完成关系身份、成功路径/代价校验及规定覆盖完整性；本轮不宣称已达到 |
| INVALID | REFERENCE_DATA_INVALID | 必要身份、地图、配置、生命周期或恢复资格失败，不可用于有效参考代价 |

V1 的 `PLANNER_MAP_CONSISTENCY_VERIFIED` 不再作为无条件泛称使用；新数据按L1/L2细分，且均不等于 ONLINE_STRICT_MAP_ASSOCIATION_VERIFIED。历史C0证据不追溯升级。OI-01/OI-02保持开放。工程隔离、Action成功、清图成功、重复路径长度中任一单项都不足以给出L3或论文方法有效结论。

## 6. 双 Costmap 比较与风险来源

`map_comparison.json` 必填：两张内容摘要、原始文件摘要、各自几何、frame、comparison_method、costmap_comparison_status。仅 frame、尺寸、resolution、完整原点/旋转在明确数值规则下可对应时，才能逐索引比较；C1占据图与两张Costmap之间也不能默认同几何。不能以重采样后相近冒充逐格相等。

可直接比较时，记录 identical/different cell count及比例、代价值差分分布、unknown(255)迁移、free/inscribed/lethal等分类转移（分类阈值及Nav2版本随报告保存）、每个固定端点邻域及每条走廊内外差分。邻域半径和走廊构造规则要显式记录并使用既有几何/风险接口；差分只作诊断，不放宽currency或规划资格。几何不可对应则 `NOT_COMPARABLE_GEOMETRY`；若未来采用世界坐标对应，记录映射算法/误差/覆盖，不能将近似映射记为完全等价。

风险评价两种口径并存且必须显式标注：

- A `ORIGINAL_FROZEN_INPUT`：风险来自C1原OccupancyGrid与原raw Costmap；路径参考来自C2。保留在线输入含义，必须携带跨环境差异及外推限制。
- B `CONTROLLED_INPUT_VARIANT`：风险来自固定占据图与C2基准Costmap，路径参考也来自同context。用于受控机制分析；这是风险输入变体，不能称原在线方法无变化。

建议 C2保存双地图/比较和两种口径可用性，不在此阶段改变风险算法或生成风险统计。进入D前，C3/C4应先检验B的一致口径，并对A进行环境差异审查；A可作为保留在线方法语义的候选评价，但A/B哪一个作为论文主实验仍待ChatGPT审定。无差异证明前不舍弃C1raw Costmap，不默认等价，不补零风险。

未来 risk_features 必须包含 `problem_id/reference_context_id/risk_input_policy`、占据图/Costmap内容身份、风险配置和实现版本、每边特征及资格。切换风险地图意味着不同实验变体；比较同一口径内的 Random、Risk-only、Sensitivity-only、联合策略时，固定候选、编号、收益、有效视距、统一代价、参考环境/代价、风险输入及查询预算完全相同，只允许查询选择策略变化。

## 7. 有向关系、路径与矩阵

节点0为冻结机器人，候选为1..M。必需集合仍为 `{(0,j)} ∪ {(i,j):i,j∈1..M,i≠j}`，共 M² 条；禁止自环、目标0、无向去重和缺边。默认分别查询 i→j/j→i；只有经公式、规划器及明确数据证据确认后，另行授权对称复用。

每条未来记录必填：problem_id、reference_context_id、query/attempt_id、source/target_node_id、显式requested_start/goal_pose（frame/x/y/yaw）、planner_id与实值配置身份、baseline_hash_before、goal发送/接受/终态/错误码、清理状态、原始Path、point_count、path_length_m、path_start/goal、start/goal_deviation、endpoint_adjustment、refined_length、reference_cost、后地图摘要/差分、restore_status、restored_hashes、query_validity、时间与失败原因。

沿用 `compute_unified_edge_cost()` 和 REQUEST_ENDPOINT_ADJUSTED：`refined_length=start_deviation+path_polyline_length+goal_deviation`，`C(l,G)=wd*max(0,l-rs)/max(1,G)^gamma`。G取C1目标frontier_size代理；不添加已移除起点运动时间项。保留 `C^lower`，不得用它代填缺失 `C^ref`。成功需要正确frame、有限非空路径、原始错误码0、合法端点调整和下界检查；非重合请求须满足现有非退化路径检查，重合请求则沿用既有epsilon端点一致检查，不因节点编号不同就假定空间位置不同。调用现有纯函数，不在脚本另写代价实现。

结果状态区分 NO_VALID_PATH、TIMEOUT、ACTION_FAILED（含reject/abort及原始码）、CANCELED、INVALID_ENDPOINT/INVALID_RESULT、CLEANUP_UNCONFIRMED、BASELINE_MISMATCH、NOT_QUERIED。`unreachable=true`最多表示该配置下规划器报告无有效路径，不证明理论绝对不可达；超时/配置错不能标为不可达。失败/缺失代价用null加状态，不写JSON Infinity。资格错误可以否决Action成功；终态失败但可信清理且基准恢复成功，可在记录失败边后继续下一必要边。

完整覆盖与数值可用性分开：M²行齐全但存在失败边，不等于完整有限参考矩阵。C3/C4输出coverage_complete、all_reference_costs_valid和具体无效边，未定义的下游失败边处理策略不得自行填数。L3整体有效仅授予满足当次数据集资格规则的问题/矩阵；有效单边也须保留自己的L2/路径证据。

## 8. 派生文件、类型与责任

C1 `problem_<id>/` 保持只读，不新增C2文件；派生目录独立暂存验证后发布 `reference_context_<id>/`。以下为待实现格式，不是现有函数接口：

| 文件 / 责任阶段 | 核心内容（类型/单位） | 来源、哈希与缺失规则 |
|---|---|---|
| context_manifest.json / C2-1 | schema、problem/context_id、identity_payload、source_identity、文件摘要、建立资格 | 重算ID；manifest不自哈希；无H0不能发布L1 |
| controlled_occupancy_identity.json / C2-1 | 原始bin SHA、geometry/frame/quaternion、输入内容ID、源/受控时间策略 | 指向已验证C1，必要时只读复制同字节；几何单位m/rad，不得缺失 |
| controlled_costmap.bin / C2-1 | 完整uint8行主序基准，文件长度W×H | GetCostmap实际master；文件SHA及H0分别记录，不允许空文件占位 |
| controlled_costmap_identity.json / C2-1 | 独立geometry、encoding、frame、rawSHA、H0、原始及受控时间 | 不套用C1raw几何，时间审计不进入H0 |
| planner_runtime_configuration.json / C2-1 | 完整带类型实值树、预期/实值比较、配置ID与实现ID | 实际参数服务/二进制；NOT_VERIFIED不能升级L1 |
| map_comparison.json / C2-1 | 双Costmap摘要/geometry/status、可比时各类差分 | 未执行指标用null+NOT_AVAILABLE；不可对应不填伪零差异 |
| baseline_validation.json / C2-1/2 | 基准稳定样本、实例归属、初始等级、验证结论 | 文件含时序，内容身份只取稳定H0和政策 |
| validation_report.json / C2-1/3 | 文件/源哈希/身份/等级检查及失败项 | 独立验证产生，不参与context ID；失败不发布有效context |
| query_audit.jsonl + 原始Path/差分文件 / C2-2/3 | 每次查询、生命周期、前后/恢复、失败与资格 | 追加到独立run/attempt目录，引用不可变context，不改已发布基准 |
| problem_manifest/candidate_pool等 / C1 | 现有schema1不变 | 复用当前loader；C2验证入口不能向源写报告 |
| edge_reference_costs.csv、reference_matrix.csv / C3 | 固定有向边结果、有限代价/状态矩阵 | 仅C3授权后生成；失败不替代，不自动对称 |
| risk_features.csv、总体validation_report / C3/C4 | 风险来源口径/特征、矩阵完整性、策略输入一致性 | 身份关联后才统计；原始缺失保留状态 |

所有正式数据文件记录实际 SHA-256；日志/运行时间/本地路径是provenance，不充当内容身份。u64均无损字符串，长度m、角度rad、duration用整数纳秒字符串或显式秒字段。JSON缺失值用null+状态；CSV沿用V1的空字段+状态列，不写字面量null冒充数字；schema不兼容或缺少必需字段时拒绝。上下游文件用problem_id与context_id交叉校验，不依赖目录名相似。

## 9. 预实验与阶段边界

保留V1的5—10个受控固定问题预实验建议，仅验证流程、可复现性、路径可复核、矩阵完整、风险提取、跨策略同题及调用耗时，不是正式样本量。本轮不执行。

C2-1建立环境且零Action；C2-2验证小规模不同起点及恢复；C2-3优先采用run6105问题 `2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478` 的0→1、0→2、1→2、2→1四边。只生成资格审计，不生成正式参考矩阵或风险统计。C3/C4在独立授权后实现完整参考数据与验证，D阶段再审定公平比较方案。
