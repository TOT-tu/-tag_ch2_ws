# Pilot 75001 evidence index

Task: TAG_CH2-E2-LIGHTWEIGHT-PRODUCTION-IMPLEMENTATION-AND-BOOKSTORE-PILOT.

`core_ctest.log`, `adapter_ctest.log`, `node_chain_ctest.log`, `explorer_ctest.log`, `oracle_cases.log`, `frontier_explorer.log`, `cleanup_stop.log`, `process_cleanup_summary.txt`: ORIGINAL_LOG, copied unchanged from the frozen Debug validation workspace or Pilot attempt_01.

`deployment_manifest.json`, `prestart_parameter_readback.json`, `prestart_start_gate_audit.json`, `runtime_stop_trigger.json`, `runtime_environment_fingerprint.json`: original machine-produced artifacts. `runtime_environment_comparison.json`: REPORT_SUMMARY, prepared before the run. `observations.json`: STRUCTURED_TEST_RESULT, derived by the versioned `scripts/e2/analyze_lightweight_pilot.py` after Stop/Cleanup.

Original validation workspace: `/home/robot/TAG_CH2_LIGHTWEIGHT_VALIDATION_jUPUmL`.
Original runtime root: `/home/robot/TAG_CH2_E2_LIGHTWEIGHT_BOOKSTORE_75001_EVIDENCE/attempt_01`.
Source/build identities: Algorithm `eef5fb82be31e2970b41e5d54d00cec9ae3e2388`; Explorer `710f176b0d9be26884a2e92ab73b613b6922eb30`; frozen Jazzy image ID in manifest/report.

All official build/test/run commands and observed limits are in the implementation/Pilot reports. Original full runtime evidence, including Benchmark, lifecycle, all 17 decision traces, navigation status/feedback, map observer and metrics, is available in [Release lightweight-bookstore-75001](https://github.com/TOT-tu/-tag_ch2_ws/releases/tag/lightweight-bookstore-75001).

Archive SHA-256: `097af1231fedbb346d21a782799086b923a67bfc7565a95aabdaee5b66062d80`. Downloaded archive SHA matched; extracted attempt_01 matched original regular files. Unix socket `control_session.sock` is intentionally excluded. Local downloaded copy: `/home/robot/TAG_CH2_LIGHTWEIGHT_REMOTE_READBACK_5i3VAK`.

Legacy diagnostic filenames and continuous CPU/memory time series were not all produced; see `FULL_DIAGNOSTIC_EVIDENCE_COMPLETE=false` in the Pilot report. Method quality/reference optimality remains unverified despite engineering completion.
