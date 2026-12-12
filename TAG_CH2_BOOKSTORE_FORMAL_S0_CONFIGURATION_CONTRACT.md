# Bookstore formal S0 configuration contract

This is a static, no-Gazebo entry contract. It does not authorize a formal
comparison run.

| mode | start | strategy | Lightweight | Endgame |
| --- | --- | --- | --- | --- |
| Original MRTSP | S0 benchmark default | Original entry | N/A | N/A/off |
| Heuristic DP | S0 benchmark default | `heuristic_dp` | off | off |
| Ours two-stage | S0 benchmark default | `two_stage_ours` | on, as previously frozen | off |

All three must use the same frozen world SHA
`ff40af6491f64be438fbf6d40298d981ef7a5f5ffb7f4489aeee00d885121498`, the same
S0 pose `(1.23, 6.35, 0.11, -3.10)`, the same map/reference definition, and
separate run identities. S1 remains a historical calibration identity and is
not silently mixed into an S0 comparison.

The S0 spawn preparer makes no byte-level launch modification because S0 is
the benchmark default. The formal host validator accepts explicit S0 or S1,
with Endgame off, while preserving the historical S1 default for direct legacy
callers. This task performed only static validation and offline generation.

Admission remains conditional on a future contract that separately approves
the coverage reference; `BOOKSTORE_S0_FORMAL_DESIGN_READY` does not mean that a
formal experiment is currently admitted.
