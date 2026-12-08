# Raw Costmap Paired Snapshot Feasibility (Design Only)

Decision: `OPTION_B_MINIMAL_PAIRED_SNAPSHOT_DESIGN_REQUIRED`; no production
collector is implemented in this P0.

## Existing capability

`MapSnapshotStore` holds immutable shared pointers to validated occupancy and
raw-cost records. Each record includes the validated grid contents, geometry,
frame, receive/content version, epoch, simulation time, and steady receive
time. `MapSnapshot` pairs occupancy and cost records under one snapshot ID and
epoch. Therefore both the frozen and invalidating/current Raw Costmap contents
can be obtained safely as read-only objects while the store retains them.

## What metadata cannot prove

Current metadata diagnostics can prove content-version change, geometry
compatibility, epoch, and identity. They cannot locate changed cells, show
spatial distribution or corridor overlap, quantify post-refresh spatial
recovery, or explain candidate-edge cost changes. Metadata-only must not be
described as complete spatial evidence.

## Minimal next-stage design

At the existing Currency observation stage, retain references to the frozen and
current `CostRecord` only while the same `freeze_id`, `decision_id`, map epoch,
content version, and geometry are verified. An asynchronous bounded worker may
compute a content digest and a spatial delta summary from the immutable grids;
the decision thread must not perform unbounded file I/O. A pair is invalid for
spatial comparison if either record, identity, geometry, epoch, or complete
cell range is missing. Missing, truncated, and complete states must be
distinct.

The worker must budget memory for one frozen/current pair, record cell count,
copy/serialization duration, and queue delay. A queue overflow drops the
observation with an explicit reason; it must never feed a partial map into
Currency or DP. Any external file/ROS recording must carry the same
freeze/decision identity and source revision, rather than relying on wall-clock
proximity.

## Capacity status

The existing 256 KiB per-record and 2 MiB per-episode values are declared
constants. Current code enforces a 32-record diagnostic ring but does not
measure serialized byte length, reject an oversized record, or maintain an
episode byte counter. Status: `BYTE_LIMIT_NOT_RUNTIME_ENFORCED`. A future
payload implementation must add those checks before claiming the byte budget.
