# TAG_CH2-B3.3 查询生命周期、版本管理与多边规划验证报告

## 结论

B3.3已完成。查询入口现在以同一不可变`JointDecisionSnapshot`为边界，按确定性关系顺序执行
有预算、严格串行的`ComputePathToPose`请求；每次发送前后均调用
`check_joint_snapshot_currency()`。成功但过期的路径只保留诊断代价，不能进入当前精化代价集合。
本阶段未调用`NavigateToPose`，未修改A4排序、DP、风险公式或探索器源码。

## 修改清单

- `tag_ch2_nav2_planner_adapter.cpp`：只有`SUCCEEDED + error_code=0`可进入成功路径；
  `ABORTED + 0`、`REJECTED`均不能成功。
- `tag_ch2_query_lifecycle.hpp/.cpp`：新增服务器等待、goal pending、active、取消清理和终态状态机，
  独立保存查询终态与Action清理状态；提供预算及currency结果门控。
- `tag_ch2_single_edge_query.cpp`：原B3.2入口升级为单边/多边共用的有界串行执行器。
- `tag_ch2_bounded_edge_query.launch.py`：默认预算5、服务器等待5 s、查询10 s、清理5 s、准备30 s、
  总墙钟60 s。
- 两个专项测试：补充Action反例、迟到handle/结果、单在途门禁、预算、STALE隔离及地图内容版本反例。
- `TAG_CH2_B3_3_EVIDENCE/`：保存小型真实查询、运行环境和Stop摘要；完整日志只保留本地。

## 生命周期与预算

每条请求具有单调query ID。服务器尚不可用时进入`WAITING_FOR_SERVER`，5 s后返回
`SERVER_UNAVAILABLE`且不消耗预算。Goal实际提交时才执行`QueryBudget::record_submission()`；成功、拒绝、
超时和规划失败均不退还预算。

客户端超时立即锁定`TIMEOUT`。已有goal handle时，在ROS上下文有效期间请求取消；handle迟到且被接受时
立即取消。取消服务响应仅表示请求已受理，只有Action结果回调才确认服务器终态。清理未在5 s内确认时
记录`UNCONFIRMED`并停止批次，不能启动下一条请求。迟到成功结果不能覆盖`TIMEOUT`。

同一冻结候选池的默认顺序为：全部`e0j`按目标编号升序，再按source/target升序排列`eij`。任何时刻
最多一条Action未确认终止。准备和批次总墙钟也有独立期限。

## 版本与结果隔离

发送前currency不是`CURRENT`时，不发送Action、不消耗预算并停止该冻结批次。Action结束后再次检查：

- 规划成功且前后均为`CURRENT`：诊断代价和当前精化代价均存在，`refined=true`；
- 规划成功但查询后版本变化：最终状态为`STALE`，保留路径及诊断代价，当前精化代价为空；
- 规划失败：保留原失败状态，不构造推测代价。

请求仍携带joint/candidate/map snapshot ID、epoch、占据图/代价图content version、session/batch、来源
revision、参数指纹、本地参数版本和冻结端点。这里的`CURRENT`只代表B2可观察版本未变，不证明Nav2
内部costmap在规划期间被冻结，也不构成严格地图同源认证。

## SYNTHETIC_TEST

在`autonomous-exploration-benchmark:jazzy-harmonic`的ROS2 Jazzy环境中构建最终源码并执行：

```bash
colcon build --packages-select tag_ch2_path_refinement tag_ch2_ros_adapter \
  --build-base build/tag_ch2_b3_3 --install-base install/tag_ch2_b3_3 \
  --cmake-args -DBUILD_TESTING=ON
colcon test --packages-select tag_ch2_path_refinement tag_ch2_ros_adapter \
  --build-base build/tag_ch2_b3_3 --install-base install/tag_ch2_b3_3
colcon test-result --test-result-base build/tag_ch2_b3_3 --verbose
```

结果：核心算法11/11、ROS适配3/3，共14项通过，0失败。专项覆盖：

- `ABORTED + 0 + 有效Path`、`REJECTED + 203`和`CANCELED + 0`不产生虚假成功；
- 超时后迟到成功不能覆盖`TIMEOUT`；迟到accepted handle产生取消命令；清理未确认不能启动下一条；
- 服务器等待有界返回`SERVER_UNAVAILABLE`；提交计数不超过预算；
- 同一持续存在的`MapSnapshotStore`分别检测`OCCUPANCY_CONTENT_CHANGED`和
  `COST_CONTENT_CHANGED`；内容相同但receive version增加仍为`CURRENT`；
- 成功路径在查询后版本变化时转为`STALE`，诊断代价保留、当前代价清空。

## REAL_ROS_VERIFIED

环境：bookstore、ROS2 Jazzy、镜像`autonomous-exploration-benchmark:jazzy-harmonic`。唯一探索器源码
revision为`43c2d60b926190d615670d38f7d765124f42b037`；`planner_server`为active，实际插件为
`GridBased`，Action为`/compute_path_to_pose`。实际查询二进制SHA-256为
`0120deaddc46378c7039ce8be0e2020f8deedce28ce2c07b6997dbb72c602f4e`。实测后只增加了CSV中的
currency原因列和未确认超时的终态标签；不改变请求、版本判定、取消或代价逻辑。该交付源码重新构建和
3/3适配测试通过，交付二进制SHA-256为
`075b8ce2e8af7d4c8a6fb4f561a9782b5d390f1097393aefdb18169e95d4fc32`。

最终二进制的预算设为5。实际e0j请求在发送前为`CURRENT`，Nav2于4.23 ms客户端墙钟内返回成功路径，
`planning_time=0`（原样记录）；路径长度8.06062，启发式代价7.07086，诊断规划代价8.09110。
查询后raw Costmap content version已变化，因此最终状态为`STALE`、当前精化代价为空，并停止该冻结批次。
提交数1，不超过预算5。

另一次真实批次覆盖`eij (1→2)`：Nav2成功、路径长度12.25156，但查询期间占据图content version变化，
同样只保留诊断代价12.28692并停止。一次较早的同阶段运行得到`e0j`前后均`CURRENT`的成功样本，当前
精化代价2.49682。三条记录属于独立冻结批次，未合并成同一代价矩阵。

动态SLAM地图在数毫秒查询窗口内持续发生内容更新，故未强行完成5条同快照请求，也未放宽currency判据。
这验证了“版本变化即停止批次”的安全行为，但没有形成同一冻结快照下3条当前有效路径；该样本量限制归入
OI-08后续论文实验。完整字段见
`TAG_CH2_B3_3_EVIDENCE/TAG_CH2_B3_3_FINAL_QUERIES.csv`和附加摘要。

使用不带`-t`的正式控制命令立即Stop；响应为`accepted=true, scheduled=false`，一个完整观察窗口内目标
派发计数保持`19→19`。未运行第二个探索器，B3.3节点未发送任何`NavigateToPose`目标。

## NOT_VERIFIED与后续边界

- OI-02仍OPEN：候选、双地图和Nav2内部地图没有可信内容级绑定。
- OI-05仍OPEN：A4旧查询范围、缺失风险和attempted/refined决策集成未在本阶段修改。
- OI-06仍OPEN：规划查询端点已冻结并实测，但探索器最终派发端点一致性尚未证明。
- OI-08仍OPEN：已有少量真实规划代价及STALE样本，不等于风险—偏差模型或论文实验有效。
- 取消拒绝、Nav2异常和进程退出的在线低概率边界仍由OI-07跟踪；状态机合成回归已通过。

因此，B3.3查询管理代码具备提交并等待源码审查的条件；进入决策集成前仍须处理OI-02/OI-05/OI-06，
不得把本次Git交付解释为论文方法验收。
