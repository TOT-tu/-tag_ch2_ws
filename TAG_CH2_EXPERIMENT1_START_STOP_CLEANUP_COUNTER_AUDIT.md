# Experiment1 Start/Stop/Cleanup Counter Audit

## 计数语义

`execution_counts_from_evidence()` 只读取 `runtime/real_execution_summary.json`、`runtime/process_cleanup.json` 和 dispatch evidence：

- attempt root 不存在：所有启动/Action 计数为 0，原因 `CHILD_DID_NOT_CREATE_ATTEMPT_ROOT`；
- summary 或 cleanup 缺失/不可解析：对应计数为 `NOT_VERIFIED`；
- process cleanup 中的真实进程名和 summary dispatch 数才可产生计数；不会因为父进程调用了 child 就写 1。

`finalize_capture()` 分开保存 strict-loader records、selection、adaptation failures、Stop status、active nonterminal goals、cleanup status、engineering success 和 Problem-data success。工程成功但无数据为 `CAPTURE_ENGINEERING_PASS / NO_ELIGIBLE_PROBLEM`；有数据但工程收尾失败为 `PROBLEM_DATA_PRESENT / ENGINEERING_INCOMPLETE`。

本轮受控 child 在正式 root 创建前退出，计数为 `Gazebo=0, Explorer=0, NavigateToPose=0, ComputePathToPose=0`。本轮全局真实运行计数同样为 0；没有 Stop/Action/cleanup 现场记录可以冒充真实证据。

`P0_RUNTIME_COUNTER_AND_ADMISSION_SEMANTICS=PASS`。
