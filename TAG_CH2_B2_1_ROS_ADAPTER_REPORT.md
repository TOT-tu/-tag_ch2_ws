# TAG_CH2-B2.1 真实ROS2双地图适配与不可变地图快照报告

日期：2026-11-02。任务范围为独立地图适配、快照管理及只读风险验证；未部署或修改探索器决策，未执行B2.2、B3、D-Fix、Nav2规划请求或在线探索。

## 1. 结果与保护范围

B2.1已完成Jazzy构建、合成ROS消息单元测试、原A1—A4回归、ASan/UBSan及真实bookstore地图验证。最终30秒采样建立30个有效双地图快照，计算150条人工测试关系，150次同快照重复计算全部一致；收到后续地图后，旧快照逐格内容和风险结果仍完全一致。

独立探索器开发副本保持 `tag-ch2-dev`、HEAD=`575296bccc84bd741548bb2d92fa227d22fee75b`、工作区干净；没有重新复制、编译或部署它。原benchmark源码、Dockerfile、旧开发版、Nav2、SLAM Toolbox及tag_ch2_refinement.cpp未修改。原有29个核心头文件/实现/测试文件的SHA-256全部与本阶段开始时一致。

对核心包仅修改CMake安装导出配置，新增纯CMake配置模板；数学核心没有ROS类型或ROS依赖。适配层单向依赖核心，不改A1—A4公式或状态。

## 2. 环境和构建通路

宿主机为Ubuntu22.04/GNU C++11.4，仅安装 `/opt/ros/humble`，有ament_cmake和colcon，但没有宿主Jazzy。宿主只用于纯C++核心回归，不作为Jazzy接口验收环境。

开始时没有运行的benchmark容器，已有镜像 `autonomous-exploration-benchmark:jazzy-harmonic`，ID：

`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`

按已验证命令、跳过构建，启动一次bookstore：

```bash
cd /home/robot/autonomous-exploration-demo-benchmark
xhost +si:localuser:root
BENCHMARK_DOCKER_SKIP_BUILD=1 QT_QPA_PLATFORM=xcb ./docker.sh bookstore
```

实际容器：`elegant_knuth`，ID=`fed1ce8951ccf8c0f349a561ad35861dece923543ad33f63141bd8651741769c`。容器使用ROS2 Jazzy、GCC13.3、ament_cmake2.5.6、nav_msgs5.3.8、nav2_msgs1.3.13、rclcpp28.1.21和rmw_fastrtps_cpp。

没有假定docker.sh自动挂载开发源码。使用受控 `docker cp`，只把两个源码包提供到容器独立工作区：

```text
/opt/tag_ch2_b2_1_ws/src/tag_ch2_path_refinement
/opt/tag_ch2_b2_1_ws/src/tag_ch2_ros_adapter
```

两包都在该目录用同一Jazzy/GCC13工具链重新编译，未复制宿主二进制。源码完整哈希清单22/23已cmp一致。正常build/install和Sanitizer的build-sanitize/install-sanitize分开，未覆盖 `/opt/benchmark_ws`。

核心仍是普通CMake包，导出 `tag_ch2::tag_ch2_core`，由适配包 `find_package(tag_ch2_path_refinement CONFIG)` 引用。实际配置路径为 `/opt/tag_ch2_b2_1_ws/install/tag_ch2_path_refinement/lib/cmake/tag_ch2_path_refinement`。核心没有注册为ament运行包，故 `ros2 pkg prefix tag_ch2_path_refinement` 返回Package not found不表示链接失败；CMakeCache及真实链接命令证明使用了新工作区核心静态库。适配包 `ros2 pkg prefix` 正常指向独立工作区install。

## 3. 新增和修改文件

新增 `src/tag_ch2_ros_adapter/`：

- CMakeLists.txt、package.xml：独立ament包，声明nav_msgs、nav2_msgs、rclcpp和核心依赖；
- include/tag_ch2_ros_adapter/tag_ch2_map_adapter.hpp；
- include/tag_ch2_ros_adapter/tag_ch2_map_snapshot.hpp；
- src/tag_ch2_map_adapter.cpp：两种完整消息适配；
- src/tag_ch2_map_snapshot.cpp：版本、epoch、frame/时间检查与冻结；
- src/tag_ch2_snapshot_probe.cpp：有限时长只读订阅/风险验证节点；
- test/test_tag_ch2_map_snapshot.cpp：14组综合单元测试；
- tag_ch2_adapter_usage.md：接口契约和使用说明。

必要的核心构建修改：

- CMakeLists.txt：公开C++17能力，安装export target和CMake包配置；
- 新增cmake/tag_ch2_path_refinementConfig.cmake.in，不引入ROS依赖。

交付另含本报告、证据目录和真正包含新增代码的 `TAG_CH2_B2_1_ROS_ADAPTER.patch`（1310行），已对当前源码执行反向dry-run验证通过。

## 4. OccupancyGrid适配

`adapt_occupancy_map()` 读取width、height、resolution、origin.position/orientation、frame_id、header.stamp、map_load_time及data，构建实际const的ValidatedOccupancyGrid并保留元数据。

复用核心几何和编码校验：尺寸/分辨率、物理范围、乘积安全、长度和占据编码均明确拒绝非法输入；不允许负值小于−1或编码大于100。消息data深复制，随后修改调用者消息不会改变内部网格。

原点x/y/z、四元数四分量必须有限。四元数范数与1的差及yaw-only的x/y分量分别要求在1e−9容差内；拒绝零四元数、明显非单位姿态及非平面倾斜。未归一化、未裁剪或默默修复输入。yaw按完整四元数公式atan2计算，不假定为0。z为有限的平行XY平面高度，保存在元数据并参与内容比较；核心仍使用XY投影。原四元数四分量也完整保留。

frame_id不能空或全空白，不做名称猜测/修正。时间必须非负且nanosec<1e9，转换为int64纳秒；当前仿真范围可安全表达。原点/四元数错误、非法时间或地图数据错误抛invalid_argument，其他范围/数值异常沿用核心明确异常。

## 5. 原始Costmap适配

`adapt_raw_costmap()` 仅接受 `nav2_msgs::msg::Costmap`。读取并保留frame、header时间、size_x/size_y、resolution、origin、map_load_time、update_time和uint8数组，复用ValidatedCostGrid构造。

uint8静态类型限定0—255，不做缩放/重新编码。0—254仍由A3.2计入有效导航代价，255仍为未知/无信息。单元测试验证全部256种编码及消息修改后的深复制隔离。

没有从重编码OccupancyGrid构造导航代价的重载，也没有CostmapUpdate入口。验证节点默认订阅 `/global_costmap/costmap_raw`，拒绝误配置为常规 `/global_costmap/costmap`。只支持完整地图，不能把局部增量当成完整图；若未来只提供增量，需另行设计完整初始化和增量一致性处理。

两订阅使用RELIABLE、TRANSIENT_LOCAL、KeepLast(10)，与本次实际发布者的可靠性及durability匹配；发布者运行CLI显示深度UNKNOWN，没有将订阅端深度10冒充发布端实测深度。

load/update为0是合法元数据，实际采样也为0；新鲜度依据header.stamp，不使用update_time冒充版本。

## 6. 不可变快照和内容版本

`MapSnapshotStore` 在mutex下串行接收和capture。返回链路均为 `shared_ptr<const ...>`；记录和快照字段本身为const；实际网格由 `make_shared<const Validated...>` 创建，没有store内部可变别名。核心只读访问器不暴露数组写权限。

每个MapRecord保留：网格、frame/原始姿态/时间元数据、该图接收版本、内容版本、epoch、接收时仿真时间。MapSnapshot保留两记录、全局单调快照ID、epoch、capture仿真时间和两图时间差。

接收版本：每次带合法观察时间的消息尝试递增，包括随后被拒绝的地图输入。拒绝会抛异常并清空该流当前记录，避免把旧合法图伪装为最新输入；历史快照不变。内容版本只在合法地图的完整几何/frame/z或逐格数据改变时递增，header/load/update时间改变不更新内容版本。

内容比较直接检查GridGeometry全部字段、frame、z及每个栅格值，没有仅凭hash判相等的问题。相同内容共享原不可变网格，但建立新的时间/接收记录。不同内容创建新网格；旧快照继续持有旧对象。uint64计数器递增检查溢出，不允许静默回绕。

接收、校验和内容比较成本为每条地图消息O(WH)，不是每条关系O(WH)。从快照计算风险仍直接调用原A3.3入口并复用FastCorridorWorkspace，没有重复实现占据、未知、代价或风险公式。

## 7. frame、新鲜度和时间epoch

capture的明确状态包括：VALID、WAITING_FOR_OCCUPANCY、WAITING_FOR_COST、FRAME_MISMATCH、STALE_OCCUPANCY、STALE_COST、TIMESTAMP_SKEW、FUTURE_OCCUPANCY、FUTURE_COST。仅VALID提供快照；拒绝状态不提供伪有效网格对。不同frame不混算，不实现TF重采样。

保存 `delta_ns=abs(occupancy_stamp_ns-cost_stamp_ns)`，允许不相等。FreshnessPolicy可分别配置两图最大年龄、最大时间差、未来时间容差；库的年龄和时间差上限也支持nullopt显式关闭。参数必须非负。边界相等接受。

验证节点默认：占据年龄5s、代价年龄5s、两图时间差2s、未来容差0.25s。此为诊断接收策略，基于B1约0.3s/0.667s发布周期留出多周期及传输余量，不是论文数学参数；真实节点可用ROS参数覆盖。本次真实两图delta范围0.01—0.52s，未因为要求严格等时而丢弃合法数据。

观察到仿真时间回跳时epoch递增，并同时清空两当前记录，必须收到新一对后才能capture。验证节点另用ROS负向clock-jump callback即时调用notify_time_reset，回调中不再次读clock，避免时钟锁重入。旧历史对象不被修改；跨epoch即便数据相同可继续共享const内容，但新记录/快照有新epoch。接收和内容计数保持单调，内容完全相同时不会仅因epoch变化而虚增内容版本。

`is_current_epoch()`只检查epoch，不表示“最新地图版本”或重新判断旧快照新鲜度。旧快照可用于历史复算；当前工作需重新capture，后续查询返回时仍要核对完整地图/候选/参数版本。调用者不得从不同快照拼装地图对。

时间回跳和旧epoch queued消息隔离在合成单元测试验证；本次真实采样epoch为0，没有操作Map Reset或人为跳时。消息本身不带发布者epoch，因此任意迟到消息若带看似当前的时间，不能仅凭header证明来源epoch；这属于后续系统级reset/同步契约，未声称实现完整在线同步系统。

## 8. 单元测试与回归结果

适配包单一CTest内含14组检查，全部通过：

1. OccupancyGrid转换、原始姿态/时间、非零yaw和消息修改深复制隔离；
2. 完整raw转换及全部0—255编码；
3. 非法尺寸、分辨率、数组过短/过长、−2/101编码拒绝；
4. 非有限原点、零/非单位/倾斜/NaN四元数、空frame、非法时间拒绝；
5. 缺图状态及FRAME_MISMATCH；
6. 两图delta、相等边界、过期、未来消息、时间差过大及非法策略；
7. 接收版本与内容版本区分、相同数据指针复用、新消息不改变旧快照；
8. width/height同格数换形、分辨率、原点、yaw等几何变化进入内容版本；
9. 非法输入计接收次数、使当前流失效且不破坏旧数据；
10. 仿真时间回跳、两流隔离、旧快照可读、旧时间戳future防护；
11. A3.3真零风险与截断/空/无有效代价区分，三特征示例得到风险0.4；
12. 显式clock-jump通知清空并隔离两流；
13. 不同分辨率、原点、yaw的双地图沿用原空间匹配，完整映射索引为{75,55,35}；
14. 两接收线程分别100次提交、版本准确且内容版本保持1。

结果来自本次执行：

|环境|核心回归|适配包|时间|
|---|---|---|---|
|宿主纯C++ Release|10/10|不冒充Jazzy测试|1.04s|
|Jazzy GCC13 Release|10/10|1/1，含14组|1.07s + 0.01s|
|Jazzy ASan/UBSan Debug|10/10|1/1，含14组|48.68s + 0.10s|

Sanitizer使用 `-fsanitize=address,undefined -fno-omit-frame-pointer`，测试时ASAN_OPTIONS=detect_leaks=1:halt_on_error=1、UBSAN_OPTIONS=halt_on_error=1。最终构建无编译警告或错误，测试未报告泄漏、越界或未定义行为。没有运行ThreadSanitizer；mutex与并发测试不代表经过TSan证明。真实订阅验证使用普通Release节点，没有将其描述成Sanitizer现场测试。

## 9. 实际构建和运行命令

受控提供源码后，在容器独立工作区执行：

```bash
source /opt/ros/jazzy/setup.bash
cd /opt/tag_ch2_b2_1_ws
MAKEFLAGS=-j2 colcon --log-base log-build-final build --executor sequential \
  --event-handlers console_direct+ --packages-up-to tag_ch2_ros_adapter \
  --cmake-args -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
ctest --test-dir build/tag_ch2_path_refinement --output-on-failure
ctest --test-dir build/tag_ch2_ros_adapter --output-on-failure
source install/setup.bash
ros2 run tag_ch2_ros_adapter tag_ch2_snapshot_probe --ros-args \
  -p use_sim_time:=true -p duration_s:=30.0 \
  -p output_directory:=/opt/tag_ch2_b2_1_ws/evidence/live_final
```

Sanitizer使用相同源码，colcon额外设置 `--build-base build-sanitize --install-base install-sanitize`、Debug、上述CXX sanitizer flags和链接flags，再分别执行两包CTest。

构建/测试日志完整保存在 `TAG_CH2_B2_1_EVIDENCE/`：03/04为宿主基线；08首次构建及错误；09局部修正后构建；10为测试和14组实际输出；13为最终Jazzy构建/回归；14为完整Sanitizer构建/回归；17—20为四份原始LastTest.log；25—28为完整CMakeCache。01/07记录工具链、容器与依赖版本。

## 10. 真实地图与风险结果

最终证据在 `TAG_CH2_B2_1_EVIDENCE/LIVE/`，实际数据来自bookstore ROS消息。所有关系均标记 **Synthetic relation on live ROS map**，不是实际前沿集合，不是正式论文风险有效性实验。

冻结的第一份有效地图对实测为203×138、28014格、分辨率0.05000000074505806；与B1的203×139并不完全相同，适配器没有硬编码B1尺寸。两图frame=map、origin=(−1.2119777442184758,−1.2513419416167366,0)、quaternion=(0,0,0,1)、yaw=0。本次真实非零yaw未出现，由单元测试覆盖。

占据图：未知25202、自由编码0为2626、阈值65占据186，最小−1最大100；raw代价：值0为1726、253为1409、254为314、255为22889、其余1—252为1676，最小0最大255。load/update元数据均为0，header时间分别428.200s和427.700s。完整原始姿态、尺寸、计数和版本保存在tag_ch2_adapted_maps.csv。

最终采样统计：

|指标|结果|
|---|---:|
|占据接收/内容版本|99 / 1|
|raw代价接收/内容版本|46 / 46|
|epoch|0|
|有效快照|30|
|人工关系结果|150|
|VALID风险|60|
|TRUNCATED|30|
|EMPTY_CORRIDOR|30|
|NO_VALID_COST|30|
|同快照重复检查|150/150一致|
|拒绝的地图消息|0|

典型有效样例为世界点(0.76302228521131754,−0.42634192932327863)处的零长度零半宽关系；占据比例0、未知比例0、代价暴露119/254≈0.46850393700787402，测试权重(0.4,0.2,0.4)得到风险≈0.18740157480314962，有效代价覆盖率1。相邻一格的线段也正常得到有效风险。这些“已知自由”栅格仍可能在膨胀导航代价中有非零代价，未为得到零风险而清空代价。

另外构造边界超出、格点顶点无中心、未知角落采样，分别保留截断、空走廊和NO_VALID_COST；缺失比例/评分在CSV为空，不替代为0。真实窗口没有强行制造零风险样例；真零风险与缺失的区分由合成单元测试确认。

占据图99次接收内容保持1，表明重复发布/新时间没有错误改变内容版本；raw46次均有实际完整几何或逐格内容差异，内容版本到46。首快照ID1记录占据rx3/content1、raw rx2/content2；最后ID30为占据rx99/content1、raw rx46/content46。时间差实际范围10ms—520ms，最新一对时间为457.000s/457.010s，capture仿真时间457.300s。

旧快照验证不是仅比较hash：首次有效关系冻结两图逐格值副本，后续新地图继续接收，在测试结束逐格完全比较；并用旧快照再次调用A3.3，完整集合、三特征、风险、采样映射与数量一致。JSON中的old_snapshot_values_unchanged、old_snapshot_risk_unchanged和new_messages_after_freeze均为true。

证据文件：

- tag_ch2_snapshot_versions.csv：175行事件，含每次接收和30次capture的版本/时间/frame；
- tag_ch2_live_risks.csv：150行完整结果，含端点、半宽、状态、特征、评分、覆盖比例及原因；
- tag_ch2_adapted_maps.csv：第一份冻结双地图的完整几何及数据统计；
- tag_ch2_live_summary.json：本次验证结论及计数。

首次验证结果也保留在LIVE_INITIAL（28个快照、140条关系），用于记录增补元数据输出前的真实运行；最终验收数值均以上述LIVE为准。

## 11. 异常处理与现场状态

|现象|定位及处理|影响|
|---|---|---|
|首次新包构建链接签名混用|ament_target_dependencies改用PUBLIC关键字，与目标链接签名一致|仅新包CMake，09后构建恢复|
|ament拒绝robot@localhost邮箱|仅新增package.xml改为语法合法的robot@example.invalid|不改核心package.xml或用户Git身份|
|早期ROS发现/map不可见|进程/数据仍运行，稍后无daemon图查询及真实订阅证明话题存在|未改DDS、未重启|
|ros2 pkg prefix核心找不到|核心为纯CMake非ament索引包；CMake导入路径及真实链接正确|不是依赖构建失败|
|结束后param dump提示Node not found|诊断节点已按30秒设计退出；16号日志保留|不把已结束节点当成运行故障，默认参数可由源码和启动命令核查|
|Gazebo EGL/RViz非核心显示警告|沿B1规范按B类处理，ROS地图/节点可用|未改图形配置或重启|

没有C类环境阻断，没有为获得数据启动探索或让机器人运动。诊断节点没有控制/导航发布者或规划Action client；没有点击界面Start，也没有发送NavigateToPose/ComputePathToPose。

新增X11 root授权在收尾撤销，原授权恢复为本机robot；通过现有只读Xauthority再次验证XOpenDisplay成功，Gazebo和RViz进程继续运行。bookstore容器保留，启动终端会话7612仍保留；没有执行docker stop、清理或镜像重建。适配源码、证据均在宿主工作区保留，容器内构建目录不是长期发布部署。

## 12. 最终问题答复与B2.2边界

- **能从真实ROS消息构建ValidatedOccupancyGrid：能。** 本次实际接收并经长度、编码和姿态检查。
- **能从完整raw Costmap构建ValidatedCostGrid：能。** 直接保存uint8及255语义，没有重编码替代。
- **是否真正不可变：是。** store返回的对象没有可变别名，深复制输入，真实新消息后逐格内容与风险复算验证通过。
- **地图版本、frame和时间是否保存正确：是。** 双流独立rx/content、ID、epoch、header及元数据均保留，delta与新鲜度检查有边界/异常测试；真实epoch=0，回跳在单元测试验证。
- **真实地图能否调用A3.3：能。** 150条人工关系正常完成，包含有效与三类缺失，150次重复一致。
- **是否存在影响B2.2的已知本阶段阻塞：没有发现适配/快照实现或Jazzy构建阻塞。** 但本阶段不是完整同步、候选提取或查询适配：跨frame重采样、增量地图缓存、发布者reset epoch协同、候选/机器人PoseStamped版本与端点语义、决策风险缺失策略仍需相应后续阶段明确。
- **是否可以进入B2.2：具备以当前双地图适配和不可变快照接口为基础继续开发的条件。** 不代表已具备在线目标接管或Nav2规划查询的完整验收条件。

本阶段完成后停止，未自动开展B2.2或其他后续任务。
