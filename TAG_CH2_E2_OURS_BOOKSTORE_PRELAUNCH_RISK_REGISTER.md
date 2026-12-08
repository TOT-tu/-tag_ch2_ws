# Ours Bookstore prelaunch risk register

| ID | Risk / historical observation | Current assessment | Impact | Action before real run |
|---|---|---|---|---|
| R1 | Historical post-query currency invalidation / redecision exhaustion | Current oracle and refreeze gates reject stale or incomplete evidence; no current defect confirmed | Safety / progress | Keep as monitored; require runtime evidence if a real run is later authorized |
| R2 | Long Nav2 `ABORTED` intervals in historical Ours/P03 traces | Navigation-dependent historical behavior; not attributable to decision mathematics from available evidence | Progress / timeout | Do not reinterpret as algorithm proof; use runtime diagnostics under a separate authorization |
| R3 | Repeated planner/query attempts and bounded timeout | Current query budget and planner action contracts are explicit; selected regression passes | Runtime budget | Preserve bounded budgets and inspect counters in any later episode |
| R4 | Stale or late planner result admission | Identity/currency/action-evidence tests cover rejection paths | Safety / correctness | No change; retain fail-closed admission |
| R5 | Stale `C_work` or matrix update after refreeze | Refreeze and deterministic ROS-chain tests cover current snapshot binding | Correctness | No change; retain current snapshot/version checks |
| R6 | Risk/sensitivity affects candidate priority | `test_tag_ch2_query_selection` A3-R/A3-S independently computes expected ordering, verifies risk-weighted ranking flip, and preserves missing-risk degradation | Method validity | PASS for deterministic offline evidence; real-source/runtime claim remains out of scope |
| R7 | Historical collector/episode evidence defects | Historical reports classify these as evidence limitations, not current production proof | Reproducibility | Preserve classification; do not use them as current PASS evidence |
| R8 | Gate/audit tampering or partial parameter response | New count, identity, SHA, status, completeness and timestamp checks fail closed; unit and Fake ROS tests pass | Start safety | Keep gate mandatory before any future START |

No unresolved current P0 implementation defect was confirmed in this offline task. This offline PASS is not a license to start a real episode.
