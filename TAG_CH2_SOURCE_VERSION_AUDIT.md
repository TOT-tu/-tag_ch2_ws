# TAG_CH2-SOURCE-AUDIT 探索器源码版本一致性报告

日期：2026-11-01。范围：镜像源码、宿主benchmark包、旧开发版及镜像安装证据的只读核查。未启动容器进程、Gazebo、ROS2或bookstore；未构建镜像或程序；未修改任何探索参数和算法。

## 1. 直接结论

1. **Docker镜像源码与宿主benchmark包源码完全一致。** 按相对路径和SHA-256比较67个文件，没有仅一侧存在、内容不同或执行位不同的文件；源码目录结构也一致。Git管理元数据及运行日志另行排除，详见第3节。
2. **B1的dispatch.cpp差异来自旧开发版，不来自宿主benchmark版。** 镜像与宿主benchmark的 `src/frontier_explorer_core_dispatch.cpp` 哈希相同；旧开发版该文件只改了两行缩进，不改变目标派发逻辑。
3. 旧开发版有4个额外文件、7个同路径不同内容文件。前沿提取、候选结构、目标点选择及MRTSP算法源码保持相同；变化主要是跨发行版兼容、launch布尔覆盖、Marker/状态日志、文档和版本元数据。
4. **推荐以当前镜像为证据基准，从已确认完全相同的宿主benchmark包复制后续开发副本。** 无需为了取得相同源码再次从镜像复制，也不建议直接用旧开发版替代基准。
5. `/home/robot/frontier_exploration_ros2` 当前不存在，具备安全新建副本的前提。本次只检查并推荐，**没有创建、覆盖或修改该目录**。
6. Docker实际运行新开发版需要在Jazzy环境构建独立overlay，并让启动探索器的进程最后加载该overlay。当前镜像不会自动加载宿主新代码。

## 2. 路径确认和非运行提取

版本A镜像：`autonomous-exploration-benchmark:jazzy-harmonic`。

```text
image ID:
sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59

镜像源码：
/opt/benchmark_ws/exploration_packages/frontier_exploration_ros2
```

先在宿主benchmark项目内搜索package.xml，并检查包名确认为 `frontier_exploration_ros2`，确认版本B实际路径为：

```text
/home/robot/autonomous-exploration-demo-benchmark/exploration_packages/frontier_exploration_ros2
```

包内另含RViz插件子包，已一并纳入完整递归比较，没有只比较src目录。A、B主package.xml版本均为1.6.0。

开始时Docker只有两个已退出的hello-world容器，没有benchmark运行容器，也没有同名检查容器。创建本次专用检查容器：

```bash
docker create --name tag_ch2_source_audit --entrypoint /bin/true \
  autonomous-exploration-benchmark:jazzy-harmonic
docker cp tag_ch2_source_audit:/opt/benchmark_ws/exploration_packages/frontier_exploration_ros2 \
  /tmp/tag_ch2_source_audit.NbgFeB/image_source
```

实际容器ID：`d8060c068633ffed7991a520ea591943540cb25d23121756bdd06f4e52d9ae54`。提取前后均为 `Status=created, Running=false, StartedAt=0001-01-01T00:00:00Z`。未执行docker start/run/exec，连/bin/true也没有运行。

证据：`TAG_CH2_SOURCE_AUDIT_EVIDENCE/00_PREFLIGHT.log`、`01_IMAGE_EXTRACTION.log`。镜像未改变，源码提取到独立临时目录。完整提取快照另已归档，避免报告依赖临时目录长期存在。

## 3. 完整比较规则与独立复核

审计工具：`tools/tag_ch2_source_version_compare.py`，只读遍历输入树，输出相对路径、文件种类、SHA-256、大小、执行位和符号链接目标，按内容及路径比较；不使用mtime或文件名相似性判断版本。

纳入所有非排除目录的普通文件和链接，包含隐藏的CI文件、文档、LICENSE、插件源码/描述、测试、srv及配置。遇到链接记录链接目标，不盲目跟随外部目录；本次源码清单中67项均为普通文件。A、B无不同执行位、链接或空目录差异。

实际包含：29个.cpp、17个.hpp、2份CMakeLists.txt、2份package.xml、3个launch .py、1个params.yaml、1个.rviz、1个.srv，以及11个其他文档/CI/描述文件。本包没有.h文件；不是漏查该后缀。

单独排除：`.git`、`build`、`install`、`log`、`logs`、`__pycache__`、`.pytest_cache`。实际排除情况：

|树|实际排除项|说明|
|---|---|---|
|镜像A|.git|子模块Git指针文件，不是算法源码|
|宿主B|.git、log|同一子模块指针及colcon日志|
|旧开发版|.git、log|独立Git管理目录及日志|

A和B的.git都指向 `../../.git/modules/exploration_packages/frontier_exploration_ros2`。即使内容相同，复制独立开发包时也不应保留该指针，否则它会关联到不适用的位置。本次没有把生成日志差异认定为算法差异。源码包之外的镜像install/build另作安装来源核查，不混入源码一致性结论。

独立复核：原生 `sha256sum -c` 分别验证A、B全部67个文件均成功；原生 `diff -qr` 使用相同排除规则返回0；两份“相对路径+哈希”清单经cmp逐字节相同，清单本身SHA-256均为：

```text
270f0bfecb44ef4f285c4f4748488e1dc8ce6a6ef0304cfc400db15b4bcbd442
```

证据目录 `IMAGE_vs_BENCHMARK/` 包含A/B_manifest.json、A/B_SHA256SUMS、comparison.json、differences.csv及content.diff。该content.diff为空，CSV只有表头，这是“无差异”的实际结果，不是省略内容。

审计脚本首次使用了Python3.11的file_digest接口，而宿主为Python3.10；已只在审计工具内改为标准分块SHA-256并重跑。结论均来自成功重跑，并由原生工具交叉验证，未修改任何被审计文件。

## 4. 镜像A与宿主benchmark版B的结果

|项目|结果|
|---|---:|
|A文件数|67|
|B文件数|67|
|仅A存在|0|
|仅B存在|0|
|共同文件内容不同|0|
|执行位不同|0|
|非排除目录结构不同|0|

对前沿提取、候选结构、目标点选择、目标派发、MRTSP访问代价、ROS接口、配置和构建配置，A/B之间均**没有源码差异**。这意味着可以建立内容等价的开发基准，但不代表整个系统已经完成论文后续集成或消除A4/B1记录的接口问题。

特别核查dispatch：

```text
镜像A / 宿主B src/frontier_explorer_core_dispatch.cpp:
14cb106d11c478d2f347487e8991c162dee9a017ecd80a30cd30b69cb494e91c

旧开发版同文件:
c13125bf1189b42fb6ef774bd03d02f525d44eb05a359c1c03f1ba856d8d8d64
```

额外检查包外实际运行配置：镜像和宿主的 `config/frontier_exploration_ros2/` 两份配置也完全相同；镜像entrypoint.sh和launch.sh与宿主相应文件diff均返回0。证据见 `EXTERNAL_RUNTIME_CONFIG/` 和 `11_LAUNCH_AND_DISPATCH_CROSSCHECK.log`。此项未扩大成整个benchmark仓库一致性声明；Dockerfile已有修改与本次探索器包源码结论分开处理。

## 5. 旧开发版与镜像基准的完整差异

旧版路径：`/home/robot/frontier_exploration_ros2_tagch2_dev`。A为镜像，C为旧开发版，A=67文件、C=71文件。

### 5.1 仅镜像A存在

无。

### 5.2 仅旧开发版存在

|相对路径|性质/影响|
|---|---|
|CITATION.cff|引用元数据，不进入探索算法|
|TAG_CH2_CORE_VALIDATION_REPORT.md|旧验收报告，不进入编译|
|TAG_CH2_SOURCE_AUDIT.md|旧审查报告，不进入编译|
|include/frontier_exploration_ros2/nav2_compat.hpp|新增Nav2结果字段检测/提取模板，影响跨发行版编译与异常信息适配|

### 5.3 两边都有但内容不同的文件

|相对路径|具体差异|影响|
|---|---|---|
|README.md|引用、版本说明、Humble兼容说明等文档更新|不直接改变执行算法|
|include/frontier_exploration_ros2/frontier_explorer_core.hpp|build_dispatch_goal_pose声明参数缩进|无接口/ABI或逻辑变化|
|launch/frontier_explorer.launch.py|新增_parse_optional_bool；autostart和control_service_enabled由字符串转换为bool，识别true/false、1/0、yes/no、on/off，非法值拒绝|改变launch参数类型/错误处理；涉及后续静止诊断启动策略时应单独评估|
|package.xml|版本1.6.0→1.6.1，描述增加Humble|包元数据变化，依赖条目不变|
|src/frontier_explorer_core_detail.hpp|status_to_string改为GoalStatus具名状态+数字；新增对应include|状态诊断日志变化，不改变状态机条件|
|src/frontier_explorer_core_dispatch.cpp|两行缩进变化|目标派发算法不变|
|src/frontier_explorer_node.cpp|加入nav2_compat；Marker加统一stamp及frame_locked；结果错误字段改为检测式提取|可视化TF语义及跨版本Nav2结果适配变化；不新增或更改ROS消息/服务类型|

完整逐文件代码、文档、新增文件内容差异保存在 `IMAGE_vs_OLD_DEV/content.diff`（含全部新增和修改内容，不只是哈希清单）；专门供代码审阅的精简差异为 `OLD_DEV_RUNTIME_CHANGES.diff`，排除长篇文档但包含新增兼容头文件。

dispatch.cpp唯一代码差异（A→旧版）：

```diff
-  const auto goal_pose = build_dispatch_goal_pose(
-    dispatch_sequence.front(),
+const auto goal_pose = build_dispatch_goal_pose(
+      dispatch_sequence.front(),
     current_pose,
     bypass_min_distance_dispatch);
```

原生忽略空白比较返回0，结合完整diff确认只是缩进。B1已记录“哈希不同”属实，但不能由此推断为派发算法版本不同。

旧版nav2_compat在结果有error_code/error_msg字段时读取原字段，否则返回0/空串；对当前Jazzy有字段的类型，字段提取目的与A一致。没有据此认定兼容层已在所有发行版运行验证。另有引用元数据版本1.6.2与package.xml的1.6.1不一致，因此不能只用README/CITATION的版本号判断实际程序。

### 5.4 按用户要求的功能影响判断

|功能|A与宿主B|旧开发版与A|
|---|---|---|
|前沿提取|完全一致|frontier_search.cpp及相关算法不变|
|候选前沿结构|完全一致|frontier_types.hpp等相同；core头只有缩进|
|目标点选择|完全一致|frontier_policy及core_frontiers相同|
|目标派发|完全一致|dispatch.cpp仅缩进，派发控制逻辑不变|
|MRTSP访问代价|完全一致|mrtsp_ordering.cpp/.hpp及solver相同|
|ROS接口|完全一致|接口定义/话题配置不变；Nav2错误提取、Marker时间及锁帧有差异|
|探索器配置|完全一致|params.yaml、CMake相同；launch布尔覆盖解析有变化|

这些差异不要求替换论文A1—A4模块，但会影响后续接入时的启动参数、诊断和发行版适配。推荐在独立任务中按需求审查迁移单个改动，不能把旧版整包混入基准后仍称其与镜像一致。本次没有迁移任何改动。

## 6. 镜像源码、安装产物与实际加载的区别

本次只用docker cp提取，没有运行ROS。当前没有探索器进程，因此**当前实际加载版本不作运行时确认**。B1历史运行日志只证明当时的Jazzy overlay与进程状态，不能代替本次不存在的运行进程核查。

镜像静态安装证据：

|项目|提取证据|
|---|---|
|入口|/opt/benchmark_ws/docker/entrypoint.sh先source /opt/ros/jazzy/setup.bash，再source /opt/benchmark_ws/install/setup.bash|
|工作区setup|install/setup.bash链入/opt/ros/jazzy，再加载自身local_setup|
|安装前缀|/opt/benchmark_ws/install/frontier_exploration_ros2|
|CMake源目录|CMAKE_HOME_DIRECTORY=/opt/benchmark_ws/exploration_packages/frontier_exploration_ros2|
|CMake安装目录|CMAKE_INSTALL_PREFIX=/opt/benchmark_ws/install/frontier_exploration_ros2|
|CMake配置|CMAKE_BUILD_TYPE为空；不能把它说成Release或Debug|
|可执行文件|install/.../lib/frontier_exploration_ros2/frontier_explorer链接到/opt/benchmark_ws/build/frontier_exploration_ros2/frontier_explorer|
|源码链接|安装的launch、params.yaml、package.xml和源头文件链接到镜像内源码路径|
|核心库|安装lib目录含libfrontier_exploration_ros2_core.so和libfrontier_exploration_ros2_node.so|
|ELF链接|frontier_explorer依赖node库；RUNPATH含镜像build目录与/opt/ros/jazzy/lib|

保存的已编译文件指纹：

```text
frontier_explorer ELF SHA-256:
1aeb1b46028399fdc99a30c194c37c7445a5f18debdc56968f643b8261d3bdac
ELF GNU Build ID:
60d44df1d617f8c2be90d10a8fe8bcbac40a0f69

libfrontier_exploration_ros2_core.so SHA-256:
8306c2daa4b59096d4ed11e3b8c238f350ee6a61f969a253cdefe8be953fd473

libfrontier_exploration_ros2_node.so SHA-256:
069acb705f300ce084c80dfa927f2470d7013604e69d8ef4dddd190ee122d83d
```

证据：04_BUILD_ARTIFACT_EXTRACTION.log、05_INSTALL_AND_LINKAGE.log及归档中的CMakeCache、install_manifest、link命令、安装树与ELF。它们确定了镜像现存产物及构建路径，但没有完整编译输入溯源证明，不能仅凭package.xml、缓存或时间戳严格证明每个ELF必然由当前源码逐字节生成。

当前标准docker.sh只挂载图形授权及logs/results，没有挂载宿主探索器目录。安装链接全部是容器内路径，和宿主 `/home/robot/frontier_exploration_ros2` 没有自动联系。编辑宿主C++不会改变现有镜像的可执行文件或共享库；即使以后挂载源码，C++仍需重新编译，symlink-install也不会自动重新编译。

## 7. 后续开发副本推荐

检查时 `/home/robot/frontier_exploration_ros2` 不存在。本次没有创建它，也没有复制开发源码到该位置。

建议下一次明确授权建立副本时：

1. 再次确认目标不存在；若已存在则停止，不能合并覆盖。
2. 从确认后的宿主benchmark包路径复制67个审计文件，保留目录、执行权限和LICENSE，排除.git子模块指针与log/build/install等生成目录。
3. 重新用本报告SHA-256清单验证副本，记录镜像ID、宿主子模块提交及新副本初始提交。
4. 独立管理该副本的Git历史，避免保留指向benchmark子模块.git的路径。

宿主benchmark子模块当前提交为 `1992202ecbd464828bf6246c4c8128a799530795`（v1.6.0之后的提交标记）；旧开发版HEAD为 `0d611801cfe152dbd5000cf0b1936783b8977bde`。提交号辅助定位，最终相等结论仍以内容哈希为准。镜像内只有子模块指针，未直接取得其父仓库Git对象，因此不把宿主提交号冒充已独立验证的镜像Git HEAD。

## 8. 以后如何让Docker运行新副本（方案，未执行）

建议保留当前benchmark镜像和启动脚本作为基线，另外使用独立开发工作区及外部开发启动包装，不改原Dockerfile：

- 将宿主新副本挂载到容器独立路径，例如 `/opt/tag_ch2_dev_ws/src/frontier_exploration_ros2`，与镜像原源码分开。
- 在容器Jazzy环境中构建，不使用宿主Humble编译产物。build/install/log放在独立开发目录或专用持久卷，不能覆盖 `/opt/benchmark_ws` 原安装树。
- 依次加载Jazzy、benchmark underlay、开发overlay；同名包覆盖要显式确认，只覆盖预期的frontier包。若公共ABI变更，应检查并重建受影响依赖包。
- 启动探索器的shell或RViz面板进程必须继承最后加载开发overlay的环境。仅在另一个docker exec终端source新overlay，不会改变已运行RViz/探索器的环境。
- 原entrypoint和launch.sh会source benchmark工作区；若启动顺序在最后又加载旧underlay，可能重新覆盖解析优先级。外部开发包装必须在启动探索器之前最后加载新overlay。
- 检查显式params_file：benchmark面板可能传入包外config路径；包解析到新副本不等于参数也自动使用新副本。配置来源应明确并记录。

未来容器内构建/解析检查示意（**本次未执行**）：

```bash
source /opt/ros/jazzy/setup.bash
source /opt/benchmark_ws/install/setup.bash
cd /opt/tag_ch2_dev_ws
colcon build --packages-select frontier_exploration_ros2 --symlink-install \
  --allow-overriding frontier_exploration_ros2
source /opt/tag_ch2_dev_ws/install/setup.bash
ros2 pkg prefix frontier_exploration_ros2
```

实际colcon选项应与未来容器内已安装工具支持一致。期望prefix为开发工作区install前缀；随后再用 `/proc/<pid>/exe`、`/proc/<pid>/maps`、可执行文件/库哈希及进程环境证明加载的是新程序和新core/node库，避免只验证launch路径却混用旧二进制。验证时应采用另行规定的静止/不派发目标方式，不能默认启动autostart探索。

该方案解释运行机制，不代表本任务已授权创建开发副本、建立新容器运行环境、重编译或接管探索控制。本次均未实施。

## 9. 交付证据与收尾

`TAG_CH2_SOURCE_AUDIT_EVIDENCE/`保存：

- 镜像ID、临时容器创建/非运行状态和提取日志；
- IMAGE_vs_BENCHMARK、IMAGE_vs_OLD_DEV两组完整相对路径/哈希清单、文件差异CSV、JSON及统一内容差异；
- OLD_DEV_RUNTIME_CHANGES.diff，含新增兼容头文件和实际代码差异；
- EXTERNAL_RUNTIME_CONFIG比较及启动脚本/dispatch复核；
- 安装链接、ELF依赖/Build ID、编译文件哈希和原生SHA-256检查日志；
- EXTRACTED_IMAGE_EVIDENCE.tar.gz，保留镜像源码、安装树、构建证据和ELF，SHA-256为 `620ff061b803fd9a4a778142719f50d806ba9c5dd45b0ce47afd629577445f42`。

归档含容器原绝对符号链接，作为审计证据保存；不能把整个归档直接解压到开发副本并期待安装树可在宿主运行。独立开发副本只应取源码文件。

证据归档完成并确认检查容器从未运行后，仅清理本次创建的 `tag_ch2_source_audit` 容器；镜像、原有容器、宿主benchmark、旧开发版及A1—A4保持原状。临时提取目录和证据归档保留。没有启动B2开发。
