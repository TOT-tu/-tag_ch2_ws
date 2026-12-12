# TAG_CH2 Experiment 1：多 Problem 选择报告

状态：`EXPERIMENT1_CAPTURE_ENTRY_OFFLINE_PASS`。

实现入口：`scripts/experiment1/experiment1_capture_chain.py::select_problems`；调用重导出：`scripts/experiment1/experiment1_problem_selector.py`。

## 冻结语义

- 按 `capture_sequence` 升序处理，序号相同时保持输入顺序；
- 最多选择 2 条；
- 第一条必须是第一个合格记录，第二条必须来自不同 Candidate Batch；
- 重复 Problem ID、身份/C1/关系/候选不合格和缺 capture sequence 都保留但不选择；
- 超过上限的记录保留 `NOT_SELECTED/SELECTION_LIMIT_REACHED`；
- 函数不读取任何 reference、risk、sensitivity、planner result 或 flip 字段。

## 实际反例

专项测试覆盖：空输入、1/2/3 条输入、乱序 capture sequence、同 Candidate Batch、重复 Problem ID、C1 失败、缺 capture sequence、缺 information gain、Costmap identity 为 `NOT_VERIFIED`，以及向全部结果字段注入不同值后的选择一致性。

实际结果：`12/12 PASS`。结果字段独立性测试比较完整输出，而不是只比较最终数量。

## 边界

本选择器只证明离线输入记录上的研究选择语义。它没有启动 Explorer，没有订阅真实事件，也没有替代正式 C1/C2/C3/ROS 运行入口。因此不能证明真实 Episode 会在 90 秒内产生两个合格且不同 Batch 的 Problem。
