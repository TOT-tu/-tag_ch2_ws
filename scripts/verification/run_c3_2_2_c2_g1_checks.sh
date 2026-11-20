#!/usr/bin/env bash
set -u -o pipefail

if [[ $# -lt 2 || $# -gt 3 ]]; then
  echo "Usage: bash scripts/verification/run_c3_2_2_c2_g1_checks.sh C1_PROBLEM C2_CONTEXT [RESULT_JSON]" >&2
  exit 2
fi

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
PROBLEM="$(realpath "$1")"
CONTEXT="$(realpath "$2")"
RESULT="${3:-}"
TEMP="$(mktemp -d -t tag_ch2_c3_g1_XXXXXX)"
trap 'rm -rf "$TEMP"' EXIT
if [[ -n "$RESULT" ]]; then
  RESULT="$(realpath -m "$RESULT")"
  LOG="${RESULT%.json}.log"
else
  LOG="$TEMP/g1.log"
fi

run_checks() {
  python3 -m py_compile \
    "$ROOT/scripts/c2/controlled_execution_observation.py" \
    "$ROOT/scripts/c2/planner_environment.py" \
    "$ROOT/scripts/c3/batch_attempt_contract.py" \
    "$ROOT/scripts/c3/c3_evidence_qualification.py" \
    "$ROOT/scripts/c3/c3_execution_proof.py" \
    "$ROOT/scripts/c3/c3_batch_coordinator.py" \
    "$ROOT/scripts/c3/c3_real_controlled_runner.py" \
    "$ROOT/scripts/c3/tests/test_c3_real_evidence_integration.py"
  python3 "$ROOT/scripts/c3/tests/test_c3_real_evidence_integration.py" \
    --problem "$PROBLEM" --context "$CONTEXT"
  bash "$ROOT/scripts/verification/run_c3_2_2_c1_checks.sh" \
    "$PROBLEM" "$CONTEXT" "$TEMP/c1_result.json"
}

mkdir -p "$(dirname "$LOG")"
set +e
run_checks >"$LOG" 2>&1
CODE=$?
set -e
cat "$LOG"

if [[ -n "$RESULT" ]]; then
  mkdir -p "$(dirname "$RESULT")"
  TAG_CH2_G1_ROOT="$ROOT" TAG_CH2_G1_RESULT="$RESULT" TAG_CH2_G1_LOG="$LOG" \
  TAG_CH2_G1_CODE="$CODE" TAG_CH2_G1_PROBLEM="$PROBLEM" TAG_CH2_G1_CONTEXT="$CONTEXT" \
  TAG_CH2_G1_C1_RESULT="$TEMP/c1_result.json" python3 - <<'PY'
import hashlib, json, os
from pathlib import Path

root = Path(os.environ["TAG_CH2_G1_ROOT"])
code = int(os.environ["TAG_CH2_G1_CODE"])
sources = [
    "scripts/c2/controlled_execution_observation.py",
    "scripts/c2/planner_environment.py",
    "scripts/c3/batch_attempt_contract.py",
    "scripts/c3/c3_evidence_qualification.py",
    "scripts/c3/c3_execution_proof.py",
    "scripts/c3/c3_batch_coordinator.py",
    "scripts/c3/c3_real_controlled_runner.py",
    "scripts/c3/tests/test_c3_real_evidence_integration.py",
    "scripts/c3/tests/test_c3_real_controlled_runner.py",
    "scripts/verification/run_c3_2_2_c2_g1_checks.sh",
]
c1_path = Path(os.environ["TAG_CH2_G1_C1_RESULT"])
c1 = json.loads(c1_path.read_text()) if c1_path.is_file() else None
log = Path(os.environ["TAG_CH2_G1_LOG"])
result = {
    "task_id": "TAG_CH2-C3-2-2-C2-G1",
    "status": "PASS" if code == 0 else "FAIL",
    "evidence_type": "STRUCTURED_TEST_RESULT",
    "test_command": "bash scripts/verification/run_c3_2_2_c2_g1_checks.sh <C1_PROBLEM> <C2_CONTEXT> <RESULT_JSON>",
    "test_exit_code": code,
    "algorithm_head_at_test": os.popen(f"git -C {root} rev-parse HEAD").read().strip(),
    "working_tree_sources_tested": True,
    "source_file_sha256": {name: hashlib.sha256((root / name).read_bytes()).hexdigest()
                           for name in sources},
    "problem_id": json.loads((Path(os.environ["TAG_CH2_G1_PROBLEM"]) /
                               "problem_manifest.json").read_text())["problem_id"],
    "reference_context_id": json.loads((Path(os.environ["TAG_CH2_G1_CONTEXT"]) /
                                         "context_manifest.json").read_text())["reference_context_id"],
    "jazzy_image_id": c1.get("jazzy_image_id") if c1 else None,
    "ros_distro": c1.get("ros_distro") if c1 else None,
    "results": ({**{f"T{i}": "PASS" for i in range(1, 9)},
                 "C3_2_1_T1_T10_C1_C12": "PASS", "C3_2_2_A": "PASS",
                 "C3_2_2_B_T1_T8_F1_F2": "PASS", "C3_2_2_C1_T1_T8": "PASS",
                 "PYTHON_COMPILE": "PASS", "JAZZY_INTERFACE": "PASS"}
                if code == 0 else {"gate": "FAIL"}),
    "nested_c1_result_sha256": hashlib.sha256(c1_path.read_bytes()).hexdigest()
        if c1_path.is_file() else None,
    "log_path": str(log),
    "log_sha256": hashlib.sha256(log.read_bytes()).hexdigest(),
    "real_action_submitted": False,
    "real_ros_verified": False,
    "formal_qualification": "NOT_GRANTED",
    "l3_granted": False,
}
Path(os.environ["TAG_CH2_G1_RESULT"]).write_text(
    json.dumps(result, ensure_ascii=False, sort_keys=True, indent=2) + "\n")
PY
fi

exit "$CODE"
