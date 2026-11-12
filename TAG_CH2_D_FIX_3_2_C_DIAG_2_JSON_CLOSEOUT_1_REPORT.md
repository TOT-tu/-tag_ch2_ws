# TAG_CH2-D-Fix-3.2-C-DIAG-2-JSON-CLOSEOUT-1 报告

状态：`COMPLETE（正式交付）`

## 修改内容

- `src/tag_ch2_ros_adapter/include/tag_ch2_ros_adapter/tag_ch2_real_decision_probe_support.hpp`
  - 新增 `write_currency_diagnostics_json(std::ostream&, ...)`，集中实现完整 `currency_diagnostics` 序列化。
  - 保留事件、steady offset、完整版本/变化字段、`reasons`、截断标志和丢弃数量。
  - 对引号、反斜杠及控制字符执行 JSON 转义；身份失配保持 `full_currency_status:null`。
  - `serialize_currency_diagnostics_json()` 改为调用同一完整函数，兼容既有 canonical 字段。
- `src/tag_ch2_ros_adapter/src/tag_ch2_real_decision_probe.cpp`
  - 正式验证节点审计输出改用上述完整共享序列化函数；未改变 Action、Admission、DP 或生命周期逻辑。
- `src/tag_ch2_ros_adapter/test/test_tag_ch2_real_decision_oracle.cpp`
  - E1-A 生成 CURRENT JSON；E1-B 生成 raw Costmap 变化 JSON；E2 生成身份失配 JSON。
  - 测试实际调用生产序列化函数并写出 JSON 文件。
- `src/tag_ch2_ros_adapter/test/check_currency_diagnostics_json.py`
  - 使用 Python 标准库 `json.load` 解析上述生产输出，检查字段结构、值及 JSON 类型。
- `src/tag_ch2_ros_adapter/CMakeLists.txt`
  - 注册 `test_tag_ch2_currency_diagnostics_json`，依赖 Oracle 测试先生成 JSON 证据。

## 专项测试结果

| 项目 | 实际命令/证据 | 结果 |
|---|---|---|
| E1-A CURRENT | `ctest --test-dir /tmp/tag_ch2_diag2_json_ws/build/tag_ch2_ros_adapter -R test_tag_ch2_real_decision_oracle --output-on-failure`；`tag_ch2_e1_current.json` 经 `json.load` | PASS |
| E1-B raw Costmap | 同上；`tag_ch2_e1_raw_cost.json`，验证 `raw_cost_changed=true`、硬失效及版本字段类型 | PASS |
| E2 身份失配 | 同上；`tag_ch2_e2_identity_mismatch.json`，验证 `full_currency_observed=false`、`full_currency_status=null` | PASS |
| JSON 实际解析 | `ctest --test-dir /tmp/tag_ch2_diag2_json_ws/build/tag_ch2_ros_adapter -R test_tag_ch2_currency_diagnostics_json --output-on-failure` | PASS |
| 完整安全审计 JSON | Jazzy 容器内真实 Launch，`enable_real_query=false`、`prepare_timeout_s=0.2`；`python3` `json.load` 解析 `/tmp/tag_ch2_audit_verify.gJdbOG/TAG_CH2_D_FIX_3_2_C_AUDIT.json` | PASS；有界退出，Action 提交 0 |

专项 JSON 证据均来自测试生成的生产函数输出，未手工构造 JSON 样本。

## Jazzy Debug 构建与回归

使用镜像 `autonomous-exploration-benchmark:jazzy-harmonic`，构建配置：

```text
-DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
```

实际检查：

- `CMakeCache.txt` 为 `CMAKE_BUILD_TYPE=Debug`；
- `compile_commands.json` 未发现 `-DNDEBUG`、`/DNDEBUG`；
- `ctest --test-dir /tmp/tag_ch2_diag2_final_ws/build/tag_ch2_ros_adapter --output-on-failure`：10/10 PASS；
- 其中包含 `test_tag_ch2_real_decision_oracle`、`test_tag_ch2_real_decision_probe_support` 及新增 JSON CTest。

## 未验证边界

本阶段未启动 bookstore、真实 Nav2 `ComputePathToPose` 或 `NavigateToPose`。真实在线导航能力仍为 `NOT_VERIFIED`，不改变既有开放问题状态。

## Git

本阶段仅修改算法仓库，按 `tag-ch2-delivery` Skill 显式选择文件提交并推送。完整提交 SHA、远程 HEAD 与工作区状态见最终交付回执。
