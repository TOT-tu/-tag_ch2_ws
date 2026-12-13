# Bookstore verified baseline restore and S1 capture

Status: **INCOMPLETE / PARTIAL_BASELINE_RESTORE**. Current S1 failed stable Readiness; no Explorer Start or formal C1 capture occurred.

Historical original launch SHA `8813cea5…829fdb` was verified in the fixed Jazzy image. Run96007 S0 used the unmodified original launcher and passed 10.115 s stable readiness with 713 valid LaserScan ranges. Run96009 historical E2 S1 passed 10.115 s with 687 valid ranges. Run96008 current S1 (5.2, 5.6, 0.11, -pi/2) started with the verified original launch contents and a four-field temporary spawn override; after one 319-range frame the scan became 720/720 nonfinite, so G4 failed. Static center clearance is 2.750 m, which does not establish sensor visibility.

96008's old prestart finally path erroneously overwrote the failure with a PASS summary/exit. The raw readiness diagnosis is authoritative and shows failure. The source has been corrected to retain the error; the corrected failure path has not been re-executed in real ROS. 96005 failed because the first temporary launcher omitted `models/` and was cleaned; 96006 had a 1-second stability check and is not accepted. 96003/96004 stopped before Gazebo.

All seven run identities are retained. Gazebo starts: 5; Explorer Starts: 0; formal episodes: 0; C1 Problems: 0; C2/C3 queries: 0. S1 full exploration, staged selection and cross-scene admission are NOT_RUN/NOT_READY. Corridor data remain 10 Problems/242 planned relations.

Offline focused tests: 18/18 PASS. The broader V1 S1 test currently fails its historical launcher SHA preflight after the prior task changed that launch script; this task did not rewrite the historical V1 configuration. The corrected negative readiness exit path has no new real ROS regression run.

RUNTIME_DEPENDENCY_GIT_COVERAGE: PASS after explicit staging of all listed source and report files. CORE_READINESS_EVIDENCE_COMPLETE: PASS for S0 and historical S1, FAIL for current S1. FULL_DIAGNOSTIC_EVIDENCE_COMPLETE: PARTIAL; raw scan statistics and launcher log are available. Large raw logs stay under `/home/robot/TAG_CH2_BOOKSTORE_VERIFIED_BASELINE_RESTORE_20261214_*`.
