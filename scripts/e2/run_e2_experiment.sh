#!/usr/bin/env bash
set -euo pipefail
mode=preflight
algorithm_id=""
episode_id=""
output=""
configuration=""
while (($#)); do
  case "$1" in
    --preflight) mode=preflight; shift ;;
    --real-execution-authorized) mode=run; shift ;;
    --algorithm-id) algorithm_id=$2; shift 2 ;;
    --episode-id) episode_id=$2; shift 2 ;;
    --output) output=$2; shift 2 ;;
    --configuration) configuration=$2; shift 2 ;;
    *) echo "unknown argument: $1" >&2; exit 2 ;;
  esac
done
[[ -n "$algorithm_id" && -n "$episode_id" && -n "$output" && -n "$configuration" ]] || { echo E2_ARGUMENTS_MISSING >&2; exit 2; }
python3 - "$mode" "$algorithm_id" "$episode_id" "$output" "$configuration" <<'PY'
import json, pathlib, sys
from scripts.e2.e2_experiment_config import ALGORITHMS, validate_config
mode, algorithm_id, episode_id, output, config_path = sys.argv[1:]
cfg = validate_config(json.loads(pathlib.Path(config_path).read_text()))
if algorithm_id not in ALGORITHMS:
    raise SystemExit('E2_ALGORITHM_ID_INVALID')
root = pathlib.Path(output)
root.mkdir(parents=True, exist_ok=False)
payload = {'schema':'tag_ch2_e2_episode_request_v1','status':'PREFLIGHT_ONLY' if mode == 'preflight' else 'AUTHORIZED_FOR_RUN','algorithm_id':algorithm_id,'episode_id':episode_id,'configuration':cfg['algorithms'][algorithm_id],'real_ros_start_count':0,'real_action_submission_count':0}
(root/'episode_request.json').write_text(json.dumps(payload, indent=2, sort_keys=True)+'\n')
print(json.dumps(payload, sort_keys=True))
PY
