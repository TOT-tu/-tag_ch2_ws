# TAG_CH2-C2-2-CLOSEOUT-1 报告

状态：`COMPLETE（正式交付）`

## 修复摘要

- 受控 `PlannerActionExecutor` 现在要求显式 `before_submit_controlled` 许可；缺失或异常均 fail-closed，在线 B3 默认路径保持不变。执行结果只有“已接受 Goal 且收到真实结果”才标记 `action_terminal_confirmed`。
- 监督器在每条查询前重新验证 Context、问题身份、完整参数和 ROS 图；请求绑定 frame、几何、Planner 配置身份。C++ 提交门禁再次检查唯一服务/地图来源、Planner ACTIVE，以及 H0 的 frame、完整几何和全部字节。
- 查询后记录 Costmap 变化索引、NavFn 起始栅格及起始代价，并分类为 `NO_CHANGE`、`EXPECTED_NAVFN_START_CLEAR`、`UNEXPECTED_COSTMAP_MUTATION` 或 `GEOMETRY_CHANGED`；未预期变化即使恢复成功也阻断有效性。恢复仍执行双次 H0 读取确认。
- Context 受控策略身份包含服务等待、查询/清理期限、恢复间隔/期限、外层期限和变化策略；运行身份记录受控 Probe 二进制 SHA-256。路径审计记录 frame、点数、原始 XY、端点偏差、长度、统一代价及 L2 有效性。

## 构建与测试

使用镜像 `autonomous-exploration-benchmark:jazzy-harmonic`（`sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59`）完成独立 Jazzy Debug 构建；`NDEBUG` 未定义。

受影响 CTest：`test_tag_ch2_planner_query_contract`、`test_tag_ch2_planner_action_executor`、`test_tag_ch2_online_admission`、`test_tag_ch2_decision_ros_bridge` 均通过。新增受控执行器回归覆盖 Q1/Q2/Q4/Q5/Q7，门禁产生的 `c2_2_executor_cases.json` 对应全部 PASS。

阶段门禁实际执行：

```text
bash scripts/verification/verify_stage.sh --stage c2_2_controlled_query
```

结果：`c2_2_controlled_query: PASS`，机器报告位于 `/tmp/tag_ch2_verification/c2_2_controlled_query/20261117T093042Z-67021/verification_result.json`。

## 真实受控查询证据

运行目录：`/home/robot/TAG_CH2_C2_2_CLOSEOUT_1_VERIFY_20261117`

- 算法源码：当前工作区源码；探索器 SHA：`37db975e0ec26cba504a194b0d5dad2a22d6d012`。
- Context ID：`dee00a31808ad754d800c9304cadbd6257041d5273bc3f7f7d36115f22049fb5`。
- Probe 二进制 SHA-256：`f0f748e72a3b405b3426f782d3d12fd82af42f16fed05476b2f50b5005b27f43`。
- 0→1：真实 ComputePathToPose，Goal accepted，`SUCCEEDED`，H0 提交前相等，变化分类 `NO_CHANGE`，恢复双读相等。
- 1→2：真实 ComputePathToPose，Goal accepted，`SUCCEEDED`，H0 提交前相等；唯一变化索引 `10017` 与 NavFn 最近起始栅格一致，分类 `EXPECTED_NAVFN_START_CLEAR`，恢复双读相等。
- 两次均记录 raw path（frame `map`、点数、XY、路径长度、端点偏差）、统一代价和 `query_validity=L2_QUERY_VALID`；验证环境自身 `ComputePathToPose` 提交计数为 0，未发送 NavigateToPose。
- 严格地图同源仍为 `NOT_VERIFIED`，真实证据类型为 `REAL_ROS_VERIFIED`；本阶段只证明受控规划查询 L2 资格，不生成正式参考矩阵。

## Q1—Q8 关联矩阵

| 项目 | 实际证据 | 结果 |
|---|---|---|
| Q1 受控成功隔离 | `test_tag_ch2_planner_action_executor` / `c2_2_executor_cases.json` | PASS |
| Q2 显式门禁拒绝 | 同上 | PASS |
| Q3 H0/Context/实例认证 | 两次 `pre_query_qualification.json`、`baseline_before_submit` | PASS |
| Q4 门禁缺失或异常 fail-closed | 同上测试程序 | PASS |
| Q5 终态/路径审计 | 执行器测试及两份真实 audit JSON | PASS |
| Q6 Costmap 变化分类与双读恢复 | `query_0`、`query_2` audit JSON | PASS |
| Q7 在线 B3 回归与不污染 | 同上测试程序 | PASS |
| Q8 两条真实查询 L2 闭环 | `scripts/c2/check_c2_2_runs.py` | PASS |

检查命令：

```text
python3 scripts/c2/check_c2_2_runs.py /home/robot/TAG_CH2_C2_2_CLOSEOUT_1_VERIFY_20261117
```

输出 `PASS`，关系集合为 `{(0,1),(1,2)}`，成功查询数为 2。

## 交付边界

本阶段未修改探索器、DP、风险评分、Admission 数学定义或 C2-3/C3；未启动真实导航目标派发。阶段运行入口、脚本、C++ 源码、测试和阶段清单均纳入算法仓库 Git。Docker、真实地图、原始 ROS 日志和编译产物保留在仓库外，并在上述目录记录身份。

Git 提交与远程推送在全部检查通过后完成；探索器仓库保持干净且不变。
