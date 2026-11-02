# TAG_CH2-A2.1-Fix 旋转地图走廊边界数值修复报告

日期：2026-10-30
范围：仅修复 A2.1 地图坐标适配层；未执行 A2.2

## 1. 问题根因

A2.1 将局部端点变换到世界坐标并存为 `double`，随后在走廊接口中再执行世界到局部的逆变换。即使两个旋转矩阵在实数域中互逆，三角函数求值、乘加及 `long double -> double` 存储仍会产生若干 ULP 的误差。

原实现把往返后的局部端点直接传入 A1 的严格闭集函数：

- 栅格归属严格计算 `dist(center, segment) <= r_b`；
- 胶囊边界严格比较包围盒与地图边界。

因此理论上的距离 `1.0` 可能成为略大于 `1.0`，理论上的零距离可能成为微小正数，理论上的边界 `0` 或 `W*h` 也可能略微越界。A1 的行为本身正确，问题位于 A2.1 的浮点坐标适配层。

修复前已实际运行新增回归矩阵，结果为：

```text
angle=0          radius=1:17  radius=0:5  touching=VALID
angle=0.07       radius=1:16  radius=0:4  touching=VALID
angle=0.3        radius=1:12  radius=0:1  touching=TRUNCATED
angle=pi/4       radius=1:11  radius=0:0  touching=TRUNCATED
angle=pi/2       radius=1:17  radius=0:5  touching=VALID
angle=-1.2       radius=1:13  radius=0:1  touching=VALID
angle=2.8        radius=1:13  radius=0:1  touching=TRUNCATED
```

这确认了问题只在部分角度恰好不出现，不能依赖正交旋转测试代表一般旋转。

## 2. 修改文件、函数与代码位置

修改：

- `src/tag_ch2_path_refinement/src/tag_ch2_grid_geometry.cpp`
- `src/tag_ch2_path_refinement/test/test_tag_ch2_grid_geometry.cpp`

新增交付物：

- `TAG_CH2_A2_1_FIX_REPORT.md`
- `TAG_CH2_A2_1_FIX.patch`（本次修改的等价补丁）

未修改：

- `tag_ch2_grid_geometry.hpp`，公开接口不需要变化；
- `CMakeLists.txt`，现有测试目标可直接覆盖修复；
- A1 几何实现及测试；
- 代价模型、竞争 DP、路径精化、benchmark、Nav2 和 SLAM Toolbox。

主要代码位置（以最终文件行号为准）：

- `geometric_tolerance()`：`tag_ch2_grid_geometry.cpp:91`，计算尺度相关容差并执行分辨率上限保护。
- `capsule_inside_rectangle_with_tolerance()`：`:136`，统一连续胶囊四边界容差比较。
- `LocalCorridorEvaluation` / `evaluate_local_corridor()`：`:148` / `:156`，统一两个公开接口的局部端点、容差和完整性结论。
- `continuous_corridor_status()`：`:249`，只消费统一判定结果。
- `generate_corridor_bruteforce()`：`:259`，使用相同判定结果，并以 `r_b + epsilon_geo` 判断栅格中心。
- 七角度回归矩阵：`test_tag_ch2_grid_geometry.cpp:182`。
- 非有限半宽及精度不足拒绝测试：`:264` 和 `:298` 附近。

## 3. 数值容差定义与依据

定义尺度：

\[
S=\max\left(
h, |o_x|, |o_y|,
|q_i^w|, |q_j^w|,
|q_i^l|, |q_j^l|,
Wh, Hh, r_b
\right),
\]

其中点的绝对值表示其各坐标分量共同参与最大值计算。使用 IEEE-754 `double` 的机器精度：

\[
\epsilon_{mach}=\texttt{std::numeric_limits<double>::epsilon()}.
\]

A2.1 几何容差定义为：

\[
\epsilon_{geo}=64\,\epsilon_{mach}\,S.
\]

系数 64 为坐标往返中的减法、两次三角旋转乘加、端点距离及最终 `double` 舍入预留保守 ULP 余量。容差随实际坐标数量级变化，不是固定米制常数。

为防止大世界坐标配合过小分辨率时产生过宽容差，增加硬性可靠性条件：

\[
\epsilon_{geo}\le 10^{-4}h.
\]

即容差最多只能达到一个栅格间距的万分之一；若所需容差超过该值，抛出 `std::domain_error`，而不是扩大走廊并静默吞入外部栅格。容差下溢到不可表示的非零 `double` 时同样明确拒绝。

本任务复现地图中：

- `9x9, h=1, origin=(5,-17)` 的尺度上界为 17，`epsilon_geo` 约为 `2.4158453015843406e-13 m`；
- `32x32, h=0.7` 的地图尺度为 22.4，`epsilon_geo` 约为 `3.1832314562052486e-13 m`。

两者远小于栅格间距，足以吸收往返舍入误差，但不可能跨越到距离约一个栅格的明显外部中心。

具体比较规则：

- 栅格归属：`dist(center, segment) <= r_b + epsilon_geo`；
- 零半宽：`dist <= epsilon_geo`，只吸收数值上的零距离误差；
- 地图下边界：`value >= bound`，或 `bound - value <= epsilon_geo`；
- 地图上边界：`value <= bound`，或 `value - bound <= epsilon_geo`。

A1 的 `point_in_capsule()`、`capsule_bounding_box()` 和严格数学行为未作任何修改。

## 4. 修复前后对照

审查指定的三个案例：

| 案例 | 修复前 | 修复后 |
|---|---:|---:|
| `yaw=pi/4, r_b=1` | 11 个索引 | 17 个正确索引 |
| `yaw=pi/4, r_b=0` | 0 个索引 | 5 个正确索引 |
| `yaw=0.3` 边界恰好接触 | `TRUNCATED` | `VALID` |

修复后七个角度的实际输出：

```text
rotation_angle=0 radius_one_count=17 zero_width_count=5 touching=VALID outside=TRUNCATED
rotation_angle=0.07 radius_one_count=17 zero_width_count=5 touching=VALID outside=TRUNCATED
rotation_angle=0.3 radius_one_count=17 zero_width_count=5 touching=VALID outside=TRUNCATED
rotation_angle=0.785398 radius_one_count=17 zero_width_count=5 touching=VALID outside=TRUNCATED
rotation_angle=1.5708 radius_one_count=17 zero_width_count=5 touching=VALID outside=TRUNCATED
rotation_angle=-1.2 radius_one_count=17 zero_width_count=5 touching=VALID outside=TRUNCATED
rotation_angle=2.8 radius_one_count=17 zero_width_count=5 touching=VALID outside=TRUNCATED
```

完整索引集合仍为：

```text
r_b=1: [29,30,31,32,33,37,38,39,40,41,42,43,47,48,49,50,51]
r_b=0: [38,39,40,41,42]
```

测试对每个角度比较完整向量，而不仅比较数量。

## 5. 新增回归测试

保留原有 200 组固定种子随机端点交换测试及全部异常输入测试，并新增：

1. 角度 `0, 0.07, 0.3, pi/4, pi/2, -1.2, 2.8` 的完整矩阵。
2. 每个角度下 `r_b=1` 与未旋转基准的 17 项完整索引向量相等。
3. 每个角度下 `r_b=0` 与未旋转基准的 5 项完整索引向量相等。
4. 每个角度下连续胶囊同时接触左右边界时，两个公开接口均返回 `VALID`。
5. 每个角度下左侧明显越界 `0.1 m` 时，两个公开接口均返回 `TRUNCATED`。
6. 明显位于走廊之外的 `index=22` 不得出现；完整向量比较也同时阻止任何额外栅格。
7. `NaN` 和 `Inf` 半宽继续明确拒绝。
8. 世界坐标 `1e12` 配合分辨率 `1e-6` 的不可可靠组合触发容差上限，抛出 `std::domain_error`。

## 6. 统一边界判断

新增内部 `evaluate_local_corridor()`，一次完成：

1. 地图和半宽校验；
2. 两个世界端点到局部坐标的转换；
3. `epsilon_geo` 计算；
4. 胶囊包围盒与地图四边界的容差判断。

`continuous_corridor_status()` 与 `generate_corridor_bruteforce()` 均直接使用该结构中的 `fully_inside`。测试对七个角度分别比较两个接口的状态，避免一个接口为 `VALID`、另一个为 `TRUNCATED`。

## 7. CTest 与 Sanitizer 实际结果

普通构建实际命令：

```bash
cmake --build build/tag_ch2_a2_1 --parallel
ctest --test-dir build/tag_ch2_a2_1 --output-on-failure
```

实际结果：

```text
test_tag_ch2_cost_model       Passed
test_tag_ch2_competition      Passed
test_tag_ch2_refinement       Passed
test_tag_ch2_geometry         Passed
test_tag_ch2_grid_geometry    Passed
100% tests passed, 0 tests failed out of 5
Total Test time (real) = 0.60 sec
```

ASan/UBSan 实际命令：

```bash
cmake --build build/tag_ch2_a2_1_sanitize --parallel
ctest --test-dir build/tag_ch2_a2_1_sanitize --output-on-failure
```

实际结果：5/5 通过、0 失败，总时间约 `23.45 s`，未报告内存错误或未定义行为。

## 8. 等价补丁

工作区本身不是 Git 仓库，无法生成原生 `git diff`。本次源码和测试改动已整理为可审阅的 apply-patch 等价补丁：

- `TAG_CH2_A2_1_FIX.patch`

外部开发仓库和 benchmark 的既有状态未被本任务修改。

## 9. A2.2 准入结论

当前具备进入 A2.2 的条件：一般旋转、零半宽、边界接触、明确越界、完整索引集合、接口状态一致性、随机测试、异常路径及 Sanitizer 均通过。

A2.2 后续加速算法应继续以本参考实现的完整索引向量和状态为对照。本阶段未实现 Supercover、圆盘扩展或其他加速功能，并在 A2.1-Fix 完成后停止。
