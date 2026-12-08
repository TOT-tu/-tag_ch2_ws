# Stop Event Run/Session Identity Contract

`run_id` is the Runner-owned `episode_boundary_episode_id`. It is the primary
identity of `EXPLORATION_SESSION_STOP_REQUESTED` and is independent of
`DECISION_ACCEPTED`. `session_id` is the optional Candidate Export Session;
when candidate export is disabled it is `NOT_APPLICABLE`.

The Explorer emits both identities before clearing runtime state. The
Analyzer accepts an event only when `--run-id` is present, non-empty, and equal
to the event `run_id`; `NOT_AVAILABLE` is rejected for both identities. A
Candidate Session may corroborate a decision log, but a decision acceptance is
never required for stop-event validity. Missing or mismatched identity fails
closed.

The event source is fixed to `frontier_explorer_core` and
`FrontierExplorerCore::stop_exploration_session`; timestamp, reason, category,
and bounded counters remain diagnostic fields only.
