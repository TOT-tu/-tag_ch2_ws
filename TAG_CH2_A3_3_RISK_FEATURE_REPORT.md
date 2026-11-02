# TAG_CH2-A3.3 路径代价失真风险评分报告

日期：2026-10-31。范围仅限三项走廊环境特征的统一计算与风险融合；未执行 A4、Nav2 查询、排序、DP 或在线探索集成。

## 1. 前置检查与文件清单

实施前确认：`FastCorridorResult` 已保存完整 `GridGeometry`；`grid_geometry_exactly_equal()` 已存在；A3.1 同时检查总格数和完整几何；A3.2 导航代价暴露模块已进入当前构建。修改前 8/8 CTest 通过。

新增：

- `include/tag_ch2_path_refinement/tag_ch2_risk_features.hpp`
- `src/tag_ch2_risk_features.cpp`
- `test/test_tag_ch2_risk_features.cpp`
- `TAG_CH2_A3_3_RISK_FEATURE_REPORT.md`
- `TAG_CH2_A3_3_RISK_FEATURE.patch`
- `TAG_CH2_A3_3_CTEST.log`
- `TAG_CH2_A3_3_SANITIZER.log`

必要修改：`src/tag_ch2_path_refinement/CMakeLists.txt`，仅将新源文件和测试加入构建。A1—A3.2、代价模型、竞争DP和路径精化源码均未修改。

## 2. 统一风险接口

`compute_corridor_risk()` 输入已验证的占据图、已验证的代价图、世界坐标端点、半宽、占据阈值、`RiskWeights` 和可复用 `FastCorridorWorkspace`。它依次调用：

1. `generate_corridor_fast()`；
2. `compute_occupancy_features()`；
3. `compute_navigation_cost_exposure()`；
4. 三特征全部有效后执行常数时间加权求和。

`RiskFeatureResult` 保留完整走廊、两个底层特征结果、三个可选特征、可选风险、走廊格数、有效代价样本数、覆盖比例和诊断文本，便于核对状态来源。未重写任何占据、未知或代价统计公式。

## 3. 数学公式与代码对应

环境特征为 `g=[occupied_ratio, unknown_ratio, cost_exposure]`。风险严格按：

`R = alpha_occ * rho_occ + alpha_unk * rho_unk + alpha_cost * rho_cost`

计算。该值表示相对环境失真风险，不解释为校准概率。计算只在三个底层特征均有效时发生。数值结果若只因允许的 `1e-12` 权重和舍入误差略越过端点，则饱和到 `[0,1]`；这不修改内部加权和、不归一化权重。

## 4. 权重验证

三个分量必须有限且非负；使用 `long double` 累加并要求 `abs(sum-1) <= 1e-12`。负数、NaN、Inf、明显小于或大于1的和均抛 `invalid_argument`。接近1且落在容差内的输入接受，但原权重原样保存和使用，绝不自动归一化。占据阈值在统一入口预先检查为 `[0,100]`，因此即使走廊随后截断，非法阈值也不会被隐藏。

## 5. 缺失状态传播

- `VALID`：三个特征均存在，提供风险评分。
- `TRUNCATED`：连续胶囊超出占据图覆盖；三个特征及风险均缺失。
- `EMPTY_CORRIDOR`：走廊完整但无栅格中心；不除零，风险缺失。
- `NO_VALID_COST`：占据/未知特征继续保留，代价暴露与风险缺失；即使代价权重为0也不放宽完整三特征契约。

`cost_sample_coverage = valid_cost_sample_count / corridor_cell_count`，只作诊断，不参与风险公式，也没有新增覆盖率阈值。非法地图、完整几何不一致、非法索引和数值问题仍由已有模块抛出明确异常。

## 6. 确定性测试

全部通过：

- 索引 `{11,12,13}`，占据值 `80,-1,20`，代价 `0,127,254`，权重 `(0.4,0.2,0.4)`：三个特征为 `1/3, 1/3, 0.5`，风险为 `0.4`；
- 全零风险得到 `VALID` 且风险0；全占据与最大有效代价得到风险1；
- `(1,0,0)`、`(0,1,0)`、`(0,0,1)` 分别等于对应特征；
- 权重非法值及容差边界；截断、空走廊、全部255的无有效代价；
- 部分覆盖：3个走廊样本中2个有效，覆盖率 `2/3`，仍按有效代价均值正常评分；
- 端点交换集合与风险不变；yaw为0、π/4、π/2时结果一致；
- 旋转占据图配合0.5m异分辨率代价图正确映射 `{53,55,57}`；
- 同总格数但几何元数据不同被拒绝；非法阈值在截断路径上仍被拒绝。

## 7. 随机独立对照

固定种子 `0xA330C0DE`，完成1000组有效随机输入。覆盖占据值、代价值0—255、阈值、合法随机权重、端点方向和长度、半宽、分辨率、原点及yaw。参考过程直接遍历最终走廊索引，独立计算占据数、未知数、有效代价累计值、归一化代价及加权风险，不调用待测风险函数的统计结果。

结果为1000/1000状态、三个特征、有效样本数和风险一致，全部有效评分位于 `[0,1]`。另执行50组随机截断、50组随机全未知代价以及50组随机非法权重传播检查，均满足缺失或拒绝契约，无差异复现项。

## 8. 有效代价覆盖与复杂度

基本案例覆盖率1；部分覆盖案例为2/3；无有效代价案例为0。重复映射到同一代价格的占据走廊样本仍沿用A3.2逐样本语义。

工作区由调用方复用。每条关系不扫描整幅占据图或代价图：A2.2负责快速候选生成；A3.1对走廊执行一次 `O(N_B)` 遍历；A3.2再执行一次 `O(N_B)` 世界坐标映射和采样；融合为 `O(1)`。地图数组全量编码校验只在验证型地图对象构造时执行一次。

## 9. 实际构建与测试结果

普通构建：

```bash
cmake -S src/tag_ch2_path_refinement -B build/tag_ch2_a3_3 -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build/tag_ch2_a3_3 -j2
ctest --test-dir build/tag_ch2_a3_3 --output-on-failure
```

结果：9/9通过，0失败，总时间1.01秒。包含原有代价模型、竞争DP、精化、A1、A2.1、A2.2、A3.1、A3.2及新增A3.3测试。

Sanitizer构建使用 `-fsanitize=address,undefined -fno-omit-frame-pointer`，并设置 `ASAN_OPTIONS=detect_leaks=1:halt_on_error=1`、`UBSAN_OPTIONS=halt_on_error=1`。结果：9/9通过，0失败，总时间24.61秒，无ASan/UBSan报告。

原始日志见 `TAG_CH2_A3_3_CTEST.log` 和 `TAG_CH2_A3_3_SANITIZER.log`。

## 10. 兼容性与结论

A3.3直接组合A2.2、A3.1和A3.2的公开接口与现有状态，不改变其数学行为。完整地图几何绑定仍由底层接口强制执行；双地图允许不同几何并继续使用A3.2世界坐标匹配。

当前具备进入A4整体集成验收的条件。本阶段按要求停止，未修改`RiskMap`、`rank_query_candidates()`、DP、路径精化、Nav2查询或在线目标选择。
