# TAG_CH2-CH2-79021 Map Frame and Coverage Simplified Diagnosis

## Scope and status

This is an offline diagnosis of the completed 79021 evidence. No Gazebo, ROS,
Explorer, Nav2, or new Episode was started. The archived run identity is
Algorithm `b522dbb0f48bebe1c75eba7fd97ee79c6085cfac`, Explorer
`11bf6c2a542d05c924d1902e1e72588f9932ece2`, and final map data SHA
`a14d50022817bade3ff0c84b9b3693082007a11564a7bda69c05a9b6a5e2d9bf`.

## Evidence chain

The S0/S1 world poses are from the frozen benchmark start file and the world
SHA is `ff40af6491f64be438fbf6d40298d981ef7a5f5ffb7f4489aeee00d885121498`.
The archived S1 start pose is within 3.4 mm of the Gazebo pose capture. The
78002 offline map-to-map registration measured `25.4054178915` degrees, while
the S1 start yaw pair predicts `25.5700890247` degrees: a difference of
`0.1646711332` degrees. The map-to-map residual P95 was about 0.0404 m.

This identifies a real map-axis rotation between the registered map products,
but it is not a proof of an absolute `world -> map` TF. The 79021 collector
explicitly records `world_to_map=NOT_PUBLISHED_OR_NOT_VERIFIED`.

## RViz contribution

The frozen RViz file uses `Fixed Frame: map`, displays `/map` and
`/map_updates`, and has an Orbit view. A camera/view orientation can change a
screenshot, but cannot by itself explain a rotation measured from stored
OccupancyGrid cell geometry and map-frame metadata. Per-run camera parameters
were not captured, so the independent RViz contribution is
`RVIZ_VIEW_CONTRIBUTION_NOT_SEPARATELY_MEASURED`.

## Conclusion

Conclusion A: `MAP_ROTATION_EXPLAINED`. The dominant evidence is a
map-axis/registration difference, not a demonstrated navigation or algorithm
change. Qualification caveat: the absolute frame relation remains
unverified, so coverage must not be upgraded to a certified world-aligned
metric.
