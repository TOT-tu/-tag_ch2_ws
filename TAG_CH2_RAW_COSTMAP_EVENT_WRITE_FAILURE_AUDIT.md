# Raw Costmap event persistence audit

状态：`PASS`

Pair 和 Event 都使用临时路径、flush、长度检查和 `create_hard_link` 排他提交；不再使用 `exists()` 后 `rename()` 的可覆盖窗口。Pair 成功但 Event 失败时，`written_bytes`/pair evidence 保留，`event_write_failure` 和 `dropped_write_failure` 增加，且没有 Event COMPLETE 文件，因此不被计为完整 pair+event 证据。

事件状态机覆盖：`EVENT_TEMP_OPEN_FAILED`、`EVENT_WRITE_FAILED`、`EVENT_FLUSH_FAILED`、`EVENT_CLOSE_FAILED`、`EVENT_LENGTH_MISMATCH`、`EVENT_RENAME_FAILED`、`EVENT_TARGET_CONFLICT`、`EVENT_COMPLETE`。同身份 Pair/Event 目标均排他，不覆盖既有文件。

专项测试使用隔离临时目录和确定性故障注入，实际通过 open/write/flush/close 四类 Event 失败；Pair payload 保留但 `event_write_failure=1`、`pair_write_failure=0`。同身份冲突测试通过。
