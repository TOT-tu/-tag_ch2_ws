#!/usr/bin/env bash
set -euo pipefail

# Adapter for the already-built C++ risk tools.  The host toolchain may not
# contain the ROS image's libstdc++; this wrapper keeps the actual tool inside
# the verified Jazzy image and preserves all positional arguments.
: "${TAG_CH2_RISK_TOOL:?TAG_CH2_RISK_TOOL must name the in-container binary}"
case "$TAG_CH2_RISK_TOOL" in
  */tag_ch2_risk_export_worker|*/tag_ch2_risk_reference_audit) ;;
  *) echo "INVALID_RISK_TOOL" >&2; exit 2 ;;
esac
exec docker run --rm --network none -v /home/robot:/home/robot \
  autonomous-exploration-benchmark:jazzy-harmonic \
  "$TAG_CH2_RISK_TOOL" "$@"
