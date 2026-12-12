# Three-baseline S0 pilot metrics

All three rows were independently read from their raw `episode_interval_metrics.json`, boundary events, closure summaries and Explorer logs. This is a descriptive engineering pilot comparison only; it is not the 60-episode formal experiment and does not establish statistical superiority.

| algorithm | total time | total distance | Navigate | status 4/5/6 | Planner | decisions | ROI |
|---|---:|---:|---:|---|---:|---:|---|
| Original 98201 | 106.48 s | 62.0948480852 m | 11 | 1/10/0 | 0 | 0 | NOT_VERIFIED |
| Heuristic 98302 | 105.95 s | 59.7251413581 m | 10 | 1/8/1 | 0 | 16 | NOT_VERIFIED |
| Ours 98203 | 91.54 s | 44.0755407886 m | 10 | 1/9/0 | 27 | 20 | NOT_VERIFIED |

All three have `FRONTIER_EXHAUSTED`, `RETURN_SUCCEEDED`, full-map artifact PASS and six TF-paired snapshots. 98203 is the only row with actual Planner submissions and matrix updates; 98302 has Lightweight ON but zero Planner submissions. The historical 98202 Lightweight-OFF failure is not included as a fourth baseline sample.

The ROI column remains `NOT_VERIFIED` for all three because none has a valid actual Gazebo initial pose artifact. Their maps and diagnostic raw metrics remain usable; the original evidence is immutable.

Required interpretation: `DESCRIPTIVE_PILOT_COMPARISON_ONLY`. No mean, significance, generalization, or Ours-superiority claim is made.
