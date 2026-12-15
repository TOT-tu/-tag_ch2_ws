# TAG_CH2-DA-ETPP-FULL-QUERY-V1 离线开发交付报告

## 1. 交付边界

本轮基于 Algorithm 分支 `feature/ch2-da-etpp-full-query-v1`，从开发基线
`15a370dbe28f139d9707dd60c5f2651041986b7d` 创建，当前源码提交为
`008533cb154cc779b80bee2cc13fce7fc4a8515c`。Explorer 仅用于接口构建，分支
`tag-ch2-dev`，SHA `11bf6c2a542d`。

本轮没有启动 Gazebo、Explorer、Nav2 Action，也没有产生新的科研 Episode；26 个
Problem 只作为冻结离线机制验证数据使用。历史 Legacy 和 Paper Layered 策略、原始
数据及历史回归结果未覆盖。

## 2. 实现内容

- `tag_ch2_da_etpp.hpp/.cpp`：实现可配置的 `tau=0.10` 和
  `lambda_theta=0.20`，固定首目标 exact-K 代价带、DA、余弦方向评价和四种融合模式。
- `FULL_MATRIX_QUERY_V1`：按 `0 -> frontier` 及 `frontier -> frontier` 的全部合法
  有向关系，确定性枚举 `M^2` 条关系；不调用风险、临界扰动或敏感性排序。
- 完整查询沿用 Frozen identity、query lifecycle、admission、trusted explicit
  unreachable、失败/部分矩阵和最终安全选择路径。普通失败不会被替换成估计值。
- `compute_first_target_competition()` 和 `compute_fixed_first_cost_forward()` 继续
  负责 exact-K 代价计算；DA/方向只改变固定首目标代价带内的首目标选择。
- 新增四个独立策略身份：
  `FULL_MATRIX_QUERY_V1`、`FULL_MATRIX_DA_V1`、`FULL_MATRIX_DIRECTION_V1`、
  `FULL_MATRIX_DA_DIRECTION_V1`。Legacy/Paper Layered 未改名、未覆盖。
- 新增离线批量入口：
  `scripts/da_etpp/run_frozen_26p_da_etpp.py`。

当前冻结输入未包含Planner真实路径长度矩阵，因此26个Problem使用候选点欧氏距离
代理，并在结果中标记 `EUCLIDEAN_FRONTIER_PROXY`。这不是原作者DA自由空间采样的
精确复现，也不是Planner路径长度证据。

## 3. 离线结果

批量结果位于本目录的 `TAG_CH2_DA_ETPP_FULL_QUERY_RUNS.jsonl`、CSV和JSON摘要中。

| 模式 | Problem数 | 关系总数 | M²完整解析 | 敏感性查询 | 有效首目标 | 与冻结参考首目标一致 | 总决策损失 |
|---|---:|---:|---:|---:|---:|---:|---:|
| FULL_MATRIX_QUERY_V1 | 26 | 3640 | 26/26 | 0 | 24 | 24 | 0 |
| FULL_MATRIX_DA_V1 | 26 | 3640 | 26/26 | 0 | 24 | 18 | 5.22186800287311 |
| FULL_MATRIX_DIRECTION_V1 | 26 | 3640 | 26/26 | 0 | 24 | 24 | 0 |
| FULL_MATRIX_DA_DIRECTION_V1 | 26 | 3640 | 26/26 | 0 | 24 | 18 | 5.22186800287311 |

两项无输出均对应冻结参考本身没有 exact-K 可行序列；不是查询未完成。四种模式
均完成全部 `M^2` 关系，且关系无重复。`FULL_MATRIX_QUERY_V1` 的完整矩阵 DP 与
冻结参考 DP 一致；DA融合在本数据和欧氏代理下改变了部分首目标，不能据此宣称优于
DP，也不能据此宣称原作者DA已被复现。

## 4. 专项测试矩阵

| 项目 | 状态 | 证据 |
|---|---|---|
| DA/方向单元测试 | PASS | `test_tag_ch2_da_etpp` |
| 完整矩阵关系枚举、去重、M²计数 | PASS | `test_tag_ch2_offline_evaluator`、26P批量摘要 |
| 成功/可信不可达/普通失败边界 | PASS | offline evaluator专项夹具；普通失败保持 `PARTIAL_MATRIX` |
| exact-K DP及Legacy回归 | PASS | Algorithm CTest 18/18 |
| Python批量回放 | PASS | 26 Problems × 4模式 = 104记录 |
| ROS Jazzy核心与adapter构建 | PASS | 隔离容器构建完成 |
| ROS Jazzy算法核心测试 | PASS | 18/18 |
| ROS adapter CTest | FAIL（环境/历史依赖） | 23/28通过；3项缺当前Explorer typesupport符号，2项缺仓库外历史目录 |

ROS adapter失败原始症状为：
`undefined symbol: ...get_message_type_support_handle<...TagCh2FrontierBatch...>`。
另外两项失败依赖 `/home/robot/TAG_CH2_C1_FIXED_PROBLEM_VERIFY_20261115/...`，该
仓库外目录当前不存在。上述失败不影响纯C++核心及离线四模式结果，但意味着本轮不应
报告ROS真实运行就绪或真实探索验证通过。

## 5. 方法边界与后续条件

本轮交付的是可运行的核心/离线完整矩阵版本，不是新的真实Bookstore实验结果。
DA要升级为原作者意义上的有效比较，下一阶段必须提供与候选集合绑定、身份明确的自由
空间参考位置或Planner物理路径长度，并重新设计独立验证Problem；不得把本报告的欧氏
代理结果当作该证据。

本轮未修改第二章Word正文，未修改正式在线Currency放行条件，未启动新的真实探索。
