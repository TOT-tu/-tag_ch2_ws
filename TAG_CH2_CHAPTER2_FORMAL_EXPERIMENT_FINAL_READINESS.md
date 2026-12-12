# Chapter 2 formal experiment final readiness

Status: `FORMAL_BOOKSTORE_EXPERIMENT_STILL_BLOCKED`.

The current single S0 engineering run proved that G0–G5, Persistent lifecycle, parameter readback, Collector startup and the pre-Start pose safety gate are active. It did not prove the measurement chain because the actual Gazebo pose stream was returned as multiple JSON documents and the reader failed closed. No Explorer Start or navigation Action was sent. The parser fix is now covered offline, but cannot be real-validated in this task because the sole Gazebo start budget was consumed.

The formal 2-scene × 3-algorithm × 10-episode plan therefore remains blocked pending a separately authorized real S0 run that captures a valid pose, full six-snapshot map archive, fixed-ROI registration and overlay. The historical 98201/98203/98302 episodes cannot substitute for that evidence. Ours timing is available only at trace end-to-end scope; formal cost analysis also needs observation-only decision-stage timers.

`GAZEBO_S0_POSE_REAL_NOT_VERIFIED`

`S0_FIXED_ROI_MEASUREMENT_CHAIN_INCOMPLETE`

`OURS_PLANNER_TIMING_AUDIT_COMPLETE` (trace scope only)

`FORMAL_BOOKSTORE_EXPERIMENT_STILL_BLOCKED`
