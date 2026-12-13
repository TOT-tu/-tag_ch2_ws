# Corridor S1 recovery acceptance map

Initial state: IN_PROGRESS. Baseline Algorithm f2d39b053edf99131e98154d30e6ff3ac3be7b5f;
Explorer 11bf6c2a542d05c924d1902e1e72588f9932ece2. Initial worktrees clean.

| Requirement | Production location | Test input and required behavior | Initial status |
|---|---|---|---|
| F1 V2 config/return gate | capture_chain validator → C1 runner live parameter gate | true accepted; false/missing/type rejected before Start; S0 unchanged | NOT_IMPLEMENTED |
| F2 terminality | C1 runner → experiment1 finalize | current episode/UUID/succeeded/time/Stop/action/cleanup required; nine contract cases | NOT_IMPLEMENTED |
| F3 stages | s1_staged_capture → finalize | N=0/1/3/6/10/13, zero/one candidates, duplicate, loader failure, shortages | NOT_IMPLEMENTED |
| F4 immutable historical audit | strict C1 reader + original events/maps/config | ten bundles hashed before/after; separate V2 outputs | NOT_RUN |
| D C2/C3 compatibility | existing context/request constructors | frozen maps/endpoints/M²/planner/input identities; no Action | NOT_RUN |
| E library V2/connectivity | real world geometry parser + grid BFS | preserve V1; evidence-layered runtime statuses | NOT_IMPLEMENTED |
| F5 production chain | experiment1 execute → C1 command/gates → finalize | actual production entry and failure/cleanup paths | NOT_RUN |
| G unique real pilot | versioned runner | <=1 Gazebo/Start, <=30 goals, <=900s, full return chain | NOT_RUN |
| H delivery | tag-ch2-delivery | complete artifacts, actual evidence, explicit Git paths, remote SHA | NOT_RUN |

No changes authorized to Ours, Nav2, SLAM, world or footprint. Historical V1 is read-only.

Final observations are in TAG_CH2_TASK_TEST_MATRIX.json, generated from the
executed tests and the real Run 94001. The table above preserves the initial plan.
Real run: one environment, one Start, six terminal navigation goals, return success,
Stop/Cleanup PASS. Test suite: 22/22 PASS. History: 10 strictly reloaded C1, unchanged.
Final state: COMPLETE_PENDING_GPT_REVIEW; no further real run authorized by this delivery.
