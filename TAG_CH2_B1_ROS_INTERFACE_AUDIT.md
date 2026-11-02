# TAG_CH2-B1 ROS2 Jazzy真实接口与地图数据通路核查

核查日期：2026-10-31，Asia/Shanghai。运行证据来自本次启动的bookstore仿真，不是物理机器人或正式论文探索实验。未发送NavigateToPose、ComputePathToPose或其他运动目标，未点击Start、End、Return Start或Map Reset。

**准入结论：PARTIALLY_READY_FOR_B2。** 占据图、原始导航代价图、两图坐标系、机器人TF及active规划接口均取得真实证据，地图适配输入已具备；完整前沿候选及最终关系端点尚未运行验证，需明确候选快照和端点契约后再宣称整条数据通路就绪。未执行B2、B3、D-Fix或在线探索。

## 1. 证据类别与文件

- `RUNTIME_VERIFIED`：本次容器内实际ROS查询或接收数据验证。
- `STATIC_ONLY`：仅检查安装的接口定义、参数文件或源码；涉及执行行为时同时注明`NOT_RUNTIME_VERIFIED`。
- `DISCOVERED_NOT_RECEIVED`：发现话题/端点，但有限采样窗口内没有数据。
- `BLOCKED`：明确问题阻断依赖工作。本次无阻断Docker或地图/Nav2环境的C类故障。

全部原始查询、统计及错误保存在 `TAG_CH2_B1_EVIDENCE/`。主要证据索引：

|文件|内容|
|---|---|
|01_HOST_PREFLIGHT.log|宿主机显示环境、Docker服务、容器、镜像、启动脚本权限、X11原授权|
|02_XHOST_AUTHORIZATION.log|本次新增本机root授权|
|03_BOOKSTORE_STARTUP.log|既有bookstore启动命令完整持续输出|
|04_JAZZY_DISCOVERY.log|ROS发行版、RMW、进程、node/topic/action/service初次查询|
|05_CONTAINER_IDENTITY.log|容器ID、镜像、网络及挂载|
|06_INSTALLED_JAZZY_INTERFACES.log|容器实际安装的消息/Action定义、Nav2包版本|
|07_QOS_LIFECYCLE_PARAMETERS.log|话题端点/QoS、生命周期、Action提供方、实际参数dump|
|08_LIVE_MAP_SAMPLES.json|第一次25秒采样原始摘要，含诊断脚本早期标签错误，见异常记录|
|09_INSTALLED_CONFIG_AND_SOURCE.log|容器配置路径、源码hash、进程overlay环境|
|10_LIVE_MAP_SAMPLES.json|修正诊断标签后的25秒正式采样摘要；报告数值以此为准|
|11_FRONTIER_STATIC_SEMANTICS.log|容器前沿结构、代价模型和派发源码|
|12_HOST_SOURCE_HASHES.log|宿主开发版/benchmark版源文件hash比较|
|13_ENDPOINT_AND_PROFILE_DETAILS.log|goal搜索、派发位置选择、面板实际配置入口|
|14_LIVE_SUMMARY.json|从10号证据确定性提取的统计汇总|
|15_FINAL_GRAPH_AND_ACTION.log|初始化稳定后完整节点列表、planner信息、Action和服务类型复核|
|16_XHOST_RESTORE.log|撤销本次授权，验证X连接和GUI进程仍正常|
|17_FINAL_STATE.log|容器最终状态、Git工作区状态、X11原授权恢复|

JSON只保存尺寸、编码计数、时间、几何、摘要hash等，不打印或改写整幅地图数组。原始消息经ROS订阅直接统计，没有缩放重建代价数据。摘要工具不实现地图缓存或同步。

## 2. Docker启动前检查与启动行为

`RUNTIME_VERIFIED`，证据01、03、05、17：宿主机Ubuntu22.04，DISPLAY=:0、XDG_SESSION_TYPE=x11，X服务器可连接；Docker29.8.2服务可访问。开始时只有两个已退出的hello-world容器，没有benchmark运行容器。已有镜像 `autonomous-exploration-benchmark:jazzy-harmonic`，ID为 `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。

只读核对 `/home/robot/autonomous-exploration-demo-benchmark/docker.sh`：有执行权限；设置 `BENCHMARK_DOCKER_SKIP_BUILD=1` 时只检查镜像存在，不构建。脚本执行 `docker run --rm -it`，创建新容器；没有删除既有容器/镜像的命令。挂载X11 socket、Xauthority（只读）、logs及results，不挂载独立开发版或tag_ch2_ws源码；采用bridge网络。脚本会在可用时配置NVIDIA设备。

容器内launch.sh会加载Jazzy及 `/opt/benchmark_ws/install/setup.bash`，启动仿真、Nav2+SLAM、RViz和轨迹统计器。其既有启动前Nav2清理逻辑仅作用于新容器进程命名空间；没有复用或中断其他运行容器。它不会直接启动frontier_explorer。

按用户授权的既有命令执行一次：

```bash
cd /home/robot/autonomous-exploration-demo-benchmark
xhost +si:localuser:root
BENCHMARK_DOCKER_SKIP_BUILD=1 QT_QPA_PLATFORM=xcb ./docker.sh bookstore
```

镜像未重建，脚本及Dockerfile未修改。启动容器：

- 名称：`stupefied_hermann`；ID：`894504ce188a65450e82b52d7d2fae05b4a2c352a8ddff457e63a5441c8d1f39`。
- 启动时间：2026-10-31 21:10:59 +08:00。
- 命令：镜像entrypoint执行 `./launch.sh bookstore`。
- 最终21:16:09检查：running=true、RestartCount=0。Gazebo GUI和RViz进程仍存在。
- 本次启动终端保留，没有发送Ctrl+C、docker stop、restart或清理命令。原脚本的`--rm`意味着日后容器自行退出时Docker会自动移除它，这不是本次主动删除。

启动前X授权只有`SI:localuser:robot`；本次新增root后，在核查收尾撤销。证据16确认恢复为原授权，容器通过已有只读Xauthority仍能`XOpenDisplay`，Gazebo/RViz进程未受影响。

## 3. B1.1 ROS运行环境和实际图

`RUNTIME_VERIFIED`，证据04、06、09、15：所有ROS命令均通过 `docker exec stupefied_hermann` 执行，加载：

```bash
source /opt/ros/jazzy/setup.bash
source /opt/benchmark_ws/install/setup.bash
```

`printenv ROS_DISTRO`输出`jazzy`，ros2路径 `/opt/ros/jazzy/bin/ros2`。ROS_DOMAIN_ID和RMW_IMPLEMENTATION环境变量均未显式设置；rclpy实际上下文domain为0，有效RMW标识为`rmw_fastrtps_cpp`。Nav2进程环境也加载容器Jazzy/benchmark overlay。没有调用宿主机Humble的ROS接口代替Jazzy。

Nav2 planner、msgs、costmap_2d安装版本均为1.3.13（Debian包有各自的20260921构建后缀）；ros-jazzy-ros-base为0.11.0。完整消息定义从容器安装路径读取，不引用A4的Humble接口作为本次实测。

稳定图中实际节点包括：

|角色|实际节点|
|---|---|
|规划/控制|/planner_server、/controller_server、/smoother_server、/route_server、/behavior_server|
|导航/生命周期|/bt_navigator及其两个Action client子节点、/lifecycle_manager_navigation|
|代价地图|/global_costmap/global_costmap、/local_costmap/local_costmap|
|地图|/slam_toolbox|
|TF/定位|/robot_state_publisher、/ekf_filter_node及多个transform_listener节点|
|仿真桥|/ros_gz_bridge、/ros_gz_image、/relay_camera_info|
|界面/统计|/rviz、/exploration_control_panel_metrics_1793452270554668、/frontier_path_tracker|
|其他Nav2|/velocity_smoother、/collision_monitor、/waypoint_follower、/docking_server|
|探索器|**没有/frontier_explorer运行节点**|

完整节点清单在15号日志，完整话题、Action、服务清单在04号日志。实际发现 `/map`、`/map_metadata`、`/tf`、`/tf_static`、`/clock`、`/odom`、全局和局部costmap及raw/update话题。`/explore/frontiers`虽存在，发布端是面板metrics节点；不能据此称探索器正在运行或已取得候选数据。

初次node list在初始化/发现阶段为空，随后topic图可见；稳定后用普通node list和`--no-daemon --spin-time 3`交叉复核一致。没有修改domain、DDS或生命周期。

## 4. B1.2 实际占据地图

`RUNTIME_VERIFIED`，证据07、10、14。面板MRTSP配置及安装的探索器配置均指定 `/map`（配置证据09、13；探索器实际订阅行为`NOT_RUNTIME_VERIFIED`，因为未启动）。实际发布者为 `/slam_toolbox`，消息为 `nav_msgs/msg/OccupancyGrid`。

正式采样最后一帧：

|字段|实测值|
|---|---|
|width × height|203 × 139|
|resolution|0.05000000074505806 m/cell（float32约0.05）|
|origin.position|(−1.2068821828634975, −1.2535228189894467, 0)|
|origin.orientation (x,y,z,w)|(0,0,0,1)|
|yaw|0 rad，本次不存在非零yaw|
|frame_id|map|
|header.stamp|170 s + 500000000 ns，仿真时钟|
|map_load_time|0|
|数组长度|28217 = 203×139|
|最小/最大值|−1 / 100|
|已知/未知数量|2798 / 25419|
|障碍数量|200（审计阈值65）；编码恰为100也为200|
|非法编码数量|0|

所有83帧长度与编码检查通过，符合A3.1的−1或0—100契约。本次阈值65仅作审计统计，未修改运行参数或算法默认值。

发布端QoS：RELIABLE、TRANSIENT_LOCAL、AUTOMATIC liveliness，lifespan/deadline infinite；运行CLI报告History/Depth为UNKNOWN，不能把源码默认队列深度当作运行观测值。诊断程序按发布端durability匹配，使用BEST_EFFORT订阅以兼容两种reliability；B2生产接收可按已验证发布端采用RELIABLE+TRANSIENT_LOCAL，并明确自己的队列深度。

正式25秒窗口收到83帧；剔除保留首帧间隔后的墙钟中位周期约0.300s，约3.333Hz，与实际参数map_update_interval=0.3s一致。本窗口地图内容hash不变，但header.stamp持续变化：发布新消息不等于地图内容改变。`/map_updates`仅有RViz订阅，没有发布者，标记`DISCOVERED_NOT_RECEIVED`。

## 5. B1.3 原始全局导航代价地图

证据04、07、10、14、15：

|实际接口|类型|本次状态|
|---|---|---|
|/global_costmap/costmap|nav_msgs/msg/OccupancyGrid|RUNTIME_VERIFIED，收到37帧|
|/global_costmap/costmap_raw|nav2_msgs/msg/Costmap|RUNTIME_VERIFIED，收到37帧完整数据|
|/global_costmap/costmap_raw_updates|nav2_msgs/msg/CostmapUpdate|DISCOVERED_NOT_RECEIVED，发布端存在，25秒无消息|
|/global_costmap/costmap_updates|map_msgs/msg/OccupancyGridUpdate|DISCOVERED_NOT_RECEIVED，25秒无消息|
|/global_costmap/get_costmap|nav2_msgs/srv/GetCostmap|服务名/类型RUNTIME_VERIFIED，响应NOT_RUNTIME_VERIFIED；本次无需调用|

完整raw来自global_costmap发布端，数据类型实际为uint8，不由OccupancyGrid缩放还原。正式采样最后一帧：

|字段|实测值|
|---|---|
|size_x × size_y / 数组长度|203 × 139 / 28217|
|resolution / origin / yaw|与第4节占据图一致，yaw=0|
|frame_id|map|
|header.stamp|170 s + 290000000 ns|
|metadata.update_time / map_load_time|均为0|
|最小/最大值|0 / 255|
|值0数量|1711|
|值253数量|1407|
|值254数量|315|
|值255数量|23128|
|其余有效代价值1—252数量|1656|

计数之和28217，所有37帧长度匹配。原始253/254/255均实际出现；有效代价为0—254、255未知，满足A3.2输入定义。常规costmap同时间最后一帧为−1—100，未知23128、编码100为315，证实它与原始uint8不是相同编码。

发布端QoS对常规、raw和raw_updates均为RELIABLE+TRANSIENT_LOCAL；深度在运行CLI中UNKNOWN。实际参数 `always_send_full_costmap=true`、`publish_frequency=2.0`、`update_frequency=3.0`。正式窗口完整raw墙钟中位周期约0.6667s（1.500Hz），不能把配置的2Hz当作实测发布率。37帧有36次内容hash变化，几何始终相同；数据持续更新，不存在只收到静态初始帧的问题。

`STATIC_ONLY`辅助解释：核对与安装版本号对应的[Nav2 1.3.13 publisher源码](https://github.com/ros-navigation/navigation2/blob/1.3.13/nav2_costmap_2d/src/costmap_2d_publisher.cpp)，full模式走完整raw发布分支，不走增量分支，与本次观测吻合。该源码也说明普通OccupancyGrid进行了有损映射；不能反向简单缩放冒充原始代价。上游tag与容器Debian包版本对应，但未声称对二进制逐字节溯源。

当前B2优先订阅完整raw即可，无需复杂增量缓存。如果后续只提供增量：先取得同版本完整图（transient full或GetCostmap），再检查增量坐标、尺寸、数组长度、frame和几何版本后应用；重置/尺寸变更/丢失更新时重新初始化。仅凭CostmapUpdate没有完整几何，不能独立作为ValidatedCostGrid；其header也不是可靠的连续序列编号。本阶段仅提出此方案，未实现缓存，未改变always_send_full_costmap参数。

## 6. B1.4 frame、覆盖范围、TF和时间

`RUNTIME_VERIFIED`，证据07、10、14：两图frame_id均为`map`，几何及世界覆盖范围一致，四角为：

```text
(-1.2068821828634975, -1.2535228189894467)
( 8.943117968383289,  -1.2535228189894467)
( 8.943117968383289,   5.696477284573623)
(-1.2068821828634975,  5.696477284573623)
```

这是本次快照结论，不要求未来两图尺寸或原点恒定相同。配置dump中width/height默认5m也不能代替当前消息实测203×139格。

实际global_costmap.global_frame=map，robot_base_frame=base_link；bt_navigator也是map/base_link。SLAM和探索器配置使用base_footprint。探针实际查到 `map→base_link` 和 `map→base_footprint`，时间170.760s；当前两者平移均约(−0.01086771248, 4.34e−10, 0)，旋转约(0,0,−1.99649e−8,1)。本次TF可用且两base框架在该姿态重合，但后续不得把不同frame名称省略。

bookstore模型的Gazebo初始world位置(1.23,6.35)不等于本次SLAM地图中的机器人map坐标，不能将仿真spawn坐标直接作为map-frame规划起点。

正式窗口仿真时钟约145.82—170.81s，共2500个clock消息，墙钟约25秒。最后占据图170.500s、raw代价170.290s，相差0.210s；相对最后clock分别滞后约0.310s、0.520s。TF时间也不同。地图与代价图时间必须各自保存，不能认为相同frame意味着同一时刻。

占据图hash不变、raw代价hash连续变化，证明地图几何绑定不足以识别内容更新；也证明不能仅因地图stamp变化就假定内容已变化。`metadata.update_time=0`在当前发布路径实际存在，后续不能单独用它生成版本。可以采用本地单调接收版本，另外记录内容hash/几何版本作可选复用判断。

625条odom消息表明窗口内平移变化约3.96e−16m，报告线速度绝对值最大约1.62e−17m/s；没有主动运动。map→base坐标微变可能包含SLAM/TF估计变化，不能将其当作已执行探索。

### B2最小只读快照方案（设计，未实现）

一个冻结快照保存：占据图和raw代价图的不可变数组、各自完整几何、frame_id、header时间和接收版本；占据/代价内容或几何epoch；机器人PoseStamped及TF时间；候选集合和版本、来源地图版本；关系端点定义及参数版本。每个批次持有同一组不可变对象。

适配层检查长度、编码、四元数/平面yaw、frame和时间新鲜度。frame不一致时用明确时刻TF转换；仿真时间回跳或地图重置要切换epoch，不能把旧TF/候选/走廊继续使用。候选基于decision map时还要记录raw→decision版本联系。允许接收新数据，但不能覆盖正在被计算的冻结对象。B3结果回收时比较占据、代价、候选和参数版本，按明确策略处理过期结果。时间差阈值待B2配置，不在B1擅自添加。

## 7. B1.5 规划器Action和B3接口

`RUNTIME_VERIFIED`，证据07、15：实际Action是 `/compute_path_to_pose`，类型 `nav2_msgs/action/ComputePathToPose`，server为 `/planner_server`，唯一现有client是bt_navigator的NavigateToPose子节点。planner和global_costmap生命周期均为`active [3]`。本次没有建立规划Action client或发送goal，因此规划执行、耗时及具体失败场景均`NOT_RUNTIME_VERIFIED`。

实际参数：

|项|当前值|
|---|---|
|planner_plugins / planner_id|[GridBased] / GridBased|
|GridBased.plugin|nav2_navfn_planner::NavfnPlanner|
|use_astar / allow_unknown|false / true|
|tolerance|0.5m|
|use_final_approach_orientation|false|
|global_frame / robot_base_frame|map / base_link|
|costmap_update_timeout|1.0s|
|expected_planner_frequency|20.0Hz|
|action_server_result_timeout|10.0s|
|use_sim_time|true|

使用的是planner进程内建立的global_costmap，实际消息观测入口为上述 `/global_costmap/costmap_raw`。端点字段从**容器已安装Jazzy定义**读取（证据06）：goal PoseStamped、start PoseStamped、planner_id string、use_start bool；返回path、planning_time、error_code、error_msg，feedback为空。

`STATIC_ONLY`：对应版本[PlannerServer源码](https://github.com/ros-navigation/navigation2/blob/1.3.13/nav2_planner/src/planner_server.cpp)在use_start=true时使用消息start，将两姿态转换到全局框架，再调用配置插件。因此后续可表达两个明确的假设性候选端点，不依赖机器人实际处于start；本次没有通过发送请求验证成功性。

B3请求契约应显式使用 `planner_id="GridBased"`、`use_start=true`，start/goal的frame设为冻结快照的map，并提供合法四元数/时间。必须记录返回路径实际起终点，当前0.5m容差可能使返回终点与请求不同，不能默认为严格同一点。是否接受、测量或拒绝偏差应在B3规定，B1不改参数。

实际安装的错误码如下（定义核查，不是本次错误注入结果）：

|码|名称|后续解释|
|---|---|---|
|0|NONE|还须验证Action完成状态、路径非空、frame及快照|
|200|UNKNOWN|未知异常，不代表永久不可达|
|201|INVALID_PLANNER|插件ID错误|
|202|TF_ERROR|起点获取或坐标变换问题|
|203 / 204|START_OUTSIDE_MAP / GOAL_OUTSIDE_MAP|端点地图外|
|205 / 206|START_OCCUPIED / GOAL_OCCUPIED|当前地图上端点占据|
|207|TIMEOUT|规划/代价更新等待超时|
|208|NO_VALID_PATH|当前插件/地图/请求未找到有效路径|

还应区分Action拒绝、取消、ABORTED、server消失、通信异常、客户端deadline以及过期快照；不能全部标记永久不可达。expected_planner_frequency是超时长告警基准，action_server_result_timeout是结果保存时间，均不是完整请求的强制客户端预算。源码中的costmap_update_timeout约束等待地图有效的阶段；B3需要独立墙钟deadline、取消/迟到结果策略。以上执行细节来自对应版本静态源码，未实测请求。

## 8. B1.6 当前候选前沿和目标点语义

当前没有frontier_explorer进程；面板Start会启动它且配置autostart=true。为保持静止和任务边界，没有启动或点击。`/explore/frontiers`由面板发布，25秒无有效消息，标记`DISCOVERED_NOT_RECEIVED`。真实候选集合、实际派发goal和当前MRTSP候选列表均`NOT_RUNTIME_VERIFIED`，该项整体为`STATIC_ONLY`。

重要版本区别：启动脚本未挂载 `/home/robot/frontier_exploration_ros2_tagch2_dev`。容器使用镜像内 `/opt/benchmark_ws/exploration_packages/frontier_exploration_ros2`，安装配置通过symlink指向该源码；其版本1.6.0。抽查mrtsp_ordering.cpp，容器/宿主benchmark/独立开发版hash相同；dispatch.cpp容器与宿主benchmark相同，但与独立开发版不同（证据09、12）。因此不能把独立开发版当作本次已运行overlay。

下面以**容器源码**为依据（证据11、13）：

|数据/位置|实际静态语义|
|---|---|
|centroid|frontier簇全部栅格世界坐标均值|
|center_point / center_cell|最接近centroid的簇内栅格及其中心世界坐标，有确定性tie规则|
|start_world_point / start_cell|簇生长时最初发现的frontier格及世界坐标；不是机器人当前位置|
|goal_point|从簇附近自由、全局代价未阻挡的邻居选取；优先满足最小机器人距离，再按centroid距离选择|
|size|frontier簇格数，用作信息增益代理|
|robot_center_distance_m|搜索时到中心的近似距离，低成本模型可能使用它|
|frontier_position()|goal_point存在时用goal_point，否则center_point|
|build_dispatch_goal_pose()|通常用frontier_position；若目标过近且启用最小距离规则，会搜索其他合格自由格并改变最终派发位置|
|MRTSP第一跳|使用机器人到center/centroid及target.start_world_point构成的近似项；运动时间项也使用center及搜索距离|
|MRTSP候选间|source.center、target.center、target.centroid和target.start_world_point构成的近似，不是单个goal_point→goal_point欧氏段|

位置：frontier_search.cpp约429—526行；frontier_policy.cpp第26行；frontier_explorer_core_frontiers.cpp约474—615行；mrtsp_ordering.cpp约62—200行；dispatch.cpp约913行调用最终派发构造器。配置面板MRTSP条目使用 `/opt/benchmark_ws/config/frontier_exploration_ros2/config.yaml`，不是只使用包默认params.yaml；它指定map=/map、costmap=/global_costmap/costmap、base_footprint、候选上限12、horizon8、最小派发距离0.8m。

这些点**不能保证相同**。特别是最终派发点还依赖当前机器人姿态和最小距离规则，不一定等于已保存goal_point。MarkerArray也不能代替包含这些字段的候选快照。

B2/B3最小端点契约建议：每个冻结候选保留全部原始字段、候选ID/来源版本，另外显式记录拟评价的代表PoseStamped及point_kind；每条访问关系记录具体start/goal。风险走廊、统一访问代价和Nav2假设查询应对同一关系使用同一端点；若仍比较旧MRTSP多点启发式，必须标记它是不同近似模型，不能直接把二者差异都归因于路径环境失真。实际派发偏移发生时，原关系结果应失效或重新记录新关系。该设计需后续明确，不在B1修改任何算法。

## 9. 异常分级及处理记录

|阶段|原始现象/错误|分类|原因与实际处理|结果及影响|
|---|---|---|---|---|
|宿主显示诊断|xdpyinfo经head截断的pipeline返回141|A|下游提前关闭导致SIGPIPE；输出已证明X可用，未当作Docker失败|保留01日志；继续启动|
|首次节点查询|node list初期为空，但topic随后可见|A|初始化/发现时序；等待其他检查完成后普通和无daemon查询复核|15日志列出一致节点，无DDS修改|
|容器静态检索|`rg: command not found`|A|容器未安装ripgrep；使用已有grep/sed完成同一只读审查|09保留错误，11/13完成，不安装包|
|第一次自编诊断|08中clock/odom分组被误标无消息，但辅助字段有实际计数|A|脚本回调将两种数据放在独立列表，标签未引用它们；仅修正本工作区诊断工具并完整重采样|08原样保留；10/14是正式证据，数据环境未改变|
|图形启动|EGL `failed to create dri2 screen`、设备driver警告|B|图形兼容警告；检查GUI进程、ROS节点及消息，不修改驱动/Qt配置|GUI进程和地图正常，无重启|
|RViz|`rviz_imu_plugin/Imu`加载失败|B|安装插件列表无该显示类；没有安装/改配置|RViz仍运行，不影响地图/TF/规划器核查|
|原始增量|raw_updates发现但25秒无数据|B|当前always_send_full_costmap=true，完整模式；结合对应源码分析|完整raw可用，不阻断地图适配|
|候选前沿|探索器未启动，markers无消息|B|仅启动benchmark栈且不点击Start；其配置autostart会运动，未擅自启动|候选仅静态审查，完整端点运行证据待后续授权场景|

不存在需要改Dockerfile、驱动、Nav2参数或反复重启才能继续的情况，未触发C类修复。原始日志均保留，未因局部错误终止其他独立核查。

## 10. 检查覆盖与严重程度

|项目|状态|剩余限制|
|---|---|---|
|B1.0 Docker/GUI/Jazzy启动|RUNTIME_VERIFIED|保留本次运行容器，root X授权已恢复|
|B1.1 ROS图及Nav2生命周期|RUNTIME_VERIFIED|探索器未运行，已明确记录|
|B1.2 占据地图|RUNTIME_VERIFIED|本场景yaw为0，不能声称实测非零yaw|
|B1.3 完整raw代价图/编码/QoS|RUNTIME_VERIFIED|增量DNR；GetCostmap只验证存在和类型，未收响应|
|B1.4 frame/TF/频率/内容更新|RUNTIME_VERIFIED|尚无跨版本冻结/同步实现|
|B1.5 Action定义/服务端/plugin/active|RUNTIME_VERIFIED|请求执行、错误注入、规划结果NOT_RUNTIME_VERIFIED|
|B1.6 候选和派发端点|STATIC_ONLY|候选集合和实际派发坐标NOT_RUNTIME_VERIFIED，markers为DNR|

P1：候选代表点、旧多点MRTSP模型和最终派发点的定义不同，未保证一致；B3比较前必须冻结关系语义，本次未实测它们的数值偏差。P1：镜像未加载独立开发版，后续应显式核对目标版本，而不是默认宿主代码已在运行。P1：需接入raw而不是已有探索器重编码costmap；本次raw已可获取，因此是适配要求而非数据缺失。P1：两图时间和内容版本不同，raw.update_time=0，不可只绑定几何或该元数据字段。

P2：发布频率实测低于配置值，后续新鲜度策略应依据实测窗口并持续监控；GUI非核心插件/驱动警告需由独立环境维护任务决定是否处理。A4发现的缺失风险置零、排序严格弱序和查询策略问题保留在原审查报告，未在B1修复。

## 11. 新增文件、复核和收尾

新增本报告、证据目录和两个独立诊断工具：

- `tools/tag_ch2_b1_map_probe.py`：动态发现并匹配QoS，有限订阅地图、更新、TF、odom、clock和候选marker，直接只读统计；没有导航/控制发布或规划请求。
- `tools/tag_ch2_b1_summarize.py`：从正式JSON生成可审查摘要，不接入ROS，不改变数据。

实际运行方式：

```bash
docker exec -i stupefied_hermann bash -lc \
  'source /opt/ros/jazzy/setup.bash; source /opt/benchmark_ws/install/setup.bash; python3 - --seconds 25' \
  < tools/tag_ch2_b1_map_probe.py
python3 tools/tag_ch2_b1_summarize.py TAG_CH2_B1_EVIDENCE/10_LIVE_MAP_SAMPLES.json
```

两个脚本通过AST语法检查；实际在Jazzy执行采样，摘要复核了两图长度/编码、原始计数之和、frame/几何和TF状态。没有修改核心库或构建配置，因此未把A4回归测试重复当作本阶段ROS接口验证。

收尾容器保持运行，启动终端会话保留（本次执行会话66402）。没有改变机器人导航状态、参数或生命周期。X11 ACL恢复为原授权，容器已有只读Xauthority允许GUI继续连接。宿主benchmark仍仅有开始前既存的Dockerfile修改和备份；独立探索器仍仅有既存的两份未跟踪报告，均未更改。本阶段生成的正常运行日志可由既有挂载写入benchmark的logs/results；未修改其源码或配置。

## 12. B2/B3准入和最小后续步骤

**PARTIALLY_READY_FOR_B2**，逐项依据：

1. 有效占据图：已取得，长度和−1/0—100编码实际验证。
2. 原始Nav2全局代价来源：已找到并收到完整raw，uint8及特殊编码实际验证，当前不需重构Docker或构造增量缓存。
3. 两图坐标系：均为map，几何覆盖相同、TF可用；时间不相同，需B2快照契约。
4. 候选端点语义：静态已明确字段差别及派发偏移，尚无运行候选快照/统一代表点契约，故不标完全就绪。
5. 规划Action：实际名称、插件和active已确认，use_start字段在本机Jazzy定义中存在；执行成功性按任务要求未验证。

下一阶段最小工作：先决定使用哪一版探索器及代表端点；实现只读占据/raw适配与不可变快照外壳，保留各自版本和时间；明确候选快照输出及来源版本。需要运行候选提取时，另行约定不主动导航的采集方式，或取得受控启动授权。B3之后才实现明确start/goal的Action client、错误分类、deadline、返回端点偏差和过期结果处理。现有地图通路不需要修改Dockerfile、Nav2参数或重建镜像。

本次B1核查结束，保留现场，停止后续开发。
