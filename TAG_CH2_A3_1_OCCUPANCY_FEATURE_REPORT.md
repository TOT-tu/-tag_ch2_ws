# TAG_CH2-A3.1 障碍占据比例与未知区域比例报告

日期：2026-10-30
范围：仅占据与未知比例；未执行 A3.2

## 1. 文件清单

新增：

- `include/tag_ch2_path_refinement/tag_ch2_occupancy_features.hpp`
- `src/tag_ch2_occupancy_features.cpp`
- `test/test_tag_ch2_occupancy_features.cpp`
- `TAG_CH2_A3_1_OCCUPANCY_FEATURE_REPORT.md`
- `TAG_CH2_A3_1_OCCUPANCY_FEATURE.patch`

最小修改：

- `CMakeLists.txt`：加入新源文件和 `test_tag_ch2_occupancy_features`。

未修改 A1、A2.1、A2.2、代价模型、竞争 DP 或路径精化数学行为，也未修改外部仓库。

## 2. 地图数据结构与输入约束

`ValidatedOccupancyGrid` 拥有一份 `GridGeometry` 和 `vector<int8_t>`。构造时只执行一次全图校验：

1. `GridGeometry` 合法；
2. 数组长度严格等于 `W*H`；
3. 每个编码必须为 `-1` 或 `[0,100]`。

非法编码、长度或几何参数抛出异常。地图进入模块后，单条走廊特征计算不再遍历全图，只访问走廊索引。

`compute_occupancy_features()` 还要求：

- 阈值位于 `[0,100]`；
- `corridor.grid_cell_count` 与地图栅格总数一致；
- 所有访问索引均在范围内；
- 索引严格升序且唯一，符合 A2.2 输出契约。

重复或乱序索引直接抛出 `std::invalid_argument`，不会重复统计或静默重排。

## 3. 数学公式与代码对应

对 `N=|B_ij|` 个走廊栅格仅执行一次循环。

若编码为 `-1`：

\[
N^{unk}\leftarrow N^{unk}+1
\]

并跳过障碍判断，因此未知栅格不会计入障碍。

否则当 `m_t(u)>=tau_occ` 时：

\[
N^{occ}\leftarrow N^{occ}+1.
\]

最后计算：

\[
\rho^{occ}=\frac{N^{occ}}{N},\qquad
\rho^{unk}=\frac{N^{unk}}{N}.
\]

阈值由调用方传入，没有硬编码 65。等于阈值的已知栅格计入障碍。有效结果测试确认两个比例均位于 `[0,1]`。

## 4. 结果结构和状态

`OccupancyFeatureResult` 包含：

- `status`；
- 走廊、障碍、未知栅格数；
- `optional<double>` 障碍比例与未知比例。

状态：

- `VALID`：走廊有效且非空，两个比例均有值；
- `TRUNCATED`：连续走廊被截断，比例为 `nullopt`；
- `EMPTY_CORRIDOR`：走廊有效但无中心命中，比例为 `nullopt`。

使用 `optional` 防止缺失状态被调用方当作两个零比例用于后续风险评分。空走廊不会发生除零。

## 5. 确定性测试

已实际覆盖并通过：

- `{11,12,13}` 简单走廊：计数 `3/1/1`，两个比例均为 `1/3`；
- 阈值 65 下的 `64/65/66`，占据数为 2；
- 全未知：`rho_occ=0, rho_unk=1`；
- 全自由：两个比例均为 0；
- 全占据：`rho_occ=1, rho_unk=0`；
- A2.2 实际生成的 `TRUNCATED`；
- A2.2 实际生成的 `VALID` 空集合；
- `yaw=0, pi/4, pi/2` 的索引、计数和比例一致；
- 端点交换结果完全一致；
- 长度不足/过长、非法阈值、非法编码、越界索引、重复索引、乱序索引和走廊/地图尺寸不一致。

## 6. 随机独立对照

测试内另写 `reference_counts()`，只根据原始数组和走廊索引逐项计数，不调用待测函数。

固定种子 `20261030`，实际执行 1000 组随机占据地图、阈值和有效走廊，覆盖随机编码 `[-1,100]`、阈值 `[0,100]`、零长度及零半宽。

实际输出：

```text
random_reference_cases=1000
```

1000/1000 的障碍计数、未知计数、状态和两个比例均一致。

## 7. 异常处理

- 地图数组长度不等于 `W*H`：`std::invalid_argument`；
- 编码小于 `-1` 或大于 `100`：`std::invalid_argument`；
- 阈值不在 `[0,100]`：`std::invalid_argument`；
- 走廊与地图栅格总数不一致：`std::invalid_argument`；
- 索引越界：`std::out_of_range`；
- 重复或乱序索引：`std::invalid_argument`；
- 截断或空走廊：正常返回独立状态和缺失比例，不抛异常。

## 8. 复杂度与简单计时

地图构造阶段一次性校验复杂度为 `O(W*H)`。单条走廊同时计算两个特征，只扫描一次走廊索引：

\[
T=O(N_B),\qquad extra\ space=O(1).
\]

没有在每条关系计算中重新遍历地图。

普通 RelWithDebInfo 最终实测：对一个包含 6882 个栅格的走廊连续统计 1000 次，总时间约 `6989 us`。计时只包含特征统计，不包含地图一次性验证或走廊生成。

## 9. 测试命令与实际输出

普通构建：

```bash
cmake -S src/tag_ch2_path_refinement -B build/tag_ch2_a3_1 \
  -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build/tag_ch2_a3_1 --parallel
ctest --test-dir build/tag_ch2_a3_1 --output-on-failure
```

结果：7/7 通过、0 失败，总时间约 `0.99 s`。包括原有六项测试和新增占据特征测试。

ASan/UBSan：

```bash
cmake -S src/tag_ch2_path_refinement -B build/tag_ch2_a3_1_sanitize \
  -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer' \
  -DCMAKE_EXE_LINKER_FLAGS='-fsanitize=address,undefined'
cmake --build build/tag_ch2_a3_1_sanitize --parallel
ctest --test-dir build/tag_ch2_a3_1_sanitize --output-on-failure
```

结果：7/7 通过、0 失败，总时间约 `24.95 s`，未报告内存错误或未定义行为。

## 10. 与 A2.2 的兼容性

模块直接接收 `FastCorridorResult`：沿用 `VALID/TRUNCATED`、`grid_cell_count` 和升序唯一 `cell_indices`。测试中的所有正常走廊均由 `generate_corridor_fast()` 实际生成，包括旋转、端点交换、截断和空走廊。

本模块不修改走廊集合，也不重新解释 A2.2 的数值容差。

## 11. A3.2 准入结论

当前具备进入 A3.2 的条件：确定性、旋转、异常、1000 组随机独立对照、完整回归和 Sanitizer 均通过，单关系统计符合 `O(N_B)`。

本阶段没有实现 costmap/Nav2 适配、导航代价暴露、风险评分、权重调整、查询排序或目标选择，并在 A3.1 完成后停止。
