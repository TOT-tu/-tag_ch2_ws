# TAG_CH2-A3.2 导航代价暴露特征报告

日期：2026-10-30。范围仅限代价地图空间匹配与暴露特征，未执行 A3.3。

## 1. 前置几何绑定修复

`FastCorridorResult` 现保存完整 `GridGeometry`。`generate_corridor_fast()` 对 VALID、TRUNCATED 和空走廊均写入生成时几何。新增 `grid_geometry_exactly_equal()`，严格比较 width、height、resolution、origin.x、origin.y、yaw。

A3.1 `compute_occupancy_features()` 除总格数外还检查完整几何。测试确认：5x5 正常；1x25（同为25格）、原点平移10m、仅分辨率变化、仅yaw变化均拒绝。A2.2集合与A3.1正常统计回归不变。当前尚未绑定 ROS frame_id 或地图快照版本，这些留给ROS适配阶段。

## 2. 文件清单

新增：

- `tag_ch2_cost_features.hpp`
- `tag_ch2_cost_features.cpp`
- `test_tag_ch2_cost_features.cpp`
- 本报告和 `TAG_CH2_A3_2_COST_FEATURE.patch`

必要修改：

- `tag_ch2_fast_corridor.hpp/.cpp`：结果绑定完整地图几何；
- `tag_ch2_grid_geometry.hpp/.cpp`：严格几何比较辅助函数；
- `tag_ch2_occupancy_features.cpp`及测试：完整几何校验；
- `CMakeLists.txt`：新增源文件和测试。

## 3. 代价地图编码

`ValidatedCostGrid` 保存合法 `GridGeometry` 和长度严格等于 `W*H` 的 `vector<uint8_t>`。编码语义：0自由；1—252普通代价；253内切膨胀障碍；254致命障碍；255未知/无信息。0—254均参与统计，255排除。本约定需在真实Nav2适配时与实际接口再次核对。

## 4. 空间匹配

每个占据走廊索引先按占据地图计算栅格中心世界坐标，再用代价地图自身原点和yaw转换到代价局部坐标，最后按 `floor(x/h), floor(y/h)` 定位。没有直接复用占据地图数组索引。

覆盖采用左闭右开 `[0,Wh) x [0,Hh)`。内部理论整数边界在尺度容差内吸附到整数后执行floor；右/上外边界吸附到W/H后仍判越界，不会clamp到最后一格。

容差为 `64*epsilon_machine*S`，S包含两图分辨率、原点、物理范围及世界数量级；要求不超过 `1e-4*min(h_occ,h_cost)`，否则抛出 `domain_error`。该规则只修正舍入，不吸附明显越界点。

## 5. 有效样本与状态

对每个占据走廊栅格保留一次采样，即使多个样本映射到同一代价格也不去重。范围内且代价值0—254为有效；255计未知；未覆盖计越界。

暴露为：

`accumulated_cost / (valid_cost_sample_count * 254)`。

状态：VALID、TRUNCATED、EMPTY_CORRIDOR、NO_VALID_COST。后三者不提供暴露值。结果同时记录走廊数、范围内数、有效数、未知数、越界数、累计代价和逐项映射索引。

## 6. 确定性测试

已通过：相同网格0/127/254得到0.5；40/255/200只用2个有效样本；全255为NO_VALID_COST；不同分辨率完整映射为 `{53,55,57}`；平移原点映射；三组双地图旋转组合；部分覆盖；完全无覆盖；多个占据样本映射同一代价格且不去重；0、1、252、253、254均有效；255未知；截断和空走廊；非法几何、长度、几何绑定、越界/重复/乱序索引及不可可靠坐标尺度。

## 7. 随机独立对照

测试中独立实现世界变换、代价局部变换、边界定位和统计，不调用被测采样函数。固定种子20261030，实际完成1000组，覆盖分辨率、原点、yaw、0—255随机值、部分/完全不重叠、方向、长度、半宽和零长度。

实际输出：`random_cost_reference_cases=1000`。1000/1000 的状态、映射索引、有效/未知/越界数量、累计代价和归一化均值完全一致，无差异复现项。

## 8. 异常与复杂度

非法地图几何或数组长度抛 `invalid_argument`；走廊/占据几何不一致抛 `invalid_argument`；越界索引抛 `out_of_range`；重复/乱序拒绝；精度尺度不可靠抛 `domain_error`。代价地图部分覆盖不是走廊TRUNCATED。

初始化后每个走廊格只做一次世界变换、局部变换和采样，时间复杂度 `O(N_B)`；没有创建与完整代价地图同规模的临时数组。逐项映射诊断向量为 `O(N_B)`。

## 9. 实际测试结果

普通命令：

```bash
cmake -S src/tag_ch2_path_refinement -B build/tag_ch2_a3_2 -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build/tag_ch2_a3_2 --parallel
ctest --test-dir build/tag_ch2_a3_2 --output-on-failure
```

8/8通过，0失败，总时间约0.99s。

ASan/UBSan使用 `-fsanitize=address,undefined -fno-omit-frame-pointer` 构建并执行全部CTest：8/8通过，0失败，总时间约24.67s，未报告内存或未定义行为错误。

## 10. 接口一致性与结论

A2.2仍输出相同升序唯一索引，仅增加几何元数据。A3.1使用同一元数据完成严格绑定。A3.2允许占据图和代价图几何不同，通过世界坐标匹配。

当前具备进入A3.3的条件。本阶段未实现风险融合、权重、查询优先级、Nav2通信或在线目标选择，并在A3.2完成后停止。
