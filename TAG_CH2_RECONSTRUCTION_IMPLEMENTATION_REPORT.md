# TAG_CH2 reconstruction implementation report

Status: `IN_PROGRESS` — Gate 4 Native policy migration checkpoint; Gates 5–6
remain incomplete.

Completed in this checkpoint:

- actual image MRTSP launch/config/source identity inspection;
- native vs current/P01/P02/P03 parameter matrix;
- module-by-module static behavior comparison;
- architecture alternatives and target decision;
- explicit research-model preservation boundary;
- Explorer unified policy contract, Native MRTSP migration, Escape snapshot
  binding, preemption policy routing and TAG_CH2 asynchronous policy bridge.

Still not implemented or not fully verified:

- Heuristic/Ours policy objects inside Explorer;
- cancel/terminal race matrix for asynchronous policy and active goals;
- native escape/blocked-goal integration tests for TAG;
- currency/fallback state-machine redesign;
- message/launch/deployment changes;
- full three-package Debug build, CTest and no-simulation preflight for a
  reconstructed tree.

Explorer source was changed in commit `9f72ca9` and verified with a Jazzy
Debug build and 10/10 CTest. No Nav2 parameter or historical evidence was
modified. Algorithm production semantics and the existing online node remain
unchanged. The next implementation slice must add the bounded cancellation
and terminal race fixtures before any runtime configuration is considered.
