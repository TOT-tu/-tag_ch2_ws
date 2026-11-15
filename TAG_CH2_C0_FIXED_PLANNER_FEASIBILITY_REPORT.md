# TAG_CH2-C0 固定规划环境可行性报告

状态：`COMPLETE（本轮有界审计与验证执行完毕）`。技术等级：F0 配置审计完成（下述运行范围限定）、F1 通过、**F2 未达到**。本报告不授权 C1，不将查询成功视为固定内部地图证明。

## 1. 身份、范围及复现证据

- 算法源码：`d385d6bf0a7b650b5a164c40a01c4eaf6940de32`，main；探索器：`37db975e0ec26cba504a194b0d5dad2a22d6d012`，tag-ch2-dev；开始时本地与远程一致，工作区干净。
- 镜像：`autonomous-exploration-benchmark:jazzy-harmonic`，`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`；ROS Jazzy；Nav2 planner/costmap/Navfn 均为 1.3.13。
- 独立容器 `tag-ch2-c0`，Docker `--network none`、`ROS_DOMAIN_ID=173`、`ROS_LOCALHOST_ONLY=1`；没有探索器、SLAM、传感器或 NavigateToPose 客户端。宿主算法目录只读挂载 `/algorithm`。所有脚本及证据在仓库外。
- 实际 Planner Server SHA-256：`f884d9aae7b1697c7b776dfa021ecf9f080993111a8e60e4a4ed5aba4cc87b74`；Navfn 库：`b7ee3d2a5b5eead91b501a129c52bd983e5e8aa434f114dd305b842b1eec3e2f`。
- 原始证据根目录：`/home/robot/TAG_CH2_C0_FIXED_PLANNER_AUDIT_20261115`。关键文件：`run_c0.py`、`history_audit.py`、`cost_sample.cpp`、`finalize.py`，`runtime/` 参数/日志、`map/` 全量地图及 Costmap、`queries/query_01..04.json`、`validation/` 核验结果。

实际执行入口（容器内）：

```bash
source /opt/ros/jazzy/setup.bash
export ROS_DOMAIN_ID=173 ROS_LOCALHOST_ONLY=1
python3 /c0/run_c0.py
g++ -std=c++17 -g -O0 -I/algorithm/src/tag_ch2_path_refinement/include \
  /c0/cost_sample.cpp \
  /algorithm/src/tag_ch2_path_refinement/src/tag_ch2_cost_model.cpp \
  -o /c0/cost_sample
python3 /c0/finalize.py
```

`run_c0.py` 四次 Action 后因 Costmap 唯一哈希断言失败而返回非零；这是真实一致性失败，保留在 `runtime/execution.log`，没有修改断言以制造 PASS。`finalize.py` 独立生成 F2=NOT_ACHIEVED 的如实摘要并核验 JSON/代价样本。

## 2. 原 bookstore/Nav2 配置审计（F0）

原 launch `navigation_with_slam.launch.py` / `navigation.launch.py` 指向安装目录 `bme_ros2_navigation/config/navigation.yaml`。本轮将这份配置实际加载至隔离 Planner Server，完成 configure 并获取 ROS 参数 dump、Action 列表和节点信息；原配置实例状态为 `inactive [2]`。没有启动完整 bookstore，因此这些是**原配置的隔离解析实值**，不能冒充历史 C-1/C-2 运行时参数 dump。

配置源保存为 `runtime/original_configured.yaml`；实值保存于 `original_runtime_planner_server.yaml`、`original_runtime_global_costmap_global_costmap.yaml`。固定实例对应文件为 `fixed_runtime_before_*` 与 `fixed_runtime_after_*`。

| parameter_name | 原 configured_value | 原隔离 runtime_value | 固定 runtime_value | source / verified_status |
|---|---|---|---|---|
| planner_plugins | [GridBased] | [GridBased] | [GridBased] | YAML + param dump，VERIFIED |
| GridBased.plugin | nav2_navfn_planner::NavfnPlanner | 同左 | 同左 | dump + 实际创建日志，VERIFIED |
| GridBased.use_astar | false | false | false | NavFn Dijkstra 模式，VERIFIED |
| GridBased.tolerance | 0.5 m | 0.5 | 0.5 | dump，VERIFIED |
| GridBased.allow_unknown | true | true | true | dump，VERIFIED |
| use_final_approach_orientation | 未显式配置 | false | false | 运行解析默认，VERIFIED |
| expected_planner_frequency | 20 Hz | 20 | 20 | dump，VERIFIED |
| costmap_update_timeout | 1 s | 1 | 1 | dump，VERIFIED |
| global plugins（顺序） | static, obstacle, inflation | 同左 | static, inflation | dump，VERIFIED |
| static_layer.plugin | nav2_costmap_2d::StaticLayer | 同左 | 同左 | dump，VERIFIED |
| static map source / transient-local | /map / true | /map / true | /map / true | 节点信息 + dump，VERIFIED |
| subscribe_to_updates | 未显式配置 | 运行 dump 可复核 | false 显式配置 | 固定配置及 dump，VERIFIED |
| obstacle_layer | enabled；/scan，marking+clearing | plugin 实际加载并订阅 scan | 移除 | 初始化日志 + dump，VERIFIED |
| voxel_layer | 仅 local_costmap 配置 | 本轮未启动 local_costmap | Global 无此层 | global 插件列表 VERIFIED；local 运行 NOT_VERIFIED |
| inflation_radius / cost_scaling_factor | .7 m / 3.0 | 同左 | 同左 | global dump，VERIFIED |
| track_unknown_space | true | true | true | dump，VERIFIED |
| rolling_window | 未显式配置 | false | false（显式） | dump，VERIFIED |
| global_frame / robot_base_frame | map / base_link | 同左 | 同左 | dump，VERIFIED |
| footprint | [[.22,.19],[.22,-.19],[-.22,-.19],[-.22,.19]] | 同左 | 同左 | dump，VERIFIED |
| footprint_padding | .01 m | .01 | .01 | dump，VERIFIED |
| resolution | .05 m | .05 | .05 | 参数及实际地图，VERIFIED |
| update / publish frequency | 3 / 2 Hz | 同左 | 同左 | dump，VERIFIED |
| TF | 生产依赖 map→base_link 链 | 本轮提供固定零变换 | 同左 | tf 进程与启动日志；历史 TF 来源 NOT_VERIFIED |
| use_sim_time | 原 launch 控制 | false（本轮覆盖） | false | 使用系统时间，无模拟时钟依赖 |

实际 Action 为 `/compute_path_to_pose`（`nav2_msgs/action/ComputePathToPose`）；Costmap 服务为 `/global_costmap/get_costmap`。固定 Planner 为 `active [3]`。移除 Obstacle Layer、SLAM 输入和实时 TF，构成受控环境变更；固定 Costmap 不能宣称等于历史 bookstore 内部 Costmap。

## 3. 历史数据是否足以建立固定问题

已逐文件检查 R4、C-1、C-2 三个指定目录（分别 27、58、52 个文件）；完整文件清单、大小与 SHA-256 在 `validation/history_inventory.json`。候选 recorder CSV 有 `source_index`、centroid、center、goal、frontier_size、robot_pose、时间、session/batch、参数指纹等；生产审计有版本身份与部分查询关系。

| 数据 | 三个历史目录的判定 | C1 使用边界 |
|---|---|---|
| 完整 OccupancyGrid / raw Costmap 栅格与内容摘要 | NOT_AVAILABLE | 审计中的版本号不是完整地图；无法重建固定问题 |
| 地图完整 geometry/frame/version | PARTIALLY_AVAILABLE | audit 有身份；缺少完整栅格及与候选绑定的地图文件 |
| 正式候选代表点、frontier_size、机器人位姿 | PARTIALLY_AVAILABLE | CSV 字段可复用；部分批次为 NO_CANDIDATES，不能将任意一份 CSV 当作已导出的冻结池 |
| 冻结后的最终排序、节点编号、所有有向端点 | PARTIALLY_AVAILABLE / NOT_VERIFIED | source_index 不等于最终节点编号；现有 query trace 只覆盖查询过的边 |
| 统一代价/Planner/Costmap 完整运行实值 | NOT_VERIFIED | 参数指纹和 launch 默认值不能替代完整实值配置 |
| 可直接复用的完整固定决策问题 | 不成立 | 历史总体 PARTIALLY_AVAILABLE，需要 C1 采集器 |

现有结构可复用：MapSnapshotStore 持有完整栅格与多维版本；JointDecisionSnapshot 绑定地图和候选；CandidatePoolSnapshot 持有机器人位姿、entries 与有向关系；PlannerQueryRequest 保存冻结端点和目标收益；PlannerQueryResult 保存路径/统一代价诊断。缺少持久化导出，不应伪造正式来源身份。C1 应新增只读的联合导出入口。

## 4. 地图与 Costmap 采集

使用 benchmark 自带 `maps/my_map.yaml` 和 `my_map.pgm`，不是历史真实探索快照。来源可确认，但其与 bookstore 世界的几何对应关系 NOT_VERIFIED，技术范围为 `BENCHMARK_BUNDLED_MAP_FEASIBILITY`。

实际输入与 Global Costmap：frame=`map`，265×261，resolution≈.05 m，origin=(-4.64,-10,0)，yaw=0。`map/input_occupancy.json` 保存完整有符号 OccupancyGrid；Costmap JSON 保存实际 GetCostmap 服务返回的完整 69,165 个 raw cost 值。

哈希定义为 UTF-8 canonical JSON（sort_keys、紧凑分隔符）的几何、frame 和**完整 data 数组**，排除更新时间字段；不哈希文件名。输入 occupancy SHA-256：`a06ac1b79d921414dc21e5aea8318ef944f6e4e69e266cb4c5ee2ee6bbb7a5b0`。

采集 T0、T1、四次 submit 后 outstanding future 时的 T2 采样、各查询前后及 T3，共 14 份。T2 服务请求发生在已提交 Action 之后；因规划仅数毫秒，不能保证服务返回与 NavFn 运算在时间上重叠。

| 时段 | raw Costmap 内容+几何 SHA-256 |
|---|---|
| T0 至第三次查询前 | a73f89b9efb1b264c7af2bcc13a55a57712543685ac5ec4edf204bccd00fd80e |
| 第三次查询 T2 至 T3 | 0eec60ce95c8c92e9363a06a35fd1d6e881642513088e9226b46ef8e8bcde50a |

变化：线性 index=37482（x=117,y=141）由 67→0，几何未变。`runtime/navfn_mutation_disassembly.txt` 保存已安装二进制的证据：NavfnPlanner::makePlan 调用 worldToMap 后调用 clearRobotCell，后者将 0 传给 Costmap2D::setCost。这支持“规划器自身可修改 master Costmap”的机制判断；未插桩证明具体调用与该单栅格变化的逐指令因果。

固定输入和禁用动态 Layer **不足以单独保证** Costmap 不变。另有脚本隔离缺陷：首次 inactive 节点关闭转换号错误，修正后旧 map_server/TF 子进程仍在容器内，因此正式采样 `/map` 有两个同配置发布者（`runtime/map_publishers.txt`）；虽然没有动态 SLAM 输入，该重复来源也使 F2 证据不合格。首次异常在 `initial_harness_failure.log`，未发送 Action；仅修正一次脚本关闭逻辑，没有更换地图、插件或查询点。四次 Action 完成后未再尝试。

## 5. 四次真实查询（F1）

固定点从 T0 最大零代价四连通分量以确定性最远点选择，发送任何 Action 前保存 `queries/predeclared_points.json`：

- A=(-1.6649999556690451,-9.174999987706542, yaw=0)
- B=(1.1850000867992643,-2.9749998953193426, yaw=0)
- C=(-3.7649999869614836,-4.424999916926026, yaw=0)

请求 frame=`map`，planner_id=`GridBased`、`use_start=true`。四条 goal 均提交、接受，terminal status=4（SUCCEEDED）、planner error=0；路径 frame=map，全部结果、路径点、端点、原始 Result 已保存。

| query | 关系 | 点数 | 路径长度 m | planning ms | Action elapsed ms |
|---|---|---:|---:|---:|---:|
| 1 | A→B | 289 | 7.225972966293357 | 3.787195 | 77.339545 |
| 2 | A→B | 289 | 7.225972966293357 | 2.388481 | 80.433815 |
| 3 | B→C | 355 | 8.925487882745546 | 2.217237 | 152.290810 |
| 4 | B→C | 355 | 8.925487882745546 | 4.270597 | 152.925525 |

同关系长度差=0；此事实不抵消第 3 次前后的 Costmap 变化。请求无后验修改或补发；总计四次有效规划 Action。raw path 起点与请求起点存在约 .03535534 m 离散偏差，因此必须保留端点调整合同，不能直接用欧氏距离替代路径。

## 6. 既有统一代价接口与验收矩阵

仓库外 C++ 小程序直接编译当前 `tag_ch2_cost_model.cpp` 并调用 compute_unified_edge_cost；没有第二套公式。配置明确设为 wd=1、rs=.5 m、gamma=.5、REQUEST_ENDPOINT_ADJUSTED、epsilon=1e-9，G=16 为人工固定收益代理，不是正式候选收益。它与原运行参数无继承关系。

所有样本有效，Python 路径长度与既有 C++ 接口计算相差小于 1e-10。A→B lower cost=1.5809180334146817、refined length=7.261328305879518、refined cost=1.6903320764698795。完整值在 `validation/cost_samples.json`，仅为 `C0_FEASIBILITY_SAMPLE`。未生成 C_ref 矩阵。

| 检查 | 实际执行/证据 | 结果 |
|---|---|---|
| 原配置解析及插件核查 | 原配置启动、param dump、lifecycle、action list、node info | PASS，隔离 configured/inactive 范围 |
| 历史目录完整性 | history_audit.py / history_inventory.json | PASS（复核完成，数据不完整） |
| 固定 Planner 激活与服务 | fixed_planner.log / fixed_runtime_* | PASS |
| 四次 Action及路径 | queries/query_01..04.json | PASS 4/4 |
| Costmap 内容一致性 | 14 次 GetCostmap / costmap_hashes.json | FAIL，2 个哈希、1 格变化 |
| 解析前后 Planner/Costmap 参数不变 | before/after 参数 dump（剔除 CLI warning） | PASS |
| 既有代价函数适配 | cost_sample.cpp / finalize.py | PASS 4/4 |
| 严格 JSON 解析 | finalize.py，json.load(parse_constant=reject) | PASS |
| 隔离与清理 | network none，无 Explorer；容器停止后移除 | PASS，最终清理见交付状态 |

F0=完成（未重启真实 bookstore；原配置在隔离实例实际解析），F1=PASS，F2=NOT_ACHIEVED。`controlled_fixed_planner_consistency=NOT_VERIFIED`；`online_strict_map_association=NOT_VERIFIED`。本轮未改变在线严格同源状态。

## 7. C1—C4 最小建议与停止边界

1. C1：新增只读联合快照导出器，保存完整 OccupancyGrid/raw Costmap（例如 ROS CDR + metadata JSON）、冻结机器人/候选池/节点编号/收益/所有关系端点、完整参数实值和内容摘要。problem ID 由规范化地图、候选、参数与 horizon 的摘要组合，u64 身份使用字符串。
2. C2：继续评估独立 Planner Server 方向，采用独立容器/ROS domain（需要共享进程时再加 namespace）；严格单一地图发布者。Static+Inflation 保持原 footprint、unknown 与 planner 参数，但先解决 NavFn 起点清格造成的 master Costmap 写入。候选方案须审查：统一检查所有关系起点在 NavFn 实际离散坐标下已是自由格；或每边从同一基线恢复/重建独立规划实例并核验其内部状态。不能在本轮将候选方案标记已验证，也不建议直接冻结 F2 合同。
3. C3：需要独立离线查询入口，复用 Action 生命周期能力并明确固定问题身份，避免假造正式探索器来源；按 0→候选 M 条及候选间 M(M-1) 条，共 M² 有向边遍历。保存完整路径/终态/错误码/Costmap 前后摘要，TIMEOUT、NO_VALID_PATH、配置错误分别编码；重复性抽检应有上限。
4. C4：验证 manifest 哈希、各文件 problem ID、完整 M² 覆盖、配置不变、Costmap 资格、缺失/失败边状态；失败不等于理论不可达，无效问题显式隔离；所有策略使用同一冻结候选/收益/风险与 reference 数据。

C0 的最小运行能力已验证，但严格固定 Costmap 尚未成立。后续先由 ChatGPT 审查 C2 的内部写入与离散端点方案，再决定数据合同 V1.1；不能把本报告当作正式参考数据采集许可。没有修改生产算法、探索器、Nav2、benchmark 或原数据合同，没有进入 C1。

本阶段 Git 仅提交本报告；对应完整提交 SHA、远程 HEAD 及两个工作区状态由交付后 `git rev-parse`/`git ls-remote` 核对并在最终回复记录，避免将父提交冒充本报告提交。
