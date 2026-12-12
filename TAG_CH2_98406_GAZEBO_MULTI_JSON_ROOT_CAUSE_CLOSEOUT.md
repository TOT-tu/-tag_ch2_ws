# 98406 Gazebo multi JSON root cause

The original 98406 pose gate called `json.loads(response.stdout)` on output from `gz topic -e -t /world/default/pose/info -n 1 --json-output`. Its saved exception is `JSONDecodeError: Extra data: line 2 column 1 (char 47412)`. G0–G5 passed, `START_REQUEST_STATE=NOT_SENT`, and process/container cleanup completed. The earliest blocking event was the pose gate.

The 98406 episode saved only the exception JSON and gate log; it did **not** save the raw `gz` stdout. The exact message count, Pose_V shape, timestamps, and whether `mogi_bot` occurred in each document are therefore `NOT_VERIFIED` from 98406. A synthetic multi document test alone cannot close that evidentiary gap.

The current reader now decodes all documents, requires stamped Pose_V documents, selects the unique maximum timestamp document, requires one `mogi_bot` in that document, and requires a second capture with a strictly increasing Gazebo stamp before S0 geometry checks. It retains both raw captures and their SHA. Duplicate latest stamps, absent or duplicate entity, bad stamp, stale capture, bad quaternion, or S0 mismatch fail closed. The world topic, scene SHA, episode ID and runtime SHA are bound by the production E1 invocation and written with the result. Real validation is determined separately from this code review.

Original evidence: `/home/robot/TAG_CH2_BOOKSTORE_S0_REAL_MEASUREMENT_VALIDATION_20261212_98406/episode/gazebo_initial_entity_pose.json` and `process_cleanup_summary.txt`.
