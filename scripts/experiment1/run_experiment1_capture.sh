#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CONFIG="${ROOT}/scripts/experiment1/config/experiment1_capture_v1.json"
SCENE=""
OUTPUT=""
OFFLINE=0
REAL=0

while (($#)); do
  case "$1" in
    --config) CONFIG="$2"; shift 2 ;;
    --scene) SCENE="$2"; shift 2 ;;
    --output) OUTPUT="$2"; shift 2 ;;
    --offline-preflight) OFFLINE=1; shift ;;
    --real-execution-authorized) REAL=1; shift ;;
    *) echo "UNKNOWN_ARGUMENT:$1" >&2; exit 2 ;;
  esac
done

if ((REAL)); then
  echo "REAL_EXECUTION_NOT_ENABLED_IN_THIS_TASK" >&2
  exit 3
fi
if ((OFFLINE == 0)) || [[ -z "${SCENE}" ]]; then
  echo "OFFLINE_PREFLIGHT_REQUIRES_SCENE" >&2
  exit 2
fi

CMD=(python3 "${ROOT}/scripts/experiment1/experiment1_capture_chain.py"
  --config "${CONFIG}" --scene "${SCENE}" --offline-preflight)
if [[ -n "${OUTPUT}" ]]; then CMD+=(--output "${OUTPUT}"); fi
exec "${CMD[@]}"
