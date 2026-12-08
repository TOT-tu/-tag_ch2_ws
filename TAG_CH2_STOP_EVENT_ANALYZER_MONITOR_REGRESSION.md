# Stop Event / Analyzer / Monitor Regression

## Actual tests

Command:

`python3 -m pytest -q /home/robot/tag_ch2_ws/scripts/e1/test_analyze_e1_runtime.py`

Result: `15 passed`.

Covered current-session structured event acceptance, wrong-session rejection, malformed-source rejection, legacy marker compatibility, ordinary Decision-failure non-inference, and Monitor early termination with reason/provenance fields.

Explorer Debug command used an isolated Jazzy container with read-only mounts for both repositories and temporary build/install/log directories. After sourcing the temporary install:

- Explorer: `11/11` passed.
- `tag_ch2_path_refinement`: `16/16` passed.
- `tag_ch2_ros_adapter`: `22/26` passed.

The four adapter failures are retained as failures: two deterministic chain tests require the missing `required_source_revision` test input, and two historical C4 tests reference absent external fixture paths. They are not attributed to the stop-event patch.

## Evidence scope

These are `SYNTHETIC_TEST` and `REAL_BUILD_OFFLINE_CTEST` results, not `REAL_ROS_VERIFIED`. No real Bookstore or formal episode was started.
