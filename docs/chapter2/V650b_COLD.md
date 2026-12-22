# V6.50b 冷启动清理与恢复准入

650004 原件位于 ~/TAG_CH2_V650/runs/650004。persistent_lifecycle_gate.jsonl 180 轮均未通过，benchmark.log 中 smoother_server/change_state 回包超时，前三局无同类记录。支持间歇性故障判断，不能据此确定 DDS 底层原因。

timeline.jsonl 中无 Start 或导航提交。受控 SIGTERM 前后同一主进程 53 由 S 转 Z，退出码 -15。清理器随后对 lifecycle_manager 270 定向 SIGKILL，REAP empty=true。容器已删除。原 cleanup.json 失败保留，补记 COLD，原有文件 SHA-256 复核一致。仅恢复 650104 一次。正常探索验收不变。

|验证命令|结果|
|---|---|
|在 scripts/eval49 执行 `PYTHONPATH=../e1 python3 -B -m unittest test_formal test_batch test_shutdown test_response`|26 PASS，含原件副本补记、重复拒绝、非冷启动拒绝、未清空及信号异常、动作证据拒绝|
|`bash scripts/eval49/check_entry.sh`|11 PASS|
|`bash scripts/eval49/sandbox.sh`|3 PASS|
|`python3 -B scripts/e2/test_episode_metric_boundary.py`|12 PASS|
|`python3 -B scripts/eval49/batch.py reconcile --block B0-N1 --authorized`|补记一次，receipt.json 保留原 HOLD 与信号记录|
|`python3 -B scripts/eval49/batch.py check`|PREFLIGHT_PASS 93，Bookstore 队首 650104，待执行 45|

冻结清单依赖均被 Git 跟踪。验证范围止于恢复准入，后续运行以实时状态和正式回执为准。
