# Multi-Problem Production Capture Report

状态：离线选择链路 PASS，真实多 Problem 采集未执行。

`select_problems` 按 capture sequence 排序，最多选择两个不同 `candidate_batch_id`，并返回全部输入记录。重复 Problem、同 batch、选择上限、配置不匹配和候选 schema 错误均保留明确 `selection_status`/`selection_reason`。selector 不读取 reference/risk/sensitivity/planner result。

真实历史 C1 M=2/5/6/7 均进入适配器后被 K8 configuration gate 拒绝；这证明拒绝原因可追溯，不证明真实 episode 能产生两个 K8 合格 Problem。当前任务禁止新的采集、Explorer Start 和 NavigateToPose。

必要的真实下一轮条件：同一 episode 内两个不同 batch、K=8 configured horizon、严格 C1 PASS、唯一 runtime identity、完整 source/map binding、Stop/Cleanup 成功。
