# V6.50d 导航预算与评测验收

## 650026 补记依据

Bookstore B0-N2 ME 原件位于 ~/TAG_CH2_V650/runs/650026。Start 一次，Stop 已确认，ME_PROTOCOL 由第 101 次提交触发。上限 100，超出 1 次，最后 85 次坐标相同。观察器 10418 条状态记录，101 个唯一 UUID 与 ME 接受集合一致，85 成功、15 中止、1 取消，最后的取消由观察器确认。无正常 END 和返航。四组退出 0 并清空，容器已移除。保留 SLAM -6 和 collision_monitor -11 关机告警。

末次有效图与清理图均为 39522/39522，配准 7 窗，面积 107.0025 m²，中位 0.09005 m，0.20 m 通过，0.15 m 未验证。末图覆盖率仅作诊断，正式探索里程和时间缺少结束边界，保留 NOT_MEASURED。唯一补记文件为 receipt.json，保留 original_hold、协议偏差和失败分母。原先不存在的 result.json、actions.json 及 END 均未补造。60 份原件 SHA-256 复核一致。

## 规则

- 正式上限保持 100。四方法运行期触达上限即停止，收尾继续检查进程与终态。ME 独立进程通过轮询发现超限，最多容许 1 次有据可核的超出，仅按失败记账。该策略无法保证在上游第 101 次发送之前拦住它。超出更多或终态缺失仍停批。
- 相同 ME_END 重复记告警，冲突与重复 UUID 拒绝。关机信号须通过 PID、时序、进程组与落盘门禁，受控 -15 还须有 launch 明确发信号的日志。启动前多次 RPC 失败只在零动作、清理完整时走原一次恢复机制。
- 仓库镜像中 navigation_with_slam.launch.py 对应 slam_toolbox_mapping.yaml 配置周期 0.3 s。正式目录 15 个 POSE_SAMPLE 的最大地图接收年龄 0.194 s。样本不能代表连续发布间隔或高负载尾部，暂维持 5 s。

## 回归

|命令|结果|
|---|---|
|scripts/eval49 下 `PYTHONPATH=../e1 python3 -B -m unittest test_formal test_batch test_shutdown test_response`|32 PASS，含 650026 原件副本、超限、缺失终态、截断、冲突事件、关机信号、冷启动|
|`bash scripts/eval49/check_entry.sh`|13 PASS，含运行与停止、预算退出经过 episode.main|
|`bash scripts/eval49/sandbox.sh`|3 PASS，含真实 ME 节点与模拟导航|
|`python3 -B scripts/e2/test_episode_metric_boundary.py`|12 PASS|

初次回归中旧冷启动样本缺少 COLD_BOOT，临时副本的终态与观察器文件改写时间触发 LATE_FILE。补足合成启动事件，在测试副本隔离修改与文件时间后确认目标异常 UNKNOWN_TERMINAL。既有 13 局原件重验与回执一致。冻结清单 89 项均受 Git 跟踪，外部清单原样校验。新增分支尚无未来真实局的在线验证。
