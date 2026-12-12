# Chapter 2 formal readiness update after 79021 diagnosis

## Status

`BOOKSTORE_S0_FORMAL_DESIGN_READY`, with formal execution still gated by an
independent coverage/reference admission. No new ROS run was launched.

## Completed in this task

- Offline map-frame cause analysis, with the archived map and source SHA bound.
- TF temporal report preserving the unverified absolute world-to-map status.
- Source-defined wall/building/proxy residual classification.
- S0-aware static spawn, formal validation, and reference-generation paths.
- S0 V2 reference artifacts: `TAG_CH2_BOOKSTORE_S0_REFERENCE_V2.json/.npz/.png`.
- Offline acceptance tests, including positive and negative registration cases.

## Not claimed

This does not certify the 79021 coverage result, establish RViz camera
parameters for that run, prove strict decision quality, or authorize a new
Bookstore episode. It also does not modify the production Currency gate or the
Chapter 2 algorithm definition.

## Required before formal comparison

An independently reviewed registration/coverage contract must define how final
map timing, fixed geometry, unknown/outside cells, and source identity are
admitted. Then the normal G0-G8 gate may be considered by a future task.
