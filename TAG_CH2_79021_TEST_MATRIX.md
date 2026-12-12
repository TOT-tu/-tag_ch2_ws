# TAG_CH2-CH2-79021 test matrix

| # | required check | status | evidence |
| ---: | --- | --- | --- |
| 1 | S0/S1 orientation difference | PASS | `test_s0_s1_orientation_difference_is_frozen` |
| 2 | historical relative rotation | PASS | `test_historical_relative_rotation_is_recorded` |
| 3 | RViz fixed frame/topic | PASS | `test_rviz_fixed_frame_is_map_and_map_topic_is_present` |
| 4 | six map origins and TF sequence | PASS | archived manifest count 6; TF sequence test |
| 5 | initial versus final transform | PASS | `test_initial_and_final_transform_are_not_claimed_identical` |
| 6 | wall/building residual classification | PASS | source-category CSV and category tests |
| 7 | complex proxy classification | PASS | separate `COMPLEX_MESH_PROXY` CSV row |
| 8 | original 0.637 m re-computation | PASS | production evaluator rerun: P95 0.6374857476848712 m |
| 9 | independent registration positive/negative examples | PASS | `test_registration_positive_and_negative` |
| 10 | rigid-rotation gate correctness | PASS | `test_rotation_gate_rejects_reflection` |
| 11 | S0 formal static configuration | PASS | Heuristic and Ours validators return `PASS_STATIC` |
| 12 | common S0 no-Gazebo preflight | PASS_STATIC | both modes validated without ROS/Gazebo start |
| 13 | Endgame/Lightweight isolation | PASS | Heuristic false, Ours true, both Endgame off |
| 14 | archived data and Run ID unchanged | PASS | artifact manifest identity test |

Command actually run:

```text
python3 -m unittest scripts.e2.test_79021_simplified_diagnosis scripts.e2.test_ch2_formal_preflight scripts.e2.test_endgame_multistart_preflight
```

Result: 34 tests passed. No new ROS, Gazebo, Explorer, Nav2, or formal
Episode was started.
