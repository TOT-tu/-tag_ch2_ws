# TAG_CH2 Experiment 1：K=8 与 C1 兼容性报告

状态：`PASS（离线结构兼容）`，不等同于真实 C1 导出已验证。

实现位置：`scripts/experiment1/experiment1_capture_chain.py`。

验证内容：

1. `M` 接受范围为 1–12，配置视距接受范围为 1–8，正式配置冻结为 8；
2. `effective_horizon(M)=min(8,M)`；M=2、3、4、5、6、7、8、12 均有专项断言；
3. relation 集合大小严格为 M²；robot source 为 `0→1..M`，前沿节点保留所有有向反向边，不含前沿自环；
4. Problem 导出记录必须同时报告 configured horizon 8 与 effective horizon；
5. 非法 M=0/13、H=9、缺 relation、relation 数量错误均被拒绝；
6. C1 `PASS`、Candidate identity、information gain、Map/Costmap/Planner identity 和 Scene identity 是入选前资格，不由报告字段手工覆盖。

实际测试：

```text
PYTHONPATH=scripts/experiment1 python3 -m unittest -v scripts/experiment1/test_capture_chain.py
Ran 12 tests ... OK
```

其中 K8/M 和 M² 相关断言在 `test_configuration_and_horizon_m2_to_m12`、`test_invalid_m_and_h_rejected`、`test_directed_relations_keep_robot_source_reverse_edges_and_no_self_loops`、`test_candidate_information_gain_and_identity_are_required` 中实际执行。

未验证：旧 C1 ROS 运行入口是否在真实部署中产生 K=8 的非空 M=4..7 Candidate Batch；本轮禁止 ROS/真实采集，因此不能将离线兼容性写成在线成功。
