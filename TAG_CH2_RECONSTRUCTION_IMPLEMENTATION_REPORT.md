# TAG_CH2 reconstruction implementation report

Status: `IN_PROGRESS` — Gate 1 static reference and Gate 2 architecture
decision are complete; production reconstruction has not started.

Completed in this checkpoint:

- actual image MRTSP launch/config/source identity inspection;
- native vs current/P01/P02/P03 parameter matrix;
- module-by-module static behavior comparison;
- architecture alternatives and target decision;
- explicit research-model preservation boundary.

Not implemented:

- unified strategy interface;
- preemption routing through the active strategy;
- native escape/blocked-goal integration tests for TAG;
- currency/fallback state-machine redesign;
- message/launch/deployment changes;
- Debug build, CTest and no-simulation preflight for a reconstructed tree.

No production source, Explorer source, Nav2 parameter, or historical evidence
was modified in this checkpoint. The next implementation slice must add the
policy interface and its negative lifecycle fixtures before changing runtime
control flow.
