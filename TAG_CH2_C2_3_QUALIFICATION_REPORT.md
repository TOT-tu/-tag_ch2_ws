# TAG_CH2-C2-3 资格闭环报告

状态：`COMPLETE（正式交付）`

## 基准与范围

- 算法基准：`9924f118f828b83857ef1df6598137f210f9dd0f`（本轮源码在此基础上完成 C2-3A 修复）。
- 探索器：`37db975e0ec26cba504a194b0d5dad2a22d6d012`，未修改。
- C1 problem ID：`2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478`。
- 真实证据：`/home/robot/TAG_CH2_C2_3_VERIFY_20261117`。
- 新 Context ID：`3cfa9830e6b410c803c083dafffee0404227ab30b5fe1edf2e3ef20fa729d1bb`。

## C2-3A 修复与验证

1. `query_validity` 在 Action 成功时先为 `PENDING_VALIDATION`，仅在 Costmap 变化合法且恢复两次 H0 一致后最终写入 `L2_QUERY_VALID`；失败写入 `REFERENCE_DATA_INVALID`。
2. NavFn 起点转换使用有符号边界检查；`EXPECTED_NAVFN_START_CLEAR` 仅接受唯一起点格、原代价非零且查询后代价为零。其它变化保持无效。
3. 外层期限触发 `request_stop()` 后继续处理 ROS 回调和 `executor.tick()`，直至有界清理完成；未确认时不执行 Clear，记录 `OUTER_DEADLINE_CLEANUP_UNCONFIRMED`。

Jazzy Debug 构建、`NDEBUG` 检查、`test_tag_ch2_planner_query_contract`、`test_tag_ch2_planner_action_executor`、`test_tag_ch2_online_admission`、`test_tag_ch2_decision_ros_bridge` 均通过。阶段门禁实际命令：

```text
bash scripts/verification/verify_stage.sh --stage c2_3_qualification
```

结果：`PASS`（最新门禁报告：`/tmp/tag_ch2_verification/c2_3_qualification/20261117T115506Z-81328/verification_result.json`）。

## C2-3B 四关系真实闭环

四条关系在同一 Context/H0、同一受控 Planner 实例中顺序执行，验证器 `scripts/c2/check_c2_qualification.py` 实际解析四份审计 JSON 并独立复算路径折线长度。

| 关系 | Action | query_validity | 参考代价 | Costmap 分类 | 恢复 |
|---|---|---:|---:|---|---|
| 0→1 | `SUCCEEDED` | `L2_QUERY_VALID` | 2.9872943066643423 | `NO_CHANGE` | 双读 H0 一致 |
| 0→2 | `SUCCEEDED` | `L2_QUERY_VALID` | 5.353847585208585 | `NO_CHANGE` | 双读 H0 一致 |
| 1→2 | `SUCCEEDED` | `L2_QUERY_VALID` | 1.0810820105672772 | `EXPECTED_NAVFN_START_CLEAR`，索引 10017 | 双读 H0 一致 |
| 2→1 | `SUCCEEDED` | `L2_QUERY_VALID` | 1.0127633952712003 | `EXPECTED_NAVFN_START_CLEAR`，索引 6777 | 双读 H0 一致 |

路径折线长度/修正长度分别为：0→1 `2.9844285619597315/2.9872943066643423`，0→2 `5.350981840503974/5.353847585208585`，1→2 `1.0457266709811142/1.0810820105672772`，2→1 `0.9774080556850373/1.0127633952712003`。四条均记录 raw XY、frame、点数、端点偏差、统一代价和完整 Action 生命周期；验证环境未调用 `NavigateToPose`。

## R1—R6 与覆盖结论

离线命令：

```text
python3 scripts/c2/check_c2_qualification.py \
  /home/robot/TAG_CH2_C2_3_VERIFY_20261117 \
  /home/robot/TAG_CH2_C1_FIXED_PROBLEM_VERIFY_20261115/real_bookstore_resume_02/problem_2c5ed321703c1576d290413717d6f6baf66afc16bedbc63f6e9e6a51fecc7478
```

结果：`R1_TO_R6=PASS`。

```text
expected_relations                 = 4
attempted_relations                = 4
recorded_relations                 = 4
l2_baseline_verified_relations    = 4
valid_reference_cost_relations    = 4
no_valid_path_relations            = 0
invalid_relations                  = 0
not_queried_relations              = 0
```

因此本阶段形成 `C2_QUALIFICATION_SAMPLE`，四条关系均达到 L2 查询资格。该样本不是 C3 正式参考矩阵，未生成 `edge_reference_costs.csv`、`reference_matrix.csv` 或风险特征文件；L3 仍未授予。

## 身份、依赖与限制

本轮运行二进制 `tag_ch2_controlled_query_probe` SHA-256 为 `63c06b0ba1b057a7a53fa6dc6d620c4b5b63dd433b33fe6ed8ff31439f380a7a`，镜像为 `autonomous-exploration-benchmark:jazzy-harmonic`，ID `sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`。正式运行脚本、验证器、阶段清单、源码及测试均纳入 Git；真实地图/Costmap、ROS 日志和容器构建产物保留在仓库外并由 problem ID、镜像 ID 和 Context 身份约束。`RUNTIME_DEPENDENCY_GIT_COVERAGE=PASS`。

严格地图同源仍为 `NOT_VERIFIED`；本阶段未启动 bookstore/SLAM、未修改探索器或在线算法、不进入 C3。
