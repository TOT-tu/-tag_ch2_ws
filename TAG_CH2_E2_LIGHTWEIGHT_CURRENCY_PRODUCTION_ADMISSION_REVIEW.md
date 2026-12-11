# TAG_CH2-E2 Lightweight Currency Production Admission Review

结论：`LIGHTWEIGHT_LIVENESS_ONLY`；不批准当前生产改造。

1. Current `ONLINE_ESTIMATE` is not a Raw-only bypass. Production first requires identity, valid action/path/result, cleanup and source evidence, then rejects Raw/epoch/geometry/Candidate/parameter/Planner/source hard invalidation as `DIAGNOSTIC_ONLY`.
2. The prior controlled test was invalid because it changed `raw_cost_changed` between Strict and Lightweight and directly injected `AdmissionKind::ONLINE_ESTIMATE`. It was removed from the build and replaced by a ROS Adapter test that calls the production admission path on one shared observation.
3. The corrected same-input result demonstrates a liveness/output difference: Strict returns `DIAGNOSTIC_ONLY`; a separately implemented test-only policy can produce a non-certified estimate for Raw-only plus its corresponding version fence.
4. Candidate identity, Planner identity, failed Action, invalid path, and unconfirmed cleanup remain rejection cases for both policies.
5. No reference decision is available. No test proves that an old Planner path remains feasible or that its cost remains safe after the Raw update. Consequently the observed output gain is not a quality or safety result.

Any future production design must use a new explicit non-certified estimate status, retain identity and execution checks, prevent the estimate from being reported as `B3_CURRENT`, and define current-map path feasibility and downstream navigation safety. Changing only `hard_invalidation` or reusing `ONLINE_ESTIMATE` is not acceptable.

No production Currency source was changed in this task.
