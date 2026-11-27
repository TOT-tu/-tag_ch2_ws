#!/usr/bin/env bash
set -euo pipefail

# Adapter for the already-built C++ risk tools.  The host toolchain may not
# contain the ROS image's libstdc++; this wrapper keeps the actual tool inside
# the verified Jazzy image and preserves all positional arguments.
: "${TAG_CH2_RISK_TOOL:?TAG_CH2_RISK_TOOL must name the in-container binary}"
: "${TAG_CH2_RISK_OUTPUT_DIR:?TAG_CH2_RISK_OUTPUT_DIR must name a writable host output directory}"
case "$TAG_CH2_RISK_TOOL" in
  */tag_ch2_risk_export_worker|*/tag_ch2_risk_reference_audit) ;;
  *) echo "INVALID_RISK_TOOL" >&2; exit 2 ;;
esac
output_dir=$(realpath -e "$TAG_CH2_RISK_OUTPUT_DIR")
[[ -d "$output_dir" ]] || { echo RISK_OUTPUT_DIR_MISSING >&2; exit 2; }
exec docker run --rm --network none --read-only --tmpfs /tmp:rw,noexec,nosuid,size=64m \
  -v /home/robot:/home/robot:ro -v "$output_dir":"$output_dir":rw \
  autonomous-exploration-benchmark:jazzy-harmonic \
  "$TAG_CH2_RISK_TOOL" "$@"
