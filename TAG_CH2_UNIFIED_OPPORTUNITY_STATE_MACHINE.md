# Unified Navigation Opportunity State Machine

The current implementation retains the existing Explorer lifecycle state owner
and adds a selection-request gate rather than introducing a second goal state
machine:

`IDLE → WAITING_SELECTION → GOAL_SUBMISSION_PENDING → GOAL_EXECUTING`

Terminal callbacks close the current goal before post-goal settling and the next
selection opportunity. Stop clears the active selection request so a late policy
callback cannot recreate a goal. Preemption and Escape use the same policy
callback and unified goal path; TAG_CH2 results still pass the existing endpoint,
currency and cleanup checks before dispatch.

The remaining gap is full cancellation/terminal integration for a policy that is
truly asynchronous while a Nav2 goal is active. It is not represented as
complete by this checkpoint.
