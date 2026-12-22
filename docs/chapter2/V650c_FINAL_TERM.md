# V6.50c 关停验收与 650020 补记

原件位于 ~/TAG_CH2_V650/runs/650020。ME 在 B2-N1 只启动一次。20 个 UUID 均闭合，18 ABORTED、1 CANCELED、1 SUCCEEDED（首次返航）。EMPTY_VALID，探索 62.754 m、170.10 s，返航 9.79 s，全程 179.89 s。探索结束 ROI 100%，配准 6 窗，中位 0.0902 m，面积 107.0025 m²，两种阈值均通过。一次 controller_server/get_state 回包超时在稳定采样前恢复，读取两阶段记录与 response.lifecycle 复算一致。

Stop 后 ME、observer、collector 依次正常退出，四组均空。18 项关键文件在桥接器信号前落盘。SIGINT 等待超时后仅存 benchmark 主进程，受控 SIGTERM 后 -15。保留该 WARN 和 collision_monitor -11。容器已移除。原 cleanup.json 未改，64 份原件 SHA-256 复核一致。先在临时副本验证，再依据唯一 END 与登记身份排他新建 episode/result.json 和 receipt.json，原 HOLD 入回执，未重跑。全局调度队列检查通过，Bookstore 剩余 36 局。

|测试|结果|
|---|---|
|scripts/eval49 下 `PYTHONPATH=../e1 python3 -B -m unittest test_formal test_batch test_shutdown test_response`|27 PASS，含真实原件回放、模拟受控信号经过 Processes.close 与 evaluate，拒绝 -9、非空组、非 benchmark 异常、缺失 Stop、超时升级或最终 RPC 证据|
|`bash scripts/eval49/check_entry.sh`|11 PASS|
|`bash scripts/eval49/sandbox.sh`|3 PASS|
|`python3 -B scripts/e2/test_episode_metric_boundary.py`|12 PASS|

冻结清单所列依赖均由 Git 跟踪。本报告覆盖离线验收与补记，后续运行以批次日志及回执为准。
