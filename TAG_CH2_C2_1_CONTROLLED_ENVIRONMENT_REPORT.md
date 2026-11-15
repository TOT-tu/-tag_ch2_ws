# TAG_CH2-C2-1：受控规划环境与L1认证报告

工程验收：**PASS，最高资格L1：CONTROLLED_PLANNER_INITIALIZED**。E1—E7全部实际通过；ComputePathToPose提交=0、NavigateToPose提交=0、清图调用=0。正式Git提交/推送后的完整SHA及双仓状态在最终交付回复核对。本轮没有修改在线算法、C1格式、ActionExecutor、Nav2或探索器，不授予L2/L3。

## 1. 开发身份及证据位置

算法main基准 `1f5084cb734283f54a945b0eb70f9a50aa1e8093`；探索器tag-ch2-dev保持 `37db975e0ec26cba504a194b0d5dad2a22d6d012`。开始时两个仓库本地/远程一致，工作区干净；执行期间使用当前未提交代码的只读挂载，不能将基准HEAD单独视为实际实现身份。

镜像 `autonomous-exploration-benchmark:jazzy-harmonic`，实际ID `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`；ROS Jazzy，nav2_planner/nav2_navfn_planner/nav2_costmap_2d/nav2_msgs均为1.3.13。正式环境为新建network-none容器、domain184、系统时间；只读挂载算法仓库 `/algorithm`、C1输入 `/problem`，输出 `/evidence`。没有启动bookstore、SLAM或探索器，不依赖镜像内旧TAG_CH2 overlay。

全部原始证据位于 `/home/robot/TAG_CH2_C2_1_VERIFY_20261115`，下文路径均相对该目录：

| 路径 | 内容/资格 |
|---|---|
| normal/ | 首次启动的真实失败与清理证据，不计成功 |
| normal_retry01/ | 修正空数组配置后的首次L1及正常清理 |
| exception/ | 实际第二地图发布端被拒绝及finally清理，零Action |
| debug_gate/ | 初版确定性测试及Debug门禁PASS，保留历史时点 |
| validator_identity_gap.log | 提交前损坏样本发现的顶层problem_id检查缺口 |
| normal_final/ | 补强验证器后的当前生产源码L1与正常清理，最终采用 |
| debug_gate_final/ | 当前源码最终Debug构建、CTest/JUnit、E1—E5与指纹 |
| real_cases_final.json | 当前context、E4实际重复源、E6/E7和实现文件绑定的交叉检查PASS |
| debug_assertion_check.json | 三包实际编译参数均为Debug、NDEBUG未定义 |
| zero_operation_source_check.json | 正式ROS运行源文件无Action客户端/Goal发送/清图调用 |

## 2. 新增/修改文件与正式依赖

以下为本轮应纳入Git的完整文件清单；提交前逐项用Git索引核验，无正式运行依赖仅留在仓库外。

| 路径 | 新增/修改 | 职责 |
|---|---|---|
| scripts/c2/c1_problem_reader.py | 新增 | 严格C1包装、不可变数据、加载/运行文件fence |
| scripts/c2/fixed_map_source.py | 新增 | ROS消息无损回读、固定地图/TF发布 |
| scripts/c2/controlled_planner.yaml | 新增 | 专用Static/Inflation配置 |
| scripts/c2/planner_environment.py | 新增 | 直接进程启动、实值参数、归属/H0采集及清理 |
| scripts/c2/reference_context.py | 新增 | typed参数、内容/环境ID、差分、独立验证及原子发布 |
| scripts/c2/run_c2_1.sh | 新增 | 镜像ID核查、只读源码/输入挂载、隔离运行入口 |
| scripts/c2/test_controlled_environment.py | 新增 | E1—E5，使用现有C1生产writer fixture |
| scripts/c2/check_c2_1_runs.py | 新增 | 实际正常/异常运行与当前实现交叉验证 |
| scripts/verification/validate_c2_context.py | 新增 | 无ROS依赖的context校验CLI |
| scripts/verification/stages/c2_1_controlled_environment.json | 新增 | 当前E1—E5及C1/地图回归的自动化门禁 |
| src/tag_ch2_ros_adapter/CMakeLists.txt | 修改 | 仅新增Python CTest及生产fixture依赖，4行 |
| TAG_CH2_C2_1_USAGE.md | 新增 | 最小复现、证据边界及C2-2接续说明 |
| 本报告 | 新增 | 工程证据、测试矩阵、范围和交付 |

正式运行还复用已跟踪且未修改的 `scripts/verification/validate_c1_problem.py`；Debug/测试复用既有门禁、C1 writer、map_snapshot/joint_snapshot测试。上述代码、配置、测试、门禁及运行说明都纳入本阶段Git交付，而非仅提交报告。容器内源码就是只读挂载的这些文件，当前controller内容SHA另在context实现身份中完整保存。

仓库外只保留：C0/C1历史输入及脚本（只读参考）、本轮生成的地图/context/日志/Debug产物、一次性损坏样本定位记录与静态检查证据。它们不包含正式运行必须依赖而未跟踪的新脚本；C0整份历史脚本没有复制进生产工具。本轮没有更改历史证据。

## 3. C1严格加载、消息与TF

实际输入为 `real_bookstore_resume_02/problem_2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478`，位于C1原证据根目录。problem_id为 `2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478`，run6105，M=2、K_eff=2、4条有向关系；本轮没有查询这些关系。

包装首先调用现有 `load_problem(..., check_hashes=True, require_report=True)`，再读manifest/planner/bin；前后核对inode/size/mtime/ctime/SHA及manifest绑定。嵌套数据冻结为mappingproxy/tuple，地图保留bytes；运行后再次检查原目录没有变化。不构造在线JointDecisionSnapshot、不重新订阅SLAM、不筛选/移动候选。source_map_association仍NOT_VERIFIED。

OccupancyGrid恢复完整203×138原始int8字节，0xff恢复为-1；保留原frame、resolution、origin xyz/quaternion、header_stamp=12450000000ns及map_load_time=0。发送端和接收端均对实际ROS消息逐字段/逐字节回读。原时间策略被当前Static Layer接受，没有重写时间或图像中转。

几何入口采用本指令允许的明确严格容差：yaw、origin_yaw、origin_z、qx/qy绝对值不超过1e-12 rad/m，quaternion平方模误差不超过1e-9。超限返回UNSUPPORTED_MAP_GEOMETRY；原始数值不被清零。现有通用map adapter未修改。

唯一 `/reference/fixed_map_source` 以RELIABLE/TRANSIENT_LOCAL/depth1发布 `/reference/map`，无动态订阅/修改服务；同进程发布 `/tf_static`，map→c2_reference_base，x/y/yaw来自C1冻结机器人，z=0，不随关系移动。实际接收TF与生产生成的Transform逐项一致。

## 4. 实际Planner、归属和实现身份

直接启动 `/opt/ros/jazzy/lib/nav2_planner/planner_server`，namespace=/reference；地图/TF就绪后configure/activate。实际Planner与Costmap均为ACTIVE(3)。运行参数完整保存：Planner14项、Global Costmap44项，均带ROS类型；int64及整数数组无损十进制字符串。初始化前后实值完全相同。

实值检查通过：GridBased / nav2_navfn_planner::NavfnPlanner，use_astar=false、tolerance=.5m、allow_unknown=true、use_final_approach_orientation=false；仅Static→Inflation，无filters、Obstacle/Voxel、rolling或动态输入。static footprint_clearing_enabled=false、subscribe_to_updates=false、map_subscribe_transient_local=true。Footprint为±.22×±.19m、padding=.01m，robot_radius=.1m已记录，inflation=.7m、cost_scaling=3，track_unknown=true，update/publish=3/2Hz，use_sim_time=false。

归属检查联合：空隔离domain前置检查、拥有进程PID/PGID及存活状态、节点名/namespace、地图与TF发布端GID/QoS、唯一服务端计数及节点级服务类型。GetCostmap位于 `/reference/global_costmap/get_costmap`，所属节点 `/reference/global_costmap/global_costmap`；Planner及Costmap GetState、Action send_goal服务均唯一且属于相应节点。检查服务端数量，不把本地参数客户端误认为残留服务端。内部generated-name TF listener按本实例允许并在退出时消失。

实际参数ID：`71fa7289f58fb08f48f66eeba2d52aab228a134458941b7a009070a93a84776e`。

实际实现ID：`42462343b2b5da4e37b9393585332f098a92764daa18446f1129cb5a565e4fb1`。包含镜像ID、四个Nav2包版本、Planner已加载的138个库/可执行文件摘要，以及C2 Python/配置及C1/C2验证器内容摘要。关键二进制：

| 实现 | SHA-256 |
|---|---|
| planner_server | f884d9aae7b1697c7b776dfa021ecf9f080993111a8e60e4a4ed5aba4cc87b74 |
| libnav2_navfn_planner.so | b7ee3d2a5b5eead91b501a129c52bd983e5e8aa434f114dd305b842b1eec3e2f |
| libnav2_costmap_2d_core.so | 040501e7719dff4cae5671c285fa10cb30a630220a5247be8e0f35a4802a0b75 |
| liblayers.so | 2f2b3f9cb558fc5aefcccd71f551e34d86026f544cb6557ed65755e4f9ab117b |

## 5. H0、context与双Costmap

实际Costmap为203×138、map frame、resolution=0.05000000074505806m，origin=(-1.1995779676772607,-1.2526840410818765,0)，yaw=0。二进制完整28014字节，文件SHA=`3d890a225af79a9725679056f1c6e43e5578d910154b848bdb35238d5196b069`，来自本轮GetCostmap，不是复制C1raw。

两次完整几何/字节一致，间隔0.359327880s，大于实际3Hz的更新周期；参数、来源及生命周期同时满足要求。按costmap_content_v1（完整rawSHA+frame+geometry，C1 canonical编码，排除时间）得到：

```text
H0 = a1addd59b96da5ccecdf3303a7308f0009771817fb8f350b505bbf177c0f0cb5
reference_context_id = 12bb1dbcd1d3341d5720ec33d4da14434e6106987387add99c9ab98da555aca9
```

context包含problem_id、controlled occupancy内容ID、H0、运行参数ID、实现ID、显式地图构造及零Action/零清图政策；PID/domain/GID/运行时间不进入内容身份。临时目录写全、严格独立验证、fsync后renameat2 NOREPLACE原子发布；同ID不同审计/来源也拒绝覆盖。离线验证可重算全部身份、C1源绑定、比较结果及L1前提。

C1raw内容摘要为 `1e60ffe73c754780df242cdb560e91d760f1bdfc4aba4354c3332e10871c9dc0`。双Costmap几何EXACT/COMPARABLE，26555格相同，1459格不同，比例0.05208110230598986；1180格从非unknown变为unknown。端点0/1/2的0.5m方形邻域差异分别69/400、245/361、194/361。完整代价差分及free/inscribed/lethal/unknown分类转移保存在map_comparison.json；完整走廊分析明确DEFERRED。差异不能被解释为等价，A口径跨环境外推仍需后续审定。

## 6. 实际命令与E1—E7矩阵

正式命令（仓库根；现有输出拒绝覆盖，复现时应指定新输出目录）：

```bash
PROBLEM=/home/robot/TAG_CH2_C1_FIXED_PROBLEM_VERIFY_20261115/real_bookstore_resume_02/problem_2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478
EVIDENCE=/home/robot/TAG_CH2_C2_1_VERIFY_20261115
bash scripts/verification/verify_stage.sh --stage c2_1_controlled_environment \
  --output-dir "$EVIDENCE/debug_gate_final"
bash scripts/c2/run_c2_1.sh "$PROBLEM" "$EVIDENCE/normal_final"
bash scripts/c2/run_c2_1.sh "$PROBLEM" "$EVIDENCE/exception" --inject-duplicate-map-source
PYTHONDONTWRITEBYTECODE=1 python3 scripts/c2/check_c2_1_runs.py \
  --normal "$EVIDENCE/normal_final" --exception "$EVIDENCE/exception" \
  --problem "$PROBLEM" --output "$EVIDENCE/real_cases_final.json"
```

上表命令列出的异常运行实际先于最终重跑。E1—E5共用本轮实际CTest进程：`ctest --test-dir /verification/build/tag_ch2_ros_adapter -R ^test_tag_ch2_controlled_environment$ --output-on-failure`，门禁另加本轮JUnit输出参数。它使用生产C1 writer的新fixture，逐项通过生产C2函数并执行拒绝断言后才写cases结果，不是手工PASS或旧JSON。

| 项目 | 实际断言/执行 | 结果 | 证据 |
|---|---|---|---|
| E1 | 上述CTest；损坏bin、错误schema、缺revision、来源交叉不符、加载期间文件写入均拒绝 | PASS / SYNTHETIC_TEST | debug_gate_final/build/tag_ch2_ros_adapter/tag_ch2_c2_1_cases.json |
| E2 | 同CTest；实际OccupancyGrid全字节/元数据/时间回读，-1保留，双地图独立 | PASS / SYNTHETIC_TEST | 同上及JUnit |
| E3 | 同CTest；冻结TF位置/yaw、非零yaw/z/quaternion拒绝 | PASS / SYNTHETIC_TEST | 同上及生产消息函数 |
| E4 | 同CTest；错误plugin/规划参数/清格参数/归属拒绝；异常运行实际2个发布端被拒绝 | PASS / SYNTHETIC_TEST + REAL_ROS_VERIFIED | cases、exception/run/duplicate_source_graph.json、real_cases_final.json |
| E5 | 同CTest；时间不影响H0，内容/geometry/配置/实现/构造改变身份；两次发布ID稳定；损坏H0/参数ID/等级/重复键/顶层problem_id拒绝 | PASS / SYNTHETIC_TEST | cases及JUnit |
| E6 | 正常/异常命令与check_c2_1_runs；同finally清理，PID/PGID回收、节点/发布端/服务端归零 | PASS / REAL_ROS_VERIFIED | normal_final/run/cleanup_audit.json、exception/run/cleanup_audit.json |
| E7 | normal_final及check_c2_1_runs；真实C1、实际Planner/H0、派生context独立验证、当前实现绑定、零Action | PASS / REAL_ROS_VERIFIED | normal_final/run/contexts/、real_cases_final.json |

最终门禁实际返回0、status=PASS：5/5 CTest、5/5专项case，missing/failed/not_run均0；包括 fixed_problem_io、fixed_problem_validation、map_snapshot、joint_snapshot及新增controlled_environment。代码指纹前后相同：`a8e59d9575d5c49069d070a4a8a476315aeef653774eec3b308761b4a564df51`。该门禁不冒充E6/E7，真实验收另由上表实际运行与检查器完成。

三包本轮独立构建为Debug、BUILD_TESTING=ON、导出compile_commands；实际数据库共73/27/32条命令，均未定义NDEBUG，Python optimize=0。当前测试二进制来自debug_gate_final，未复用Release缓存。没有重复无关历史算法回归。

## 7. 失败、修正与清理

首次Planner在配置前因ROS YAML的显式 `filters: []` 被解析成未设置参数而退出，实际日志在normal/run/planner.log；当时无Action，最终PID/端点均清除，cleanup把不可用生命周期服务如实记为FAIL。最小修正为不在YAML中显式传空数组，仍验证运行实值filters为空；清理仅对仍存活Planner请求生命周期转换，已退出进程直接回收。没有改变Footprint、图、时间或H0，也没有尝试不同规划配置。

normal_retry01随后建立真实L1。提交前损坏样本发现context_manifest顶层problem_id缺少直接交叉检查，补上严格检查及E5回归；只修改验证器和对应测试。为绑定当前实现指纹，再运行normal_final与最终门禁。H0不变，context ID因实现摘要变化而改变，旧证据未覆盖。

exception只执行一次：实际建立原环境后创建第二地图发布端，validate_ownership抛DUPLICATE_MAP_SOURCE，禁止发布L1，随后同finally清理。后续顶层ID校验修改不涉及该启动/拒绝/清理路径，未无故重做异常实验。

最终正常及异常的map/Planner进程均returncode=0、owned group无残留、map/TF发布端=0、远端服务端=0、lifecycle_errors为空；不使用全局pkill。Action计数的依据是隔离domain归属记录、正式源代码没有ActionClient/Goal发送入口及运行零操作记录的组合，不以Action服务器存在推断提交。所有尝试均零规划/导航/清图。

## 8. 交付边界与C2-2接口

实际可复用接口见 [运行说明](TAG_CH2_C2_1_USAGE.md)：严格加载/消息恢复、环境start/get_costmap/parameters/graph/close、规范化摘要、原子context发布和离线验证。C2-2尚未实现受控Edge请求、执行器适配、每查询before-submit H0核验、Action终态/清理与Clear恢复双读门禁；不能把本轮L1环境快照当作已有查询许可。

在线严格地图同源、每查询一致性L2、路径/代价参考资格L3、C3矩阵及D阶段风险/策略结论均未验证。OI-01/OI-02不变。离线验证只能审查记录的结构与身份一致性，不能独立证明历史ROS真实性；应保留本轮原始运行日志和镜像/内容身份。

全部验收通过后使用tag-ch2-delivery显式暂存上述13个文件，检查实际Git跟踪依赖、cached diff及空白，再普通提交/推送main。完整SHA由提交后 `git rev-parse HEAD`、`git ls-remote origin refs/heads/main` 核实并在最终回复给出；可用 `git log -1 --format=%H -- TAG_CH2_C2_1_CONTROLLED_ENVIRONMENT_REPORT.md` 定位报告提交，避免用父SHA冒充。探索器保持原HEAD，不提交原始地图、日志、构建/安装目录。

本阶段交付后停止，等待用户及ChatGPT审查，不启动C2-2或真实规划查询。
