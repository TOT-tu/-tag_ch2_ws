# TAG_CH2-E1-R1-TRACE-DIAGNOSIS

## 状态与证据边界

`COMPLETE（离线诊断交付；不代表 E1 集成验收通过）`

本任务只读完成，未启动 Docker、ROS、Bookstore、Explorer、Service 或 Action，未修改生产代码和原始证据。

- 算法 HEAD：`a91ba01735c3c6bb39590c704eaed5b11189fb99`
- Explorer HEAD：`f3675a7966b5fe4dd739c012ee49ed49d961b6b3`
- 原始目录：`/home/robot/TAG_CH2_E1_DIRECT_RUNTIME_RECOVERY_R1`
- 目录文件数：35（15 个摘要、15 个 trace、4 个日志、1 个空 inventory；上传描述中的 36 与实际目录不一致）
- 上传压缩包 SHA-256：`7bf08371ae500ff5e83c79b5bf7758e5fa334b286a4336fb79112c1ef981e2dd`
- `frontier_process_inventory.txt` 实际为 0 字节，不能证明运行时 PID 身份。

证据分级：A=原始 JSON/日志；B=固定 SHA 源码；C=前序构建/部署记录；D=基于 A/B/C 的解释；U=现有证据无法确认。

## 15 次决策独立复算

| D | reason / terminal stage | submitted | matrix | query/selection/refreeze | 目标派发可证性 |
|---:|---|---:|---:|---|---|
|1|NO_QUERY_CANDIDATE / QUERY_SELECTION|2|2|2/3/0|trace 无 dispatch ID，U|
|2|QUERY_BUDGET_EXHAUSTED / QUERY_SELECTION|3|2|3/4/0|U|
|3|ACTION_FAILURE / COMPLETED|0|0|1/1/0|U|
|4|PREPARATION_TIMEOUT / INITIAL_FREEZE_ACQUIRE|0|0|0/0/0|U|
|5|HARD_INVALIDATION / DECISION_CURRENCY_CHECK|0|0|0/0/1|U|
|6|ACTION_FAILURE / COMPLETED|0|0|1/1/0|U|
|7|HARD_INVALIDATION / DECISION_CURRENCY_CHECK|0|0|0/0/1|U|
|8|ACTION_FAILURE / COMPLETED|0|0|1/1/0|U|
|9|ACTION_FAILURE / COMPLETED|0|0|1/1/0|U|
|10|ACTION_FAILURE / COMPLETED|0|0|1/1/0|U|
|11|HARD_INVALIDATION / DECISION_CURRENCY_CHECK|0|0|0/0/1|U|
|12|ACTION_FAILURE / COMPLETED|0|0|1/1/0|U|
|13|PREPARATION_TIMEOUT / INITIAL_FREEZE_ACQUIRE|0|0|0/0/0|U|
|14|ACTION_FAILURE / COMPLETED|1|1|2/2/0|U|
|15|HARD_INVALIDATION / POST_QUERY_CURRENCY_CHECK|2|1|2/2/1|U|

复算总计：15 次决策请求；决策终止为 `ACTION_FAILURE=7`、`HARD_INVALIDATION=4`、`PREPARATION_TIMEOUT=2`、`NO_QUERY_CANDIDATE=1`、`QUERY_BUDGET_EXHAUSTED=1`。实际提交 Planner 查询 8 次，Planner 提交前 Currency 拒绝 7 次，B3 结果为 `SUCCESS=7`、`FAILURE=1`；有效 Admission 6 次、矩阵更新 6 次。该统计不把决策终止类型与 Planner 失败混为一类。

重决策日志复核：TAG_CH2 请求 15 次，取消 13 次；D3—D14 对应 12 次取消后再次请求，取消至下一请求的间隔为 79.035、80.406、82.790、74.944、80.364、78.302、84.005、75.165、73.476、80.417、82.788、74.838 ms。第 15 次请求在全局预算耗尽后没有新的请求。

## 全部查询尝试

| D | edge | submitted | B3 | admission | accepted | cost before→after | rev | 直接结果 |
|---:|---|---|---|---|---|---:|---:|---|
|1|0→1|yes|SUCCESS|B3_CURRENT|yes|0.00918222→0.00948383|1|更新矩阵|
|1|1→2|yes|SUCCESS|B3_CURRENT|yes|0.0135551→0.0204078|2|更新矩阵|
|2|0→1|yes|SUCCESS|B3_CURRENT|yes|0.0253641→0.0395937|1|更新矩阵|
|2|0→2|yes|SUCCESS|B3_CURRENT|yes|0.0292507→0.030338|2|更新矩阵|
|2|2→4|yes|FAILURE|NO_RESULT|no|0→null|2|Planner/B3 failure|
|3,6,8,9,10,12|0→1|no|NOT_RUN|NO_RESULT|no|~0.01576→null|0|full currency not CURRENT|
|14|0→1|yes|SUCCESS|B3_CURRENT|yes|0.0157622→0.0191319|1|更新矩阵|
|14|1→3|no|NOT_RUN|NO_RESULT|no|0.00130955→null|0|full currency not CURRENT|
|15|0→1|yes|SUCCESS|B3_CURRENT|yes|0.0157623→0.0191319|1|更新矩阵|
|15|1→3|yes|SUCCESS|DIAGNOSTIC_ONLY|no|0.00130955→null|0|post-query hard invalidation|

查询统计：B3 `SUCCESS=7`、`FAILURE=1`、`NOT_RUN=7`；Admission `B3_CURRENT=6`、`DIAGNOSTIC_ONLY=1`、`NO_RESULT=8`；实际 accepted=6，矩阵更新 6 次。D15 的第二条查询虽 B3 SUCCESS，但为 `DIAGNOSTIC_ONLY`，不构成有效代价接纳。

## 源码审计

### A. full currency 与 refreeze

- `tag_ch2_real_decision_oracle.cpp:108-118` 在 Planner 提交前调用 `observe_full_currency_locked()`；只有 `FullCurrencyStatus::CURRENT` 才允许提交，否则返回 `STALE` 和 `full currency is not CURRENT before planner submission`。trace 没有输出该状态的具体字段，因此不能从 A 证据判定是 costmap、occupancy、TF、时间或 generation 哪一项触发，结论为 U。
- `tag_ch2_decision_cycle.cpp:301-306` 初始 formal freeze 获取失败直接产生 `PREPARATION_TIMEOUT:INITIAL_FREEZE_ACQUIRE`。
- `tag_ch2_decision_cycle.cpp:335-341` 决策前 `hard_response(currency)` 触发 `DECISION_CURRENCY_CHECK` 并进入 `perform_refreeze`。
- `tag_ch2_decision_cycle.cpp:448-455` 查询完成后 currency hard response 触发 `POST_QUERY_CURRENCY_CHECK`；D15 的第二查询为 B3 SUCCESS 但随后 DIAGNOSTIC_ONLY，说明查询结果到达而 post-query currency 门禁拒绝接纳。具体失效字段在现有 trace 中未记录。
- `tag_ch2_decision_cycle.cpp:488-503` 只有此前没有 hard invalidation 时才执行最终 currency 检查；此前失效不会被最终输出检查覆盖。

因此，`full currency not CURRENT` 是 Planner 提交前的非 CURRENT 门禁；`oracle currency hard invalidation` 是决策前或查询后 `hard_response` 判定。两者的具体底层变量无法由本轮 JSON 定位。

### B. Explorer 重决策路径

`frontier_explorer_core_dispatch.cpp:193-203` 每次 `try_send_next_goal()` 在 TAG_CH2 模式下只要有前沿序列就递增 decision ID 并请求决策；`frontier_explorer_node.cpp:1421-1426` 对非 ONLINE/FALLBACK 结果，只要 cleanup confirmed，就 `cancel_tag_ch2_decision()` 后立即 `core_->try_send_next_goal()`。后者会再次进入 `request_tag_ch2_decision()`，当前固定 SHA 中没有每个待导航机会的一次重决策计数或 backoff。因此日志中的连续请求放大由源码路径确认（B），不是仅凭日志推测。

### C. D14/D15 最终 DP

`tag_ch2_decision_cycle.cpp:458-477` 仅在 admission accepted 时写入 `cost_update_trace`；D14/D15 第一次查询确实更新矩阵。随后 `ACTION_FAILURE` 分支（约 480-487）把 `selection_status` 设为 `NO_VALID_DECISION` 并清空选择，因此 D14 不产生可派发目标。D15 的 post-query hard invalidation 进入 refreeze 失败后同样不会到达最终 DP。正常路径的最终 DP 在 `:504-517`，以 `matrices_equal(*frozen)` 决定是否使用工作矩阵；但当前审计没有 `final_matrix_revision`、DP 输入摘要或 dispatch UUID，无法证明 D14/D15 最终 DP 使用更新矩阵。

## 导航事件关联

`benchmark.log` 有 2 条 `Goal succeeded`，但摘要/trace 没有 Navigate goal UUID、dispatch ID 或坐标绑定字段；`offset_ns` 是决策内部 steady-clock 偏移，不能直接换算为 ROS 日志时间。因此只能记为时间上相邻的 A 事实，不能升级为 TAG_CH2 闭环证据。

## 根因分层与优先级

1. **A/B 已确认**：Planner 提交前和查询后存在严格 currency 门禁；失败决策在 Explorer 非有效结果路径中立即触发下一次 `try_send_next_goal()`，缺少有界重决策状态机。
2. **A 已确认、B 未定位**：D14/D15 有成功 Planner 与部分矩阵更新，但最终状态分别为 ACTION_FAILURE 和 POST_QUERY hard invalidation，未形成可派发结果；底层 currency 失效字段无法由现有证据确定。
3. **U**：两条 `Goal succeeded` 是否属于 TAG_CH2 目标，因缺少 UUID/dispatch 关联无法确认。

下一步优先级：先补充 full-currency 各字段快照和唯一的 decision→dispatch→Navigate UUID 链；再实现并离线测试一次重决策上限、迟到结果隔离和清理门禁；补齐 final DP 的矩阵 revision/摘要字段；最后再进行新的真实运行。不得放宽 currency、B3、Costmap 时效或风险规则。

## F6. 诊断统计勘误

- `refreeze_attempts=4`，`successful_refreezes=0`，`refreeze_rejected_by_budget=4`；D5、D7、D11、D15 均为 `MAX_REFREEZES_REACHED`。
- `ACTION_FAILURE` 是决策终止统计（7），不是 Planner 执行失败次数；实际 Planner 提交 8 次，提交前 Currency 拒绝 7 次，B3 `FAILURE=1`。
- 本次没有修改 R1 原始运行证据，没有重新执行测试，算法源码未修改；仅修正诊断报告和结构化统计。
- 进程 inventory 仍为空，D14/D15 没有严格最终 DP/导航 UUID 闭环；E1 在线集成仍为 `INCOMPLETE`。

## 证据完整性

原始文件均保留在仓库外；未复制日志或 JSON。前序运行的 inventory 为空，不能作为身份凭证。机器可读统计见 [TAG_CH2_E1_R1_TRACE_DIAGNOSIS_RESULT.json](TAG_CH2_E1_R1_TRACE_DIAGNOSIS_RESULT.json)。
