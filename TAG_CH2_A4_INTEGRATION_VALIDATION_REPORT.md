# TAG_CH2-A4 环境风险模块整体集成与验收报告

日期：2026-10-31。所有新地图数据均为 **Synthetic validation snapshot**。本报告没有使用真实ROS运行数据，也不构成论文正式探索实验结果。

## 1. 验收结论与修改范围

A1—A3.3纯C++环境风险链路通过本次整体验收。现有9项CTest重新构建并通过；新增集成测试后，普通与ASan/UBSan均10/10通过。144条有向关系正常完成，包含有效及缺失状态，完整走廊集合与参考枚举一致，正反向、重复调用和独立线程结果一致。

本次**没有修改任何核心源文件或头文件**。统一访问代价、DP、敏感性、精化及A1—A3.3的公式与状态含义保持原状。仅新增 `test/test_tag_ch2_integration.cpp`，并在CMake的测试列表加入 `integration`，对该测试链接 `Threads::Threads`。

决策审查确认既有排序和风险缺失适配尚有问题，因此“环境风险模块通过”不等于“完整决策控制链路已通过”。具体反例保存在 `TAG_CH2_A4_DECISION_AUDIT.md`；按本任务边界未修改决策模块。

## 2. 构建检查、版本和日志

核对以下9个模块的头文件、源文件、测试及CMake登记均存在：geometry、grid_geometry、fast_corridor、occupancy_features、cost_features、risk_features、cost_model、competition、refinement，统一使用 `tag_ch2_` 前缀。

本次工具链：GNU C++ 11.4.0、CMake 3.22.1、C++17；CPU AMD Ryzen 5 4600H，x86_64。普通配置Release（`-O3 -DNDEBUG`），Sanitizer配置Debug（`-g`）。所有目标保留 `-Wall -Wextra -Wpedantic`。未出现编译错误或警告。

本次重新创建 `build/tag_ch2_a4` 与 `build/tag_ch2_a4_sanitize` 构建目录；先完成9项基线检查，通过后再加入集成目标。初始基线普通9/9、0.96秒；ASan/UBSan9/9、26.41秒。最终包含集成测试的普通10/10、1.08秒；Sanitizer10/10、26.57秒，无内存、泄漏或未定义行为报告。不是引用旧阶段结果。

实际命令：

```bash
cmake -S src/tag_ch2_path_refinement -B build/tag_ch2_a4 -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build/tag_ch2_a4 -j2
ctest --test-dir build/tag_ch2_a4 --output-on-failure --output-log TAG_CH2_A4_CTEST.log

cmake -S src/tag_ch2_path_refinement -B build/tag_ch2_a4_sanitize \
  -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON \
  -DCMAKE_CXX_FLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer' \
  -DCMAKE_EXE_LINKER_FLAGS='-fsanitize=address,undefined'
cmake --build build/tag_ch2_a4_sanitize -j2
ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1 \
  ctest --test-dir build/tag_ch2_a4_sanitize --output-on-failure \
  --output-log TAG_CH2_A4_SANITIZER.log

./build/tag_ch2_a4/test_tag_ch2_integration TAG_CH2_A4_ARTIFACTS --benchmark
```

完整构建输出：`TAG_CH2_A4_BUILD.log`、`TAG_CH2_A4_SANITIZER_BUILD.log`；编译器、平台及完整CMake缓存配置：`TAG_CH2_A4_BUILD_CONFIGURATION.log`（编译器版本也在普通构建日志开头）。基线输出：`TAG_CH2_A4_BASELINE_CTEST.log`、`TAG_CH2_A4_BASELINE_SANITIZER.log`。最终原始CTest输出：`TAG_CH2_A4_CTEST.log`、`TAG_CH2_A4_SANITIZER.log`。独立集成/性能运行输出：`TAG_CH2_A4_INTEGRATION_RUN.log`。CTest每个构建目录的 `Testing/Temporary/LastTest.log` 另保留各可执行程序输出。

## 3. 可复现合成快照与144条关系

占据图：60×60，h=0.5m，origin=(5,-17)，yaw=0.3。默认状态0；`25<=col<34 && 10<=row<50` 为100；其余 `row>=40 && col>=35` 为-1。

代价图：90×90，h=0.4m，origin=(-1,-22)，yaw=0.07。代价 `floor(col/15)*40`；`col>=60 && row>=40` 为255。两幅地图的分辨率、原点和yaw不同，使用A3.2世界坐标匹配。

机器人局部位置为(15,15)。12个合成候选的局部坐标由笛卡尔积生成：x为地图物理宽度的0.15、0.4、0.7、0.85倍，y为0.2、0.5、0.8倍；按row再col编号1—12。全部点通过已有完整坐标变换得到世界坐标。这些节点用于接口验证，并非从真实地图提取的前沿。

固定半宽0.6m、占据阈值65、测试权重(0.4,0.2,0.4)。计算机器人到各候选12条，以及候选间132条非自环有向关系，共144条。每条均直接调用 `compute_corridor_risk()`；不重新实现任何特征统计。

`TAG_CH2_A4_ARTIFACTS/TAG_CH2_A4_SNAPSHOT.csv` 保存两图几何和参数；`TAG_CH2_A4_RELATIONS.csv` 保存144条结果，含端点世界坐标、两种状态、格数、三特征、风险、有效样本数、覆盖率及原因。缺失数值用空字段，不替代为0。

这144表示被评价的关系数量，不表示规划器查询次数。本阶段规划器查询次数为0。

## 4. 正反向、复用和缺失状态检查

对全部144条结果逐一检查完整索引集合与A2.1暴力参考一致；再用同一工作区重复调用并反向调用，比较完整索引、状态、三个特征、风险、采样映射和数量。所有结果一致。只有有效评分被比较，缺失评分保持optional为空。这只验证当前环境特征方向无关性。

另启动4个并发任务，各自拥有独立工作区，共享只读地图，对144条关系分片重算；结果与串行一致。未将同一个可变工作区用于并发写入。ASan/UBSan也执行该测试；没有运行ThreadSanitizer，因此不把此结果解释为通用线程安全证明。

工作区连续切换13×17、17×13（同格数不同形状）、19×11，再切回5×5；与新工作区逐项一致。相同几何下把占据图由全0改为全100、代价图由全0改为全254，索引集合不变，特征及时变为1和1，测试风险由0变为0.8，未复用旧内容。显式从 `UINT32_MAX-1` 启动计数器，经三次计算跨越回绕，generation最终为2，结果无残留。

144条快照关系状态为：VALID=142，NO_VALID_COST=2。额外8个定向用例包括真实零风险、截断、空走廊、无有效代价、代价权重为0仍无有效代价、部分代价覆盖、非法权重、几何不匹配；最后两类明确抛异常。汇总：

|状态/拒绝类型|数量（144条+8个定向用例）|
|---|---:|
|VALID|144|
|TRUNCATED|1|
|EMPTY_CORRIDOR|1|
|NO_VALID_COST|4|
|REJECTED_WEIGHT|1|
|REJECTED_GEOMETRY|1|

真实零风险为VALID且risk=0；截断与空走廊无评分；全255且代价权重为0仍返回NO_VALID_COST。部分覆盖定向案例3个走廊样本中2个有效，coverage=2/3，cost_exposure=0.5，risk=0.2。几何不匹配保持相同总格数而移动origin，A3.1和A3.2均拒绝。统一入口内部直接使用占据图几何生成走廊，没有外部旧走廊参数；因此在底层公开接口验证旧走廊拒绝契约。

`TAG_CH2_A4_STATES.csv` 保留全部8个定向用例及拒绝原因；`TAG_CH2_A4_STATUS_COUNTS.csv` 保留上述数量，未过滤缺失关系。没有发现需要修复的环境风险核心缺陷。

## 5. 性能测量方法

使用100×100、500×500、1000×1000地图。性能场景占据图和代价图几何相同：h=0.1m，origin=(5,-17)，yaw=0.3。占据状态按线性索引i确定：i%7==0为-1，否则i%11==0为100，否则0；代价i%256。节点仍取第3节的比例位置，半宽0.2m。地图宽度随格数改变，所以线段物理长度也改变；不能把结果解释为固定长度走廊只改变地图格数的实验。

每个配置12次测量，`steady_clock`，单位微秒。先完成全部Sanitizer和编译任务，再单独重新执行性能程序，交付CSV来自这次独立运行。未绑核，仍包含操作系统调度、频率和分配器波动。

计时边界：

- 地图构建：包含向量复制、验证型地图对象构造和一次性编码/长度校验；不含生成输入数据。
- cold：每个样本使用新工作区；包含stamp分配及首次圆盘表生成。
- warm：在计时外预热相同关系，复用stamp与圆盘缓存。144条cold批次仅在第一条支付工作区冷启动开销，后续143条自然复用。
- single_total/batch_total：完整 `compute_corridor_risk()`，包括几何、去重、筛选、排序、特征计算、诊断对象及结果保存；包括批次结果vector的reserve。排除CSV写入、基线比较、预热和前次结果析构。
- 分模块：分别调用已有走廊、占据统计、代价统计公开接口。融合只测公开三项加权公式，10000次批量运算除以次数；volatile输入/输出阻止整个表达式被循环外提。它不是包含验证和诊断的独立风险API计时，亚纳秒级算术结果仅作粗略微基准。
- 分模块测量与完整调用不是同一次调用，不能要求其均值严格相加等于总时间。

原始记录468行：`TAG_CH2_A4_PERFORMANCE_RAW.csv`；汇总39行：`TAG_CH2_A4_PERFORMANCE_SUMMARY.csv`。每组提供均值、中位数、p95、最小与最大值。p95采用nearest-rank，12个样本下等于最大值，样本不足以证明稳定尾延迟或整个机器人系统实时性。

## 6. 实测耗时

完整调用，单位μs，每行12次：

|地图|工作区|关系数|均值|中位数|p95|最小|最大|
|---|---|---|---:|---:|---:|---:|---:|
|100×100|cold|144条|24501.260|24449.271|25059.262|24245.897|25059.262|
|100×100|cold|单条|164.435|161.113|179.245|156.322|179.245|
|100×100|warm|144条|24615.042|24445.685|25914.698|24183.148|25914.698|
|100×100|warm|单条|158.037|156.037|172.746|155.561|172.746|
|500×500|cold|144条|116080.083|115129.026|125026.583|113108.931|125026.583|
|500×500|cold|单条|848.221|764.419|1263.791|757.869|1263.791|
|500×500|warm|144条|115306.968|114177.998|125425.348|113260.760|125425.348|
|500×500|warm|单条|747.687|746.692|754.769|744.013|754.769|
|1000×1000|cold|144条|228646.113|228402.680|233655.491|225936.625|233655.491|
|1000×1000|cold|单条|1976.852|1710.606|3404.989|1668.400|3404.989|
|1000×1000|warm|144条|234849.271|232235.294|275951.597|226552.716|275951.597|
|1000×1000|warm|单条|1510.098|1492.530|1632.868|1477.904|1632.868|

分阶段均值，单位μs；除地图构建外为warm单关系：

|地图|地图构建校验|走廊生成|占据及未知|导航代价|融合算术/次|
|---|---:|---:|---:|---:|---:|
|100×100|5.616|73.214|0.267|84.251|0.000767|
|500×500|293.278|346.659|1.143|397.678|0.000781|
|1000×1000|1382.581|692.835|2.505|787.623|0.000754|

本场景主要耗时来自走廊生成和逐中心双地图变换/采样。占据与未知同遍历，融合开销很小。144条warm均值约24.6ms、115.3ms、234.8ms；1000×1000的warm批次p95约276.0ms，不能据此宣称144条在线计算满足实时性。cold与warm批次差异不稳定，未报告稳定加速倍数。没有发现每条关系重新构造或全量校验地图的行为；批次复用已验证地图对象和工作区。

## 7. 计算量与内存

以下为144条关系合计的统计（各重复样本相同）：

|地图|Supercover格数|扩展尝试次数|去重候选数|最终格数|
|---|---:|---:|---:|---:|
|100×100|12796|627004|74972|29508|
|500×500|61676|3022124|335692|140628|
|1000×1000|122776|6016024|661592|279528|

这说明计算量不能仅用最终格数衡量；扩展访问次数明显更高，排序也包含在走廊计时中。核心理论开销仍为中心线遍历+圆盘扩展去重+候选距离筛选+最终排序，之后两次O(N_B)特征遍历和O(1)融合。

内存按实际vector容量及sizeof计算，单位byte，记录于原始CSV；不声称是进程RSS或峰值堆内存：

|地图|Stamp容量|圆盘缓存容量载荷|单条索引容量|单条映射容量|144条索引容量|144条映射容量|144条结果保留估计|
|---|---:|---:|---:|---:|---:|---:|---:|
|100×100|40000|1024|2048|3072|357888|472128|906912|
|500×500|1000000|1024|8192|14592|1677312|2250048|4004256|
|1000×1000|4000000|1024|16384|28992|3354624|4472448|7903968|

本性能场景R=ceil(0.2/0.1)+2=4，共49个圆盘偏移；其vector容量64，故偏移载荷1024byte。Stamp为4WH byte。两幅地图数据数组合计约2WH byte，另加地图对象常数空间。

“结果保留估计”计入每个RiskFeatureResult对象本体、索引及映射向量容量、诊断字符串容量+1。它不包括分配器元数据、unordered_map桶、临时Supercover/候选向量，也不包括测试程序为重复一致性比较额外保存的一份基线结果；本测试在批次比较时实际还有这一份基线，因此工具峰值内存高于表中一批结果。保守字符串计数可能包含内联存储，故仅作容量分析。

1000×1000同时保存144条结果约7.90MB，其中映射诊断向量约4.47MB，占56.6%，已是明显开销；再加stamp约4MB、地图约2MB，常驻有效载荷约13.9MB，尚未计上述临时项。当前按约束保留诊断字段，未修改接口。后续可在适配层逐条持久化需要的数据，避免跨快照长期保留全部逐格映射；若确需精简诊断接口，应另立任务。

不同半宽会积累不同半径的圆盘缓存，尺寸改变时清空。当前测试固定半径，不代表多半径长期运行的内存上界。后续需用实际半宽分布检查总缓存开销。每线程各有stamp，线程数增长时此部分按线程数增加。

## 8. ROS2接入前接口审查（只读）

本机独立探索器位于 `/home/robot/frontier_exploration_ros2_tagch2_dev`。本次仅阅读，未运行ROS节点或订阅实际地图。

### 占据地图

`frontier_explorer_node.hpp:58` 及 `frontier_explorer_node.cpp:460,1070` 使用 `nav_msgs::msg::OccupancyGrid`；`OccupancyGrid2d::map()` 能取得原消息，提供width、height、resolution、origin pose、int8数组、header.frame_id和header.stamp。需要由适配器从四元数读取yaw并验证平面姿态、有限数和数组合法性，每张不可变快照只构建一次ValidatedOccupancyGrid。

特别注意：现有 `frontier_types.hpp:96` 附近的mapToWorld/worldToMap仅平移缩放，没有yaw。A1—A3.3支持旋转，但不能因此假定旧前沿生成逻辑也支持非零地图yaw；后续应验证候选世界坐标，适配器应复用本模块完整变换，不能照搬旧辅助函数。此处未修改探索器。

### 全局导航代价地图

现有 `frontier_explorer_node.hpp:59,147` 和 `frontier_explorer_node.cpp:570,1132` 订阅 `global_costmap/costmap`，消息同为OccupancyGrid。它不能直接作为本模块的原始0—255代价输入。现有封装也把障碍编码表示为100、未知为-1。

已核对官方Nav2 **humble分支** [Costmap2DPublisher实现](https://github.com/ros-navigation/navigation2/blob/humble/nav2_costmap_2d/src/costmap_2d_publisher.cpp)：常规costmap话题将原始1—252压缩到1—98，并将253/254/255映射为99/100/-1；`costmap_raw` 使用 `nav2_msgs::msg::Costmap` 原样复制uint8数组。该压缩是有损的，简单乘254/100或转为uint8不能恢复原始代价。

后续优先接收原始Costmap消息，或使用返回同类数据的GetCostmap服务；本阶段没有实际调用。其[消息定义](https://github.com/ros-navigation/navigation2/blob/humble/nav2_msgs/msg/Costmap.msg)和[元数据定义](https://github.com/ros-navigation/navigation2/blob/humble/nav2_msgs/msg/CostmapMetaData.msg)提供header、uint8数组、size_x/size_y、resolution、origin，以及map_load_time/update_time字段。官方publisher分支中的不同发布路径对时间字段的赋值并不完全相同，适配器不能假定所有字段一定非零；应保留header时间及本地单调版本号并验证实际运行配置。

这些是静态源码审查结论，不是本机实际话题、编码或更新周期的运行实测。实际部署必须确认消息类型、命名空间、QoS、编码来源和完整/增量更新策略。若只能获得重编码数据，应明确另行规定转换及量化误差契约，不能声称精确保留当前原始代价特征。

### 候选和机器人

`frontier_types.hpp:316` 附近提供centroid、center_point、start_world_point、可选goal_point和size；`FrontierSnapshot` 提供frontiers、signature、各地图generation及robot_map_cell。节点 `getCurrentPose()`（`frontier_explorer_node.cpp:1167`）从global_frame到robot_base_frame的TF取得当前位置，但返回Pose，丢弃TF header时间，适配层需要保留对应frame和时间。

`frontier_explorer_core_dispatch.cpp:86,149,165` 可取得抑制过滤后的当前集合和选定序列；`frontier_explorer_core_frontiers.cpp:625` 转交MRTSP序列构造。当前FrontierCandidate没有稳定独立ID，应在冻结快照内分配候选编号，并绑定signature/候选版本。要明确成本模型端点到底采用center_point、start_world_point还是可达goal_point，统一风险和实际查询的端点语义；可选goal_point缺失时不可悄悄改用另一个点。

### 最小快照方案

保持核心GridGeometry不变，在ROS适配层增加只读快照外壳：占据图及版本、原始代价图及版本、两个frame_id/header时间、必要TF及其时间、机器人位姿/时间、冻结候选列表及版本、风险参数版本。候选还应记录来源raw-map/decision-map版本。

单次批次冻结这些对象并共享不可变所有权；同一批144条关系都使用同一组指针和版本。两图frame一致或通过选定时刻TF统一坐标后才可评价；不同更新时间需有明确最大时差/新鲜度策略，该策略留给集成阶段配置。来源地图/候选版本改变时重建关系，不能复用旧结果。查询期间更新不改写正在计算的对象，规划返回时比较完整token，不一致则丢弃旧结果并重算。

当前完整几何绑定严格比较width、height、resolution、origin.x/y、yaw（`grid_geometry.cpp:175`）；它不包含frame_id、内容版本、时间或候选来源。相同几何的新内容不会被几何检查拒绝，这是几何检查的职责边界，不能拿它替代快照同步。现有SnapshotToken仅含map/candidate/parameter版本，后续需通过复合map版本或新外壳把代价图版本也纳入一致性检查。未实现同步系统。

## 9. 决策模块兼容性审查

源码位置：`tag_ch2_refinement.cpp`。

|审查项|实际行为|后续处理|
|---|---|---|
|是否遍历全部有限关系|是，159—166行遍历全部非自环、未attempted且有限代价关系|按最新版策略明确正常候选池|
|缺失风险是否置零|是，170行缺失RiskMap条目用0|先引入状态适配与显式缺失策略|
|当前最优序列筛选|没有；入口没有该序列参数|从当前最优序列提取未精化关系|
|正常/备用查询模式|只有敏感性tier，无显式模式；后续直接取首项|分别定义触发条件、排序键和回退行为|
|排序严格弱序|不满足；136—147行两两epsilon比较产生传递性反例|决策集成前修复比较规则并补性质测试|

具体三元素反例保存在 `TAG_CH2_A4_DECISION_AUDIT.md`。A4未对这些输入执行违反sort前提的排序，未修改比较器，也没有重写DP、认证和预算控制。原9项测试通过只说明既有回归保持，不消除本次静态审查发现的问题。

## 10. 交付文件和补丁验证

- 集成源码：`src/tag_ch2_path_refinement/test/test_tag_ch2_integration.cpp`。
- 必要CMake修改：仅新测试与线程链接。
- 本报告与 `TAG_CH2_A4_DECISION_AUDIT.md`。
- `TAG_CH2_A4_ARTIFACTS/` 下的SNAPSHOT、RELATIONS、STATES、STATUS_COUNTS、PERFORMANCE_RAW、PERFORMANCE_SUMMARY六个CSV。
- 第2节所列完整构建、配置、CTest、Sanitizer及运行日志。
- `TAG_CH2_A4_INTEGRATION.patch`：包含新增测试完整代码和CMake修改的统一差异补丁，已对当前树执行 `patch --dry-run -R -p1` 通过；不是路径/哈希清单。

可单独重跑集成测试：`ctest --test-dir build/tag_ch2_a4 -R test_tag_ch2_integration --output-on-failure`。无CLI参数时，CSV写入该构建目录的 `tag_ch2_a4_artifacts/`；正式交付CSV来自第2节带根目录输出参数的独立Release运行。异常时工具保存 `TAG_CH2_A4_FAILURE.txt` 及错误原因，全部几何输入由固定源码重建。本次没有环境模块失败记录。

外部两个仓库状态与开始时一致：探索器只有既存的两份未跟踪报告；benchmark既存Dockerfile修改和备份均保持。未执行Git清理、重置或删除命令。

## 11. 最终验收及后续优先级

1. **A1—A3.3整体通过本次纯C++验收**：重新构建、全部回归、Sanitizer、多关系、方向、缺失、几何绑定、工作区与内存/耗时检查均完成。
2. **具备进入ROS适配及真实查询准备开发的基础，但尚不具备直接进行完整真实Nav2查询链路验收的条件**：数据适配和决策风险消费尚未完成。A4没有发起规划查询。
3. 下一阶段必须完成：原始导航代价数据通路与编码验证；frame/yaw/TF和不可变快照绑定；候选ID、端点语义及来源版本；有状态风险到决策接口；单独决策集成任务中的当前序列筛选、正常/备用模式和严格排序规则；之后再实现带版本核对的规划请求与返回验证。
4. 未解决问题优先级：P0为排序严格弱序与缺失风险置零；P1为原始代价编码、地图/候选/TF快照一致性和最新版查询候选/模式；P2为逐格诊断存储、多半径缓存长期内存及真实负载性能。P0/P1应在完整在线决策接入前解决，P2需按真实负载评估。

本阶段完成后停止；未开展Nav2查询、在线目标接管或正式论文实验。
