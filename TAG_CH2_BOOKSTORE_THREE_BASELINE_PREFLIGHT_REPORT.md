# Three-baseline Bookstore offline Preflight

Status: `THREE_BASELINE_OFFLINE_PREFLIGHT_PASS`

The common E2 production entry and the formal Bookstore wrapper's explicit
`--offline-preflight` branch were each exercised once for every algorithm. A
controlled E1 substitute was used only to prevent ROS startup while exercising
E2 argument construction and forwarding. The result is not real ROS
verification.

| mode | result | real ROS starts | TAG_CH2 skip |
| --- | --- | ---: | --- |
| Original MRTSP | PASS | 0 | `--skip-tag-ch2` present |
| Heuristic DP | PASS | 0 | absent |
| Ours | PASS | 0 | absent |

All used `--start S0`, Endgame off/N/A, and Persistent lifecycle mode. Static
validation also checked the current Algorithm and Explorer SHAs, frozen world
and configuration hashes, actual YAML semantics, and expected parameter-node
sets. The machine-readable result is
`TAG_CH2_BOOKSTORE_THREE_BASELINE_PREFLIGHT_RESULT.json`.

The actual Collector was not started because this was a no-Gazebo preflight.
The formal production interface remains the common Capture → E2 → E1 chain;
historical real runs already use its common Collector. Current-task proof of a
live Collector is `NOT_VERIFIED`.

`FORMAL_EPISODE_AUTHORIZED=false`.
