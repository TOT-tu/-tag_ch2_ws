# TAG_CH2-A2.2 快速离散胶囊走廊生成与一致性验证报告

日期：2026-10-30
范围：仅快速离散走廊生成；未执行 A3

## 1. 新增和修改文件

新增：

- `src/tag_ch2_path_refinement/include/tag_ch2_path_refinement/tag_ch2_fast_corridor.hpp`
- `src/tag_ch2_path_refinement/src/tag_ch2_fast_corridor.cpp`
- `src/tag_ch2_path_refinement/test/test_tag_ch2_fast_corridor.cpp`
- `TAG_CH2_A2_2_FAST_CORRIDOR_REPORT.md`
- `TAG_CH2_A2_2_FAST_CORRIDOR.patch`

最小修改：

- `tag_ch2_grid_geometry.hpp`：公开 A2.1 的只读 `CorridorLocalGeometry` 及统一评估函数。
- `tag_ch2_grid_geometry.cpp`：将 A2.1-Fix 已有内部评估逻辑移到公共函数；参考算法继续调用同一实现，数学行为不变。
- `CMakeLists.txt`：加入快速算法源文件和 `test_tag_ch2_fast_corridor`。

没有修改 A1 数学函数、代价模型、竞争 DP、路径精化、benchmark、Nav2 或 SLAM Toolbox。

## 2. Supercover 实现

`generate_supercover_cells()` 在地图局部坐标中工作。端点先由 A2.1 统一函数从世界坐标转换，不建立第二套坐标转换。

算法采用参数化二维 DDA 事件遍历：

1. 将局部坐标除以分辨率，得到栅格单位坐标。
2. 计算下一条垂直和水平栅格线的交点参数。
3. 对每个相邻事件区间加入区间中点所落入或接触的栅格。
4. 对每个交点事件加入该点接触的全部栅格。
5. 同时发生的横纵事件按 A2.1 容差合并，因此经过顶点时加入四侧接触栅格。
6. 若线段沿栅格边界行进，中点始终被识别为边界点，从而加入边界两侧栅格。
7. 最后排序并去重，并在加入时拒绝地图外索引。

起点和终点也按闭集接触规则处理。零长度线段直接返回该点接触的有效栅格。算法设置 `W+H+8` 的事件上限并检查加法溢出；若没有数值进展则明确抛出异常。

直接单元测试覆盖：

- 水平与垂直线；
- 任意斜率和正反方向；
- 经过栅格顶点；
- 沿栅格边界；
- 零长度；
- 无重复、升序和地图范围约束。

## 3. 圆盘扩展半径与完整性依据

使用题目建议的整数半径：

\[
R_{expand}=\left\lceil\frac{r_b}{h}\right\rceil+2.
\]

偏移只在满足

\[
\Delta col^2+\Delta row^2\le R_{expand}^2
\]

时进入预计算表，未使用矩形邻域替代圆盘。

完整性依据：对任意最终有效栅格中心 `p`，取线段上距其最近的点 `x`。Supercover 至少包含一个闭栅格 `s`，使 `x` 位于该栅格内。该栅格中心到 `x` 的最大距离为 `sqrt(2)/2*h`，因此：

\[
\|c(p)-c(s)\|
\le r_b+\epsilon_{geo}+\frac{\sqrt 2}{2}h.
\]

A2.1-Fix 已保证 `epsilon_geo <= 10^-4*h`，而额外的 2 格严格大于 `sqrt(2)/2 + 10^-4`，所以圆盘候选集合不会遗漏最终有效中心。圆盘仅生成候选；最终仍执行精确距离筛选。

若理论半径超过地图内任意两栅格中心的最大可能距离，实际偏移半径安全截断到地图栅格对角线；这不会删除任何地图内候选。

偏移表按半径缓存，并在地图宽高变化时清空。为避免失控分配：

- stamp 工作区最多 50,000,000 个栅格；
- 单个偏移表的包围扫描最多 5,000,000 个整数位置；
- 所有半径、跨度、平方和字节数均进行范围或溢出检查。

超过资源上限时抛出 `std::length_error`，不会尝试不受控分配。

## 4. Generation Stamp 工作区

`FastCorridorWorkspace` 保存：

- `vector<uint32_t> stamps`；
- 当前 `generation`；
- 当前地图宽高；
- 按半径缓存的圆盘偏移表。

每条新走廊只递增 generation，不清空 stamp 数组。候选索引已经具有当前 generation 时直接跳过，否则标记并只进行一次距离测试。

当 generation 达到 `uint32_t` 最大值时，下一次调用清零 stamp 数组一次并从 1 重新开始。测试通过把工作区初始化到最大 generation，实际覆盖了此分支。

地图尺寸变化时重新分配 stamp 并清空偏移缓存；尺寸不变时复用两者。测试同时验证了同半径偏移缓存复用和地图 resize。

该工作区有可变状态，明确不支持同一实例被多个线程并发修改。并发调用必须每线程使用独立实例。工作区没有绑定到前沿搜索模块或其他私有缓存。

## 5. 与 A2.1 数值容差的一致性

新增公共结构 `CorridorLocalGeometry` 包含：

- `local_start`、`local_end`；
- `geometric_tolerance`；
- `effective_half_width = r_b + epsilon_geo`；
- `VALID/TRUNCATED` 状态。

`evaluate_corridor_local_geometry()` 是 A2.1 参考算法和 A2.2 快速算法共同调用的唯一评估入口。它继续使用 A2.1-Fix 的：

\[
\epsilon_{geo}=64\epsilon_{machine}S,
\qquad
\epsilon_{geo}\le10^{-4}h.
\]

快速算法最终调用 A1 `point_in_capsule()`，传入共享结果中的 `effective_half_width`，因此最终判据与参考实现完全相同：

\[
dist(c(u),L_{ij})\le r_b+\epsilon_{geo}.
\]

连续边界状态也直接来自同一共享评估，`TRUNCATED` 立即返回，完整但无命中中心时返回 `VALID` 空集合。

## 6. 精确筛选和输出

Supercover 与圆盘扩展仅产生候选。每个 generation 中第一次出现的候选才执行点到有限线段距离判定。最终索引执行升序排序；stamp 保证无重复。

`FastCorridorStatistics` 记录：

- Supercover 栅格数；
- 请求/实际扩展半径；
- 圆盘偏移数；
- 扩展尝试数和地图内访问数；
- 去重候选数和距离测试数；
- 最终走廊数；
- stamp 与偏移缓存的有效负载字节数。

理论开销分别为：

- Supercover：`O(N_x+N_y)`；
- 首次偏移生成：`O(R^2)`，之后同半径复用；
- 扩展与 stamp：`O(S*P)`，其中 `S` 为中心线栅格数，`P` 为圆盘偏移数；
- 精确距离筛选：`O(U)`，`U` 为去重候选数；
- 最终排序：`O(K log K)`；
- stamp 空间：`O(W*H)`，缓存偏移空间约 `O(R^2)`。

没有用最终有效栅格数替代扩展、去重或筛选的实际统计。

## 7. 确定性测试

已实际覆盖并通过：

1. 水平、垂直、一般斜向、接近水平、接近垂直。
2. 零长度与零半宽。
3. 半宽等于一个/多个栅格尺寸和显著小于分辨率。
4. 线段经过顶点和沿栅格边界。
5. Supercover 及最终走廊的端点交换不变性。
6. 平移地图与分辨率 `0.2, 0.5, 1.0, 1.7`。
7. 旋转角 `0, 0.07, 0.3, pi/4, pi/2, -1.2, 2.8`。
8. 七个角度下 A2.1-Fix 的 17 项和 5 项完整索引集合。
9. 连续边界恰好接触和明确截断。
10. `VALID` 空集合。
11. generation 溢出、地图 resize、偏移缓存复用。
12. 非法地图、非有限端点/半宽、负半宽和资源上限。

每个最终走廊测试均执行：

```text
fast.status == reference.status
fast.cell_indices == reference.cell_indices
```

没有只比较数量。

## 8. 随机一致性测试

固定种子 `20261030`，实际执行 5000 组有效随机输入。覆盖：

- 地图尺寸 `8..28`；
- 分辨率 `0.2, 0.5, 1.0, 1.7`；
- 世界原点每轴 `[-100,100]`；
- 旋转角 `[-pi,pi]`；
- 随机线段方向、长度和 `0..1.5h` 半宽；
- 周期性零半宽、零长度、近水平和近垂直线段。

实际结果：

```text
random_consistency_cases=5000
```

5000/5000 的状态和完整索引向量一致，没有出现漏选、多选或异常。因无差异，本阶段没有差异复现数据。测试中的失败诊断已实现；若以后出现差异，会输出地图参数、世界/局部端点、半宽、容差、参考/快速完整集合、漏选集合和多选集合。

## 9. 性能测试

计时使用 `std::chrono::steady_clock`。世界端点转换在计时区间外。参考计时包含完整暴力枚举调用；快速计时从默认工作区构造开始，包含 stamp 初始化、偏移表首次生成、Supercover、圆盘扩展、去重、距离筛选和最终排序。

相同条件：分辨率 1 m、yaw 0.3、半宽 3 m、水平长线段。最终一次普通 RelWithDebInfo 实测：

| 地图 | 参考 us | 快速 us | Supercover | R | 圆盘偏移 | 扩展尝试 | 地图内访问 | 去重候选 | 最终栅格 |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 100x100 | 532 | 171 | 80 | 5 | 81 | 6,480 | 6,480 | 950 | 582 |
| 500x500 | 16,004 | 1,418 | 480 | 5 | 81 | 38,880 | 38,880 | 5,350 | 3,382 |
| 1000x1000 | 55,629 | 3,364 | 980 | 5 | 81 | 79,380 | 79,380 | 10,850 | 6,882 |

对应单次首次调用约为 3.1x、11.3x、16.5x 加速。计时用于发现明显低效，不作为实时性保证。

工作区有效负载内存：

| 地图 | stamp bytes | 偏移缓存 bytes | 合计 bytes |
|---:|---:|---:|---:|
| 100x100 | 40,000 | 2,048 | 42,048 |
| 500x500 | 1,000,000 | 2,048 | 1,002,048 |
| 1000x1000 | 4,000,000 | 2,048 | 4,002,048 |

该数字是 vector payload/capacity 的实际字节统计，不包含 allocator 和 `unordered_map` 对象自身的小量管理开销，也不包含返回索引 vector。三组均未发生异常或集合不一致。

## 10. CTest 与 Sanitizer

普通构建实际命令：

```bash
cmake -S src/tag_ch2_path_refinement -B build/tag_ch2_a2_2 \
  -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build/tag_ch2_a2_2 --parallel
ctest --test-dir build/tag_ch2_a2_2 --output-on-failure
```

实际结果：

```text
test_tag_ch2_cost_model       Passed
test_tag_ch2_competition      Passed
test_tag_ch2_refinement       Passed
test_tag_ch2_geometry         Passed
test_tag_ch2_grid_geometry    Passed
test_tag_ch2_fast_corridor    Passed
100% tests passed, 0 tests failed out of 6
Total Test time (real) = 0.93 sec
```

ASan/UBSan 实际命令：

```bash
cmake -S src/tag_ch2_path_refinement -B build/tag_ch2_a2_2_sanitize \
  -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer' \
  -DCMAKE_EXE_LINKER_FLAGS='-fsanitize=address,undefined'
cmake --build build/tag_ch2_a2_2_sanitize --parallel
ctest --test-dir build/tag_ch2_a2_2_sanitize --output-on-failure
```

最终结果：6/6 通过、0 失败，总时间约 23.54 s；未报告内存错误或未定义行为。

## 11. A3 准入结论

当前具备进入 A3 的条件：确定性临界案例、七角度旋转、5000 组随机完整集合、资源边界、generation 溢出、普通回归和 Sanitizer 均通过；性能测试未发现明显低效。

A3 若并发计算多条边，必须每线程使用独立 `FastCorridorWorkspace`。本阶段没有实现障碍占据比例、未知比例、导航代价暴露、风险评分或 Nav2 路径查询，并在 A2.2 完成后停止。
