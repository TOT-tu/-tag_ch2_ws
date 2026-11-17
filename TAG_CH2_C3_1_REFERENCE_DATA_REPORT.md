# TAG_CH2-C3-1 参考数据工具报告

状态：`COMPLETE（C3-1工具已验证；不授予C3_L3_REFERENCE_DATA_VALID）`

## 1. 基准与范围

- 算法基准：`056c9e571ac0e2a64240cc918296b204c77c5147`。
- C1 problem：`2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478`。
- C2 Context：`3cfa9830e6b410c803c083dafffee0404227ab30b5fe1edf2e3ef20fa729d1bb`。
- C2-3证据：`/home/robot/TAG_CH2_C2_3_VERIFY_20261117`。
- 本轮为纯离线工具开发；未启动ROS、Nav2、ComputePathToPose、NavigateToPose、Gazebo、bookstore或SLAM，未修改C1源目录和历史C2证据。

## 2. 实际修改文件

- `scripts/c3/reference_data.py`：类型化关系/attempt模型、C1/C2加载、路径和代价独立复算、matrix identity、CSV/矩阵生成。
- `scripts/verification/validate_c3_reference.py`：严格证据/数据集验证入口。
- `scripts/c3/build_reference_dataset.py`：仅生成 `C2_SAMPLE_DERIVED` 测试数据；`--formal` 在C3-1明确拒绝。
- `scripts/c3/tests/test_reference_data.py`：正例、C++黄金、边界及N1–N9负例/原子冲突测试。
- `scripts/verification/run_c3_1_checks.sh`：本阶段正式离线门禁。
- `src/tag_ch2_path_refinement/test/test_tag_ch2_cost_model_golden.cpp`、对应 `CMakeLists.txt`：生产C++统一代价函数的确定性黄金样例CTest。
- `TAG_CH2_C3_REFERENCE_DATA_FORMAT_V1.md`：修正成功重合单点路径规则、正式不完整数据政策和未授权多attempt政策。
- `TAG_CH2_C3_1_REFERENCE_DATA_REPORT.md`：本报告。

## 3. 五项技术决策落实

1. 成功路径非空；非重合请求需至少两点且非退化；`direct<=epsilon`时允许符合C++端点一致性合同的单点路径。
2. 严格有效矩阵才可进入正式数据集命名空间；`REFERENCE_DATA_INCOMPLETE`/`INVALID`只保留诊断。
3. 每条正式关系默认一次查询；未授权多个正式attempt被拒绝，不能挑选成功attempt覆盖首次失败。
4. Python独立复算与C++生产纯函数黄金样例交叉验证。
5. M²主边表、数值矩阵、状态矩阵、semantic ID和原子目标冲突保护均已实现。

## 4. 验证结果

正式门禁命令：

```text
bash scripts/verification/run_c3_1_checks.sh \
  <C1_problem> <reference_context> \
  /home/robot/TAG_CH2_C2_3_VERIFY_20261117 \
  /tmp/tag_ch2_c3_1_build/test_tag_ch2_cost_model_golden
```

结果：PASS。测试输出为机器可读JSON：

```json
{"atomic_existing_target":"PASS","cpp_python_golden":"PASS","negative_cases":"N1-N9 PASS","path_boundary_cases":"PASS","positive_dataset":"PASS","status":"PASS"}
```

纯C++回归：

```text
ctest --test-dir /tmp/tag_ch2_c3_1_build \
  -R 'test_tag_ch2_cost_model|test_tag_ch2_cost_model_golden' --output-on-failure
```

结果：2/2 PASS，Debug配置，未使用ROS。

严格C1与Context验证结果：PASS；关系集合由C1候选数动态生成，未硬编码run6105边集合。C2-3四条路径均通过独立折线、端点偏差、修正长度、lower bound和统一代价复算；报告值为：

| 关系 | 独立复算 `reference_cost` |
|---|---:|
| 0→1 | 2.9872943066643423 |
| 0→2 | 5.353847585208585 |
| 1→2 | 1.0810820105672772 |
| 2→1 | 1.0127633952712003 |

Python与C++黄金样例覆盖普通多点、端点偏差、重合单点、sensor range截断和非整数收益，全部在 `1e-9 + 1e-9*max(1,|b|)` 判据内一致。该容差只用于验证比较，不改变生产公式。

## 5. 主表、矩阵和身份

C3-1测试输出目录：`/tmp/tag_ch2_c3_1_positive.fd1q4j/dataset`。

生成结果为 `C2_SAMPLE_DERIVED`，不是正式C3数据集。四条合法有向边全部登记，生成3×3 `reference_matrix.csv` 与 `reference_status_matrix.csv`；manifest记录：

```text
reference_matrix_id = 9251eb3412af0561e386f59be98ec877160325c6c3984abf3716180eac5f6d6a
relation_accounting_complete = true
query_coverage_complete = true
all_reference_costs_valid = true
l3_qualification = NOT_GRANTED_IN_C3_1
```

发布器拒绝已有目标目录，测试确认不会覆盖。正式 `--formal` 参数在C3-1直接拒绝，正式有效矩阵发布留给C3-3。

## 6. 负例与边界矩阵

| 类别 | 结果 |
|---|---|
| N1 修改路径点/代价 | PASS，独立路径/代价不一致被拒绝 |
| N2 修改目标收益 | PASS，C1关系绑定被拒绝 |
| N3 修改起终点/yaw/frame | PASS，关系/request不一致被拒绝 |
| N4 删除关系 | PASS，M²覆盖失败 |
| N5 重复关系/attempt | PASS，重复审计边被拒绝 |
| N6 修改Context ID | PASS，Context绑定失败 |
| N7 删除恢复证据 | PASS，L2资格失败 |
| N8 失败伪装SUCCESS | PASS，路径/终态交叉检查失败 |
| N9 无效状态矩阵填数/身份篡改 | PASS，矩阵/manifest验证失败 |
| 重合单点路径 | PASS，符合现有C++端点规则时接受 |
| 非重合单点、非有限坐标、frame错 | PASS，拒绝 |
| JSON/CSV/矩阵和同名目标冲突 | PASS，拒绝或不覆盖 |

验证器使用显式异常和结构化失败，不依赖可被 `python -O` 关闭的assert作为主要门禁。

## 7. C2证据缺口与C3-2接口

C2-3审计仅保存从Nav2 Path提取的规范化XY序列，不是完整原始Path消息；本轮按 `path_xy_polyline` 处理并对该序列计算内容哈希。历史attempt没有独立正式attempt文件和原始Path文件，C3-1采用只读适配身份，未改写历史记录。离线验证不能证明历史ROS运行期间不存在未记录的外部节点或地图修改。

C3-2需要新增：通用M²边调度器、不可变attempt目录/索引、显式重试授权字段、阻断后`NOT_QUERIED`补记、逐边失败状态和原始证据持久化。不得绕过本轮validator或重开发Action生命周期。

## 8. 依赖覆盖与未验证能力

```text
RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS
```

本阶段正式依赖为上述Python工具、C++黄金测试、CMake注册、格式文档和门禁脚本，均将纳入本次Git提交。C1/C2真实地图、Costmap、Path和ROS日志、构建目录、Docker镜像保留在仓库外，并通过problem/context ID、证据路径和文件哈希关联。未验证真实批量调度、C3-3正式发布资格、数据集样本政策、A/B风险主口径和L3论文结论。

本阶段可报告：`C3_1_REFERENCE_DATA_TOOLS_VERIFIED`；不得报告：`C3_L3_REFERENCE_DATA_VALID`。
