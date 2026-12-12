# Chapter 2 formal Bookstore readiness update

Status: `FORMAL_BOOKSTORE_EXPERIMENT_STILL_BLOCKED`.

The single Heuristic S0 engineering run 98408 confirms real Gazebo robot pose, pre-Start ordering, one Start, `FRONTIER_EXHAUSTED`, `RETURN_SUCCEEDED`, application Stop and three Twist observer streams. It does not have a trustworthy final Collector archive: G8 Collector bounded termination failed, container exit was 137 and required full map/TF/ROI artifacts are missing. The fixed 192.825 m² ROI cannot receive a qualified coverage number or overlay from this run.

The historical Original 98201, Heuristic 98302 and Ours 98203 pilot readbacks do not certify identical Nav2 runtime controller/smoother/collision/robot constraints. Odometry supports descriptive observed speed, with 98203 stationary time partially measurable, but no trusted pairing of opportunity to dispatch or decomposition of decision/DP/Currency delays. `THREE_BASELINE_MOTION_PARAMETER_PARITY_PARTIAL`; `MOTION_AND_DECISION_TIMING_PARTIAL`.

Before formal Bookstore review: fix Collector G8 closure with targeted tests covering production entry/exit, obtain a separately authorized real complete map/TF/ROI chain, read back active Nav2 and robot motion configuration per algorithm, freeze shared motion thresholds and implement bounded observation-only decision timestamps with measured overhead. Preserve the 98408 failed admission; do not count it among the planned 10 formal repetitions.
