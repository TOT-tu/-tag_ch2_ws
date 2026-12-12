# 79021 TF temporal consistency

The source is the archived `numeric_tf_samples.json` and final map metadata.
All six map/TF pairs were collector-level `PASS`, but the collector does not
publish or verify `world_to_map`.

| observation | result |
| --- | --- |
| exploration-start event to map stamp | 0.15 s |
| maximum absolute TF stamp minus map stamp | 0.45 s |
| map->odom at start | approximately zero translation and yaw |
| map->odom later | changes in translation and yaw; final translation about (0.1566, 0.0107) m |
| temporal qualification | `START_TRANSFORM_TEMPORAL_CONSISTENCY_UNVERIFIED` |

The start pair is close enough for an archival diagnostic association, but not
enough to establish that the start transform remains the final-map transform.
The map origin also changes substantially between the first and final map
snapshots before stabilizing near cleanup. This is compatible with SLAM map
optimization; it is not, by itself, evidence of a wrong robot pose.

The machine-readable per-snapshot values are in
`TAG_CH2_79021_TF_TEMPORAL_CONSISTENCY.json`. No historical `world->map` TF was
invented from the start pose.
