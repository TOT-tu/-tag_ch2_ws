# TAG_CH2 simple Bookstore map coverage contract V1

The formal map-quality metric is computed from complete Collector
OccupancyGrid bytes, not screenshots or final-map bounding boxes.

## Metrics

`raw_map_known_area_m2` is `(Free + Occupied) * resolution²` over the complete
OccupancyGrid canvas. `raw_map_unknown_area_m2` is the remaining `-1` canvas
area and must not be described as indoor unexplored area.

The fixed indoor metric uses the static Bookstore outer-wall polygon in
`TAG_CH2_BOOKSTORE_SIMPLE_INDOOR_ROI_V1.json`. It includes internal furniture
regions in the denominator because it measures known map state inside the
indoor envelope, not robot-center traversability. The polygon is identical for
Original, Heuristic, and Ours and is independent of their output maps.

For every ROI sample, exactly one state is recorded: Known Free (`0..49`),
Known Occupied (`>=50`), Unknown (`-1`), or Outside Map. Outside Map is never
treated as known. The existing 50 threshold is retained and documented.

`exploration_end` is the preferred exploration-stage snapshot. Return and
cleanup snapshots remain auxiliary. If no exploration-end snapshot exists, the
last valid snapshot may be reported with an explicit incomplete-episode reason.

## Qualification

`MAP_METRIC_COMPUTED` means the raw map and fixed ROI were computed. It does
not mean world-truth coverage was certified. Transform timing, map origin,
raw SHA, and snapshot identity remain explicit. For historical 79021, the
simple metric is reported but formal coverage remains
`INDOOR_COVERAGE_NOT_VERIFIED` because it is an S1 calibration artifact with a
historically unverified start-transform temporal relation.
