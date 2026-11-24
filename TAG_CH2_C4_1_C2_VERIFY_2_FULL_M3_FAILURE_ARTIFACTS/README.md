# FULL-M3 failure evidence package

Task: `TAG_CH2-C4-1-C2-VERIFY-2-FULL-M3`

This package contains small original JSON copies and derived statistics for the failed `0->3`, `relation_index=2`, `query_id=3` attempt. Original attempt audits were copied read-only from the previously extracted files; their SHA-256 values are recorded in the manifests. Batch diagnostics, run result, and cleanup audit are copied from the original run directory.

`graph_failure_statistics.json` and `previous_graph_summary.json` are `DERIVED_STATISTICS`, not original runtime files. `qualification_extraction_status.json` records that the original `pre_query_qualification.json` files could not be read in this non-privileged read-only session because the attempt directories are root-owned mode 0700. The expected paths and hashes are preserved; no qualification data is fabricated.

Original run directory: `/home/robot/TAG_CH2_C4_1_C2_VERIFY_2_FULL_M3_20261124`

No source, historical evidence, or runtime directory was modified. No container, ROS, Nav2, Explorer, build, or Action was started.
