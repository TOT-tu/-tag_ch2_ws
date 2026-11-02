# TAG_CH2-A2.1 地图坐标转换与离散走廊参考算法报告

日期：2026-10-30
阶段：A2.1（仅地图几何、坐标转换和全图枚举参考算法；未执行 A2.2/A3）

## 1. 文件修改清单

新增：

- `src/tag_ch2_path_refinement/include/tag_ch2_path_refinement/tag_ch2_grid_geometry.hpp`
- `src/tag_ch2_path_refinement/src/tag_ch2_grid_geometry.cpp`
- `src/tag_ch2_path_refinement/test/test_tag_ch2_grid_geometry.cpp`
- `TAG_CH2_A2_1_GRID_REFERENCE_REPORT.md`

最小修改：

- `src/tag_ch2_path_refinement/CMakeLists.txt`
  - 将 `src/tag_ch2_grid_geometry.cpp` 加入 `tag_ch2_core`。
  - 将 `grid_geometry` 加入现有 CTest 测试循环。

没有修改 A1 几何模块、代价模型、竞争 DP、路径精化算法、独立探索器、原始 benchmark、Nav2 或 SLAM Toolbox。工作区本身不是 Git 仓库。任务开始和结束时，两个外部仓库的已有状态保持一致：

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

构建生成了 `build/tag_ch2_a2_1` 和 `build/tag_ch2_a2_1_sanitize`；它们是构建产物，不是源码文件。

## 2. 地图坐标变换公式与实现

`GridGeometry` 保存：

- `width=W`、`height=H`；
- `resolution=h`；
- 世界坐标原点 `origin=(o_x,o_y)`；
- 旋转角 `yaw=theta`。

局部坐标到世界坐标实现为：

\[
\begin{bmatrix}x_w\\y_w\end{bmatrix}
=
\begin{bmatrix}o_x\\o_y\end{bmatrix}
+
\begin{bmatrix}
\cos\theta&-\sin\theta\\
\sin\theta&\cos\theta
\end{bmatrix}
\begin{bmatrix}x_l\\y_l\end{bmatrix}.
\]

世界坐标到局部坐标实现为：

\[
\begin{bmatrix}x_l\\y_l\end{bmatrix}
=
\begin{bmatrix}
\cos\theta&\sin\theta\\
-\sin\theta&\cos\theta
\end{bmatrix}
\left(
\begin{bmatrix}x_w\\y_w\end{bmatrix}
-
\begin{bmatrix}o_x\\o_y\end{bmatrix}
\right).
\]

实现没有假设 `theta=0`。乘加中间值使用 `long double`，输出转换为 `double` 前检查有限性和范围。`theta=pi/2`、原点 `(10,20)` 时，`cell(0,0)` 的世界中心实际测试为 `(9.5,20.5)`，逆变换恢复为局部 `(0.5,0.5)`。

## 3. 栅格索引规则

`GridCell` 使用 `(col,row)`，并要求：

\[
0\le col<W,\qquad 0\le row<H.
\]

局部中心为：

\[
c_{local}(u)=((col+0.5)h,(row+0.5)h).
\]

世界中心调用完整局部到世界变换。一维索引严格使用：

\[
index=row\cdot W+col.
\]

提供正向 `cell_linear_index()` 和逆向 `cell_from_linear_index()`，两者均检查范围。地图校验在乘法前检查 `W*H` 是否会溢出 `size_t`，同时检查 `W*h` 与 `H*h` 是否能表示为有限 `double`。

## 4. 连续走廊边界判定

`continuous_corridor_status()` 执行：

1. 校验地图参数；
2. 将世界坐标端点用 `R(-theta)` 转换到地图局部坐标；
3. 构造闭局部地图范围 `[0,W*h] x [0,H*h]`；
4. 调用 A1 的 `capsule_fully_inside_rectangle()`。

胶囊完整位于闭地图区域内返回 `CorridorStatus::VALID`，否则返回 `CorridorStatus::TRUNCATED`。恰好接触边界返回 `VALID`。端点位于地图外、或胶囊的任一部分越界，均返回 `TRUNCATED`。

`generate_corridor_bruteforce()` 在 `TRUNCATED` 时立即返回空索引列表，不进行枚举。调用方必须检查状态；空列表本身不能代表低风险或完整走廊。测试同时验证了 `VALID + 空列表`，因此它与 `TRUNCATED + 空列表` 可明确区分。

## 5. 全图枚举参考算法

参考实现步骤：

1. 完整校验 `GridGeometry`、世界端点和半宽；
2. 将两个端点转换到地图局部坐标；
3. 使用 A1 连续胶囊边界判断，越界立即返回 `TRUNCATED`；
4. 以 `row=0..H-1` 为外循环、`col=0..W-1` 为内循环遍历全部栅格；
5. 计算每个栅格的局部中心；
6. 调用 A1 `point_in_capsule(center, local_start, local_end, r_b)`；
7. 命中时保存 `row*W+col`。

因此结果严格按一维索引升序，不会重复。测试显式检查了排序和唯一性。判据只使用“栅格中心到有限直线段的距离”，没有使用栅格相交、折线路径或规划器。

时间复杂度为 `O(W*H)`，除返回的 `K` 个索引外额外空间为 `O(1)`；该实现定位为 A2.2 的正确性参考，而不是加速实现。

`CorridorReferenceResult` 包含：

- `status`：`VALID` 或 `TRUNCATED`；
- `cell_indices`：升序一维索引；
- `grid_cell_count=W*H`；
- 完整 `GridGeometry` 副本。

## 6. 测试覆盖与实际结果

新增 CTest：`test_tag_ch2_grid_geometry`。实际覆盖：

- `(0,0)`、`(2,3)` 栅格中心；
- 地图平移；
- `pi/2` 地图旋转及逆变换；
- 水平零半宽走廊；
- 水平半宽 1 胶囊；
- 零长度线段圆盘；
- 水平、垂直、斜向以及固定种子 `20261030` 的 200 组随机端点交换；
- 左、右、上、下截断、内部、恰好接触边界、端点在地图外；
- `VALID` 空集合与 `TRUNCATED` 空集合的状态区分；
- 同一局部几何在 `theta=0` 与 `theta=pi/2` 地图中的索引集合一致性；
- 无效地图尺寸、分辨率、原点、角度、端点、半宽和索引；
- `W*H`、地图物理尺寸和坐标变换结果溢出。

实际执行命令：

```bash
cmake -S src/tag_ch2_path_refinement -B build/tag_ch2_a2_1 \
  -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build/tag_ch2_a2_1 --parallel
./build/tag_ch2_a2_1/test_tag_ch2_grid_geometry
ctest --test-dir build/tag_ch2_a2_1 --output-on-failure
```

最终普通构建结果：

```text
test_tag_ch2_cost_model       Passed
test_tag_ch2_competition      Passed
test_tag_ch2_refinement       Passed
test_tag_ch2_geometry         Passed
test_tag_ch2_grid_geometry    Passed
100% tests passed, 0 tests failed out of 5
Total Test time (real) = 0.60 sec
```

额外实际执行 ASan/UBSan：

```bash
cmake -S src/tag_ch2_path_refinement -B build/tag_ch2_a2_1_sanitize \
  -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer' \
  -DCMAKE_EXE_LINKER_FLAGS='-fsanitize=address,undefined'
cmake --build build/tag_ch2_a2_1_sanitize --parallel
ctest --test-dir build/tag_ch2_a2_1_sanitize --output-on-failure
```

Sanitizer 最终结果为 5/5 通过、0 失败，总时间约 22.63 s，未报告内存错误或未定义行为。以上均为已实际执行的测试；没有把未执行测试写为通过。

## 7. 关键测试的实际栅格索引集合

测试可执行文件实际输出：

```text
horizontal_zero_indices=[38,39,40,41,42]
horizontal_capsule_indices=[29,30,31,32,33,37,38,39,40,41,42,43,47,48,49,50,51]
point_disk_indices=[31,39,40,41,49]
test_tag_ch2_grid_geometry: PASS
```

在 `W=9` 时，对应关系为：

- 零半宽水平走廊：`row=4, col=2..6`，共 5 个。
- 半宽 1 水平胶囊：`row=3, col=2..6`；`row=4, col=1..7`；`row=5, col=2..6`，共 17 个。
- 零长度半宽 1 圆盘：中心 `(4,4)` 及上下左右，共 5 个。

## 8. 与 A1 接口的一致性

- 继续使用 A1 的 `Point2d`，未建立第二套点类型。
- 连续边界判断直接调用 A1 `capsule_fully_inside_rectangle()`。
- 栅格中心归属直接调用 A1 `point_in_capsule()`。
- 端点重合、零半宽、边界闭集及端点交换行为均继承 A1 数学定义。
- A1 的 `test_tag_ch2_geometry` 与全部既有算法测试均重新执行并通过。

## 9. 异常输入处理

- `W=0`、`H=0`：`std::invalid_argument`。
- `h<=0` 或非有限：`std::invalid_argument`。
- 原点、旋转角、端点或局部/世界变换输入非有限：`std::invalid_argument`。
- 负或非有限半宽：由 A1 校验并抛出 `std::invalid_argument`。
- `(col,row)` 或一维索引越界：`std::out_of_range`。
- `W*H` 溢出：`std::overflow_error`。
- `W*h`、`H*h` 或坐标变换输出超出有限 `double` 范围：`std::overflow_error`。
- 走廊越出地图不是参数异常，而是确定返回 `TRUNCATED`。

## 10. A2.2 准入结论

当前没有阻碍进入 A2.2 的已知问题：参考算法、旋转地图变换、连续边界状态、排序/唯一性和异常路径均已有测试，普通构建与 Sanitizer 均通过。

A2.2 后续加速实现必须以本参考结果的完整索引集合和 `VALID/TRUNCATED` 状态为对照，不能只比较数量。本阶段没有实现 Supercover、圆盘邻域扩展、generation stamp、占据/未知区域统计、costmap 均值、风险评分、Nav2 查询或机器人目标选择，并在 A2.1 完成后停止。
