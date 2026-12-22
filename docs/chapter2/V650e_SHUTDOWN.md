# V6.50e 正式局关停验收与 650058 回放

Bookstore B1-N3，J-DA，种子 20264815。证据位于 ~/TAG_CH2_V650/runs/650058。唯一新增文件为 receipt.json，含原 HOLD，101 份原件 SHA-256 均未变化。

STOP_CONFIRMED 比 BRIDGE_SIGINT 早 1013.13 ms。PID 259 在桥接器和进程组 SIGINT 后的两份快照均处于 S，start_ticks 2050014、PGID 53 一致。benchmark.log 中 SIGINT 后报告 SLAM 退出 255。可确认退出阶段，未确定 255 的内部原因。35 份指标、地图、观察器与动作文件均非空，最晚提前 195.68 ms 落盘。五组均退出 0 且清空，Oracle 空闲，容器已删除。

正式验收 PASS。探索 46.4477 m、94.85 s，首次返航 17.38 s，全程 112.23 s。11 个导航终态含 10 次取消和 1 次成功。ROI 100%，配准 6 窗、中位 0.09045 m、面积 107.0025 m²。回执保留 SLAM 255 和六项组 SIGINT -2。

正式局以进程归属、存活快照、Stop 与信号时序、落盘和清理为准。关闭阶段的子节点非零退出码全部写入 warning。主进程和其他进程组仍按原门禁。probe 保留原组 SIGINT 处理及零告警要求。旧版回执对照时只排除原本未列入的 -2，仍重新验证原始退出记录。前 29 局回放一致。

|命令|结果|
|---|---|
|scripts/eval49 下 `PYTHONPATH=../e1 python3 -B -m unittest test_formal test_batch test_shutdown test_response`|36 PASS，含 650058 原件、未知子节点、提前死亡、残留、Stop 异常、晚写及 probe 拒绝|
|`bash scripts/eval49/check_entry.sh`|13 PASS|
|`bash scripts/eval49/sandbox.sh`|3 PASS|
|`python3 -B scripts/e2/test_episode_metric_boundary.py`|12 PASS|

冻结依赖均受 Git 跟踪。以上为离线回放与回归结论，剩余批次以实际回执为准。
