# Bookstore three-baseline formal configuration contract

This contract is static and does not authorize a real episode.

| property | Original MRTSP | Heuristic DP | Ours |
| --- | --- | --- | --- |
| Algorithm ID | `ORIGINAL_MRTSP` | `HEURISTIC_DP_ONLINE` | `TWO_STAGE_OURS_ONLINE` |
| Explorer mode | `original_mrtsp` | `tag_ch2_refinement` | `tag_ch2_refinement` |
| selection mechanism | `mrtsp_solver=dp` | `heuristic_dp` | `two_stage_ours` |
| S0 | required | required | required |
| TAG_CH2 online node | not started | started | started |
| query budget | `NOT_APPLICABLE` | 0 | 3 |
| Lightweight | `NOT_APPLICABLE` | off | on |
| Endgame | `NOT_APPLICABLE` | off | off |
| candidates / horizon | 12 / 8 | 12 / 8 | 12 / 8 |

All three share the frozen Bookstore world, robot, sensors, SLAM/Nav2 layer,
frontier execution layer, map evaluation, return rule, Capture → E2 → E1
chain, Persistent lifecycle gate, Collector interface, run identity rules, and
S0 pose `(1.23, 6.35, 0.11, -3.10)`. Original is not converted into the
Chapter 2 online DP model; its existing MRTSP mechanism is preserved.

The Original static validator checks its own YAML and `mrtsp_solver=dp`, and
does not require the TAG_CH2 node. Heuristic and Ours retain their existing
parameter contracts.
