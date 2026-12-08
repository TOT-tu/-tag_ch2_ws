# Evidence index

本索引对应 `TAG_CH2-E2-OURS-BOOKSTORE-FIRST-POST-RECOVERY-PILOT`，大型原始文件不进入仓库。

| 类别 | 外部路径 | 关键结论 |
|---|---|---|
| 成功 preflight | `/home/robot/TAG_CH2_E2_OURS_BOOKSTORE_POST_RECOVERY_EVIDENCE/preflight_03/` | E2→E1 forwarding PASS；E1 invoked；runtime_started=false；Start/action=0 |
| Readiness | `/home/robot/TAG_CH2_E2_OURS_BOOKSTORE_POST_RECOVERY_EVIDENCE/readiness_01/` | Persistent lifecycle、地图/TF/Costmap/Action、10 秒稳定复查 PASS |
| 首个异常 | `readiness_01/episode/prestart_parameter_readback.json` | requested=32，returned=0，状态 FAIL |
| 后续 Runner 异常 | `readiness_01/episode/prestart_parameter_gate.log` | validate-readback/validate-audit 缺少 argparse 必需参数 |
| 清理 | `readiness_01/episode/process_cleanup_summary.txt` | Explorer、benchmark、TAG_CH2、collector、control session 有界清理确认 |
| 部署 | `/home/robot/TAG_CH2_E2_OURS_BOOKSTORE_POST_RECOVERY_BUILD_20261208/` | Debug build、二进制 SHA、Manifest；隔离验证 `MANIFEST_VALID` |

本仓库表格中的 `NOT_REACHED` 是真实状态，不是由缺失日志推断出的成功或失败。
