# TAG_CH2-A1 连续几何模块实现与验证报告

日期：2026-10-30
阶段：A1（仅连续几何；未执行 A2/A3）

## 1. 工作区与源码状态

本次实际检查了以下目录，均存在：

- `/home/robot/tag_ch2_ws`
- `/home/robot/tag_ch2_ws/src/tag_ch2_path_refinement`
- `/home/robot/frontier_exploration_ros2_tagch2_dev`
- `/home/robot/autonomous-exploration-demo-benchmark`

`/home/robot/tag_ch2_ws` 及其 `tag_ch2_path_refinement` 子目录不是 Git 工作树，因此没有可报告的分支或工作树差异。包内原有功能包括统一路径代价、决策竞争/敏感性和选择性路径精化，基线构建及原有 3 个 CTest 测试在修改前均通过。

开始和结束时检查到的外部仓库状态一致：

```text
/home/robot/frontier_exploration_ros2_tagch2_dev
## HEAD（非分支）
?? TAG_CH2_CORE_VALIDATION_REPORT.md
?? TAG_CH2_SOURCE_AUDIT.md

/home/robot/autonomous-exploration-demo-benchmark
## main...origin/main
 M docker/Dockerfile
?? docker/Dockerfile.bak
```

以上是任务开始前已经存在的状态。本次没有修改这两个仓库，也没有修改 Docker、Nav2、SLAM Toolbox 或原有决策敏感性/路径精化实现；没有执行 `git reset`、`git clean` 或删除命令。

## 2. 新增和修改文件

新增源码文件：

- `src/tag_ch2_path_refinement/include/tag_ch2_path_refinement/tag_ch2_geometry.hpp`
- `src/tag_ch2_path_refinement/src/tag_ch2_geometry.cpp`
- `src/tag_ch2_path_refinement/test/test_tag_ch2_geometry.cpp`
- `TAG_CH2_A1_GEOMETRY_REPORT.md`

最小范围修改：

- `src/tag_ch2_path_refinement/CMakeLists.txt`
  - 将 `src/tag_ch2_geometry.cpp` 加入现有 `tag_ch2_core` 静态库。
  - 将 `geometry` 加入现有测试循环，注册 CTest `test_tag_ch2_geometry`。

没有修改 `package.xml` 或任何原有算法源文件。构建过程生成了 `build/tag_ch2_a1_baseline`、`build/tag_ch2_a1` 和 `build/tag_ch2_a1_sanitize`，它们是构建产物，不是源码交付物。

## 3. 接口、输入输出与数学定义

模块沿用包内已有的 `tag_ch2::Point2d {double x, double y}`，不依赖 ROS 消息、Nav2 或地图消息。

### `corridor_half_width(robot_radius, safety_margin) -> double`

输入机器人水平外接圆半径 `r_r` 与安全裕量 `r_s`，返回

\[
r_b=r_r+r_s.
\]

两项必须有限且非负，和也必须能表示为有限 `double`。

### `distance_point_to_segment(point, start, end) -> double`

输入二维点 `p` 及闭线段端点 `q_i, q_j`，返回

\[
\min_{0\leq\lambda\leq1}
\left\|p-[q_i+\lambda(q_j-q_i)]\right\|_2.
\]

实现计算投影参数并限制到 `[0,1]`。若端点重合，则直接返回点到该端点的欧氏距离。中间计算采用 `long double`，避免普通 `double` 差值平方在合法大坐标下过早溢出。

### `point_in_capsule(point, start, end, half_width) -> bool`

返回是否满足

\[
\operatorname{dist}(p,\overline{q_iq_j})\leq r_b.
\]

使用闭集比较，因此边界属于内部。端点重合时自然退化为闭圆盘；`r_b=0` 时自然退化为闭线段。

### `capsule_bounding_box(start, end, half_width) -> AxisAlignedRectangle`

返回精确轴对齐极值：

\[
x_{min}=\min(x_i,x_j)-r_b,\quad
x_{max}=\max(x_i,x_j)+r_b,
\]

\[
y_{min}=\min(y_i,y_j)-r_b,\quad
y_{max}=\max(y_i,y_j)+r_b.
\]

### `capsule_fully_inside_rectangle(start, end, half_width, rectangle) -> bool`

矩形输入为闭轴对齐区域 `[x_min,x_max] x [y_min,y_max]`。当且仅当胶囊包围盒的四个极值均在矩形范围内时返回 `true`。胶囊或地图边界恰好接触仍判为完整。

## 4. 单元测试名称与覆盖范围

新增的 CTest 名称为 `test_tag_ch2_geometry`，内部覆盖：

1. 水平线段垂直距离。
2. 点在线段端点之外，验证有限线段钳位。
3. 端点之外的斜向距离 `sqrt(2)`。
4. 零长度线段距离。
5. 多点及 1000 组随机样本的端点交换不变性。
6. 胶囊内部、边界、外部和端部圆帽判定。
7. 退化圆盘与零半宽线段。
8. 胶囊轴对齐包围盒数值。
9. 地图内部、左侧截断、上侧截断及恰好接触边界。
10. `r_b=r_r+r_s`。
11. 负半宽、NaN/Inf 坐标、NaN/Inf 半宽、无效/非有限矩形、负机器人半径和包围盒数值溢出。
12. 固定种子 `20261030` 的 1000 组随机距离比较，其中每 25 组包含一个零长度线段。参考值由独立的一维黄金分割数值最小化获得，没有复用被测投影公式。

同时重新执行原有回归测试：

- `test_tag_ch2_cost_model`
- `test_tag_ch2_competition`
- `test_tag_ch2_refinement`

## 5. 实际构建与测试命令

修改前基线：

```bash
cmake -S src/tag_ch2_path_refinement -B build/tag_ch2_a1_baseline \
  -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build/tag_ch2_a1_baseline --parallel
ctest --test-dir build/tag_ch2_a1_baseline --output-on-failure
```

最终普通构建：

```bash
cmake -S src/tag_ch2_path_refinement -B build/tag_ch2_a1 \
  -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build/tag_ch2_a1 --parallel
./build/tag_ch2_a1/test_tag_ch2_geometry
ctest --test-dir build/tag_ch2_a1 --output-on-failure
```

ASan/UBSan 构建：

```bash
cmake -S src/tag_ch2_path_refinement -B build/tag_ch2_a1_sanitize \
  -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer' \
  -DCMAKE_EXE_LINKER_FLAGS='-fsanitize=address,undefined'
cmake --build build/tag_ch2_a1_sanitize --parallel
ctest --test-dir build/tag_ch2_a1_sanitize --output-on-failure
```

## 6. 实际测试结果

以下测试均已实际执行；没有把未执行项写成通过。

- 修改前基线：3/3 通过，0 失败，总时间约 0.60 s。
- 最终普通构建：4/4 通过，0 失败，最终一次总时间约 0.61 s。
- ASan/UBSan 构建：4/4 通过，0 失败，总时间约 22.75 s；未报告内存或未定义行为错误。
- 几何测试可执行文件：输出 `test_tag_ch2_geometry: PASS`。

没有未执行但声称通过的测试。未执行 ROS 集成测试，因为本阶段模块按要求不依赖 ROS，OccupancyGrid 适配属于后续阶段。

## 7. 关键测试的实际数值输出

最终测试程序实际打印：

```text
horizontal_distance=1
endpoint_distance=1
diagonal_endpoint_distance=1.4142135623730951
zero_length_distance=5
test_tag_ch2_geometry: PASS
```

对应输入分别为：

- `P=(2,1), A=(0,0), B=(4,0)` -> `1`。
- `P=(5,0), A=(0,0), B=(4,0)` -> `1`。
- `P=(-1,1), A=(0,0), B=(4,0)` -> `1.4142135623730951`。
- `P=(4,5), A=B=(1,1)` -> `5`。

地图测试实际断言结果：内部走廊 `true`，左截断 `false`，上截断 `false`，恰好接触地图边界 `true`。

## 8. 异常输入处理

- 非有限点坐标：抛出 `std::invalid_argument`。
- 负、NaN 或 Inf 半宽：抛出 `std::invalid_argument`。
- 负或非有限机器人半径/安全裕量：抛出 `std::invalid_argument`。
- 矩形边界非有限或 `min > max`：抛出 `std::invalid_argument`。
- 有限输入相加后半宽溢出：抛出 `std::invalid_argument`。
- 胶囊包围盒极值超出有限 `double` 范围：抛出 `std::overflow_error`。
- 端点重合与半宽为零不是异常，按数学退化定义正常计算。

## 9. 与论文数学定义的一致性

- 中心线严格使用两端点构成的直线段，不使用折线或路径搜索结果。
- 投影参数限制到闭区间 `[0,1]`，因此计算的是有限线段而不是无限直线。
- 胶囊按“点到中心线段距离不超过半宽”定义，边界包含在内。
- 端点交换不改变距离、胶囊判定、包围盒或矩形包含结果，已有确定性与随机测试验证。
- 零长度线段退化为点，胶囊退化为圆盘；零半宽胶囊退化为线段。
- 轴对齐矩形包含关系严格采用题目给出的四个极值条件。

## 10. 已知问题与进入 A2 的条件

当前没有阻止 A1 使用或进入 A2 的已知缺陷，普通测试、原算法回归测试和 Sanitizer 测试均通过，具备进入 A2 的条件。

有意保留的范围限制：当前地图接口只表示世界坐标轴对齐矩形。若实际 `OccupancyGrid` 原点姿态带旋转，必须先把点/走廊变换到地图局部坐标系，不能直接按轴对齐地图处理。该坐标适配尚未实现，也未被本报告宣称已经实现。

本阶段未实现 Supercover、栅格邻域扩展、generation stamp、占据/未知区域统计、costmap 均值、风险评分、Nav2 路径查询、探索目标选择或 MRTSP 修改，并在 A1 完成后停止。
