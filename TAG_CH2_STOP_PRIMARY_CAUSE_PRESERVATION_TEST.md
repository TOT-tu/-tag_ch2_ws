# Stop Primary Cause Preservation

The Analyzer now parses all trusted current-Run structured Stop events. It
selects the first event whose category is not a normal control Stop or cold
initialization as `primary_explorer_stop_event`, while retaining the final
event as `latest_explorer_stop_event`.

The deterministic regression appends `Stopping exploration` after
`EXPLORATION_RECOVERY_EXHAUSTED:INPUT_REFRESH_COUNT_LIMIT`. It verifies that
the primary category remains `RECOVERY_BUDGET_EXHAUSTED`, the timestamp remains
the first event, and the latest event is still separately visible. A separate
old-Run event is rejected and cannot influence the current summary.

The producer side is also tested through the real Explorer C++
`stop_exploration_session` function, not by testing only hand-written log
strings. No broad substring matching is used for normal Stop classification.
