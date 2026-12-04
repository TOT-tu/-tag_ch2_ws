# TAG_CH2-E2 Pilot episode metric boundary design

## Scope

This closeout adds an observation-only boundary chain. It does not alter
frontier selection, MRTSP, Nav2 dispatch, SLAM, costmap, or the decision
algorithm. Observation is disabled by default and is enabled only by the E1
Pilot entry point.

## Production chain

`FrontierExplorerNode` emits a `std_msgs/msg/String` JSON event on
`/explore/episode_boundary_event`. The event is created at the production
callback that establishes the fact, using the node ROS clock (therefore the
`ROS_SIM_TIME` domain when `use_sim_time=true`). The schema is
`tag_ch2_episode_boundary_event_v1` and contains `episode_id`, monotonic
`event_seq`, event name and integer `sim_time_ns`. Return events additionally
carry the accepted return dispatch ID, the recorded Nav2 goal UUID and terminal
status 4. The core callback is reached only for a confirmed
`return_to_start` result; frontier and suppressed-return results cannot emit a
successful return boundary.

The E2 script exports `E2_EPISODE_ID` before invoking E1. E1 uses that value as
its run ID, passes it to Explorer as `episode_boundary_episode_id`, and passes
the same value to the collector. A readiness gate checks that the collector
process is alive and that a subscriber is present before Explorer Start.

## Collector and metrics

`scripts/e2/collect_episode_metrics.py` owns `EpisodeMetricAccumulator`. It
validates event schema, episode identity, event sequence, positive simulation
time and monotonic odometry timestamps. It accumulates the same odometry
sequence using `odometry_accumulated_distance_m`; it is not a planner-path
length or an assertion of exact ground distance. For each boundary it performs
bounded linear interpolation between the two surrounding odometry samples.
The default limits are a 0.50 s bracket and 0.25 s maximum single-side offset.
Missing brackets, time reversal, invalid poses, or frame changes produce an
explicit rejection and `NOT_MEASURED`, never an unrestricted nearest-neighbour
estimate.

After association, the accumulator calls the existing production
`episode_interval_metrics()` function. Raw events, association records and
the resulting interval metrics are written separately. Missing boundaries and
association failures remain explicit. Real Bookstore provenance is not claimed
by this offline closeout.

## Tests and evidence classes

The Python test uses the production accumulator and production metrics
function for a complete episode and negative cases (wrong episode, duplicate
or zero timestamps, backward odometry and out-of-bound brackets). Explorer's
Jazzy Debug CTest includes a production-core test asserting that the return
success callback is invoked once with the actual dispatch ID. The full Explorer
ROS transport and Bookstore runtime are intentionally `NOT_RUN` in this task.

The observation publisher is transient-local/reliable and uses a bounded depth.
The launch parameters are explicit, default-off parameters. No custom message,
new Action client, or external wall-clock conversion is introduced.
