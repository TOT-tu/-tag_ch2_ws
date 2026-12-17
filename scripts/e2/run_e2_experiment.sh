#!/usr/bin/env bash
set -euo pipefail
mode=preflight
mode_flags=()
algorithm_id=""
episode_id=""
output=""
configuration=""
scene="bookstore"
start_name="S0"
scene_sha="NOT_VERIFIED"
source_revision=""
deployment_manifest=""
duration_s=600
wall_time_safety_limit=1800
lifecycle_gate_mode=persistent
enable_lifecycle_probe=false
enable_nav_stall_observer=false
nav_stall_observer_config=""
enable_raw_costmap_pair_observability=false
lightweight_raw_cost_currency_enabled=false
engineering_pilot=false
ours_endgame_policy_mode=off
candidate_gain_exponent=0.0
diagnostic_only=false
calibration_only=false
diagnostic_params_file=""
diagnostic_max_navigate_submissions=""
while (($#)); do
  case "$1" in
    --preflight) mode_flags+=(preflight); shift ;;
    --real-execution-authorized) mode_flags+=(run); shift ;;
    --algorithm-id) algorithm_id=$2; shift 2 ;;
    --episode-id) episode_id=$2; shift 2 ;;
    --output) output=$2; shift 2 ;;
    --configuration) configuration=$2; shift 2 ;;
    --scene) scene=$2; shift 2 ;;
    --start-name) start_name=$2; shift 2 ;;
    --scene-sha) scene_sha=$2; shift 2 ;;
    --readiness-only) mode_flags+=(readiness); shift ;;
    --source-revision) source_revision=$2; shift 2 ;;
    --deployment-manifest) deployment_manifest=$2; shift 2 ;;
    --duration-s) duration_s=$2; shift 2 ;;
    --wall-time-safety-limit-s) wall_time_safety_limit=$2; shift 2 ;;
    --lifecycle-gate-mode) lifecycle_gate_mode=$2; shift 2 ;;
    --enable-lifecycle-probe) enable_lifecycle_probe=true; shift ;;
    --enable-nav-stall-observer) enable_nav_stall_observer=true; shift ;;
    --nav-stall-observer-config) nav_stall_observer_config=$2; shift 2 ;;
    --enable-raw-costmap-pair-observability) enable_raw_costmap_pair_observability=true; shift ;;
    --ours-endgame-policy-mode) ours_endgame_policy_mode=$2; shift 2 ;;
    --candidate-gain-exponent) candidate_gain_exponent=$2; shift 2 ;;
    --enable-lightweight-raw-cost-currency) lightweight_raw_cost_currency_enabled=true; shift ;;
    --engineering-pilot) engineering_pilot=true; shift ;;
    --diagnostic-only) diagnostic_only=true; shift ;;
    --calibration-only) calibration_only=true; shift ;;
    --diagnostic-params-file) diagnostic_params_file=$2; shift 2 ;;
    --diagnostic-max-navigate-submissions) diagnostic_max_navigate_submissions=$2; shift 2 ;;
    *) echo "unknown argument: $1" >&2; exit 2 ;;
  esac
done
[[ "$ours_endgame_policy_mode" == off || "$ours_endgame_policy_mode" == shadow || "$ours_endgame_policy_mode" == active ]] || { echo ENDGAME_MODE_INVALID >&2; exit 2; }
if [[ "$ours_endgame_policy_mode" != off && "$algorithm_id" != TWO_STAGE_OURS_ONLINE ]]; then
  echo OURS_ENDGAME_OURS_ONLY >&2; exit 2
fi
python3 - "$candidate_gain_exponent" "$algorithm_id" <<'PYCGE' || exit 2
import math, sys
raw, algo = sys.argv[1], sys.argv[2]
try:
    v = float(raw)
except ValueError:
    print("E2_CANDIDATE_GAIN_EXPONENT_INVALID", file=sys.stderr); raise SystemExit(2)
if not math.isfinite(v) or v < 0.0 or v > 2.0:
    print("E2_CANDIDATE_GAIN_EXPONENT_INVALID", file=sys.stderr); raise SystemExit(2)
if abs(v) > 1e-12 and algo != "FULL_PLANCOST_DA_DIRECTION_V1":
    print("E2_CANDIDATE_GAIN_EXPONENT_FULL_PLANCOST_ONLY", file=sys.stderr); raise SystemExit(2)
PYCGE
if [[ "$lightweight_raw_cost_currency_enabled" == true &&
      "$algorithm_id" != HEURISTIC_DP_ONLINE &&
      "$algorithm_id" != TWO_STAGE_OURS_ONLINE ]]; then
  echo LIGHTWEIGHT_REQUIRES_HEURISTIC_OR_TWO_STAGE_OURS >&2
  exit 2
fi
if [[ "$calibration_only" == true && ( "$algorithm_id" != TWO_STAGE_OURS_ONLINE || "$ours_endgame_policy_mode" != off || "$lightweight_raw_cost_currency_enabled" != true ) ]]; then
  echo E2_CALIBRATION_CONFIGURATION_INVALID >&2; exit 2
fi
if [[ "$engineering_pilot" == true && ( "$diagnostic_only" == true || "$calibration_only" == true ) ]]; then
  echo E2_ENGINEERING_PILOT_CANNOT_USE_DIAGNOSTIC_OR_CALIBRATION_MODE >&2
  exit 2
fi
if (( ${#mode_flags[@]} > 1 )); then
  echo E2_EXECUTION_MODE_CONFLICT >&2
  exit 2
fi
if (( ${#mode_flags[@]} == 1 )); then
  mode=${mode_flags[0]}
fi
if [[ "$calibration_only" == true && "$mode" != run && "$mode" != preflight ]]; then
  echo E2_CALIBRATION_MODE_INVALID >&2; exit 2
fi
[[ "$lifecycle_gate_mode" == cli || "$lifecycle_gate_mode" == persistent ]] || { echo E2_LIFECYCLE_GATE_MODE_INVALID >&2; exit 2; }
if [[ "$lifecycle_gate_mode" == cli ]]; then
  echo "CLI_LIFECYCLE_GATE_FORBIDDEN_IN_PRODUCTION: Use --lifecycle-gate-mode persistent" >&2
  exit 2
fi
[[ -n "$algorithm_id" && -n "$episode_id" && -n "$output" && -n "$configuration" ]] || { echo E2_ARGUMENTS_MISSING >&2; exit 2; }
if [[ "$diagnostic_only" == true ]]; then
  [[ "$algorithm_id" == ORIGINAL_MRTSP || "$algorithm_id" == TWO_STAGE_OURS_ONLINE ]] || { echo E2_DIAGNOSTIC_ALGORITHM_INVALID >&2; exit 2; }
  if [[ "$algorithm_id" == ORIGINAL_MRTSP ]]; then
    [[ -n "$diagnostic_params_file" ]] || { echo E2_DIAGNOSTIC_PARAMS_MISSING >&2; exit 2; }
  elif [[ -n "$diagnostic_params_file" ]]; then
    echo E2_DIAGNOSTIC_PARAMS_NOT_ALLOWED_FOR_OURS >&2
    exit 2
  fi
fi
if [[ -n "$diagnostic_max_navigate_submissions" ]]; then
  [[ "$diagnostic_only" == true ]] || { echo E2_DIAGNOSTIC_NAVIGATION_OVERRIDE_REQUIRES_DIAGNOSTIC_ONLY >&2; exit 2; }
  [[ "$diagnostic_max_navigate_submissions" =~ ^[0-9]+$ ]] || { echo E2_DIAGNOSTIC_NAVIGATION_OVERRIDE_INVALID_INTEGER >&2; exit 2; }
  (( diagnostic_max_navigate_submissions <= 100 )) || { echo E2_DIAGNOSTIC_NAVIGATION_OVERRIDE_EXCEEDS_LIMIT >&2; exit 2; }
fi
[[ "$scene" == bookstore || "$scene" == corridor ]] || { echo E2_SCENE_INVALID >&2; exit 2; }
[[ "$start_name" == S0 || "$start_name" == S1 ]] || { echo E2_START_NAME_INVALID >&2; exit 2; }
if [[ "$diagnostic_only" == true ]]; then
  if [[ -n "$diagnostic_params_file" ]]; then
    params_file="$diagnostic_params_file"
  elif [[ "$algorithm_id" == "TWO_STAGE_OURS_ONLINE" ]]; then
    params_file="$(dirname "$0")/config/tag_ch2_online_explorer_ours.yaml"
  elif [[ "$algorithm_id" == "FULL_PLANCOST_DP_V1" ]]; then
    params_file="$(dirname "$0")/config/tag_ch2_online_explorer_full_plancost_dp.yaml"
  elif [[ "$algorithm_id" == "FULL_PLANCOST_DA_V1" ]]; then
    params_file="$(dirname "$0")/config/tag_ch2_online_explorer_full_plancost_da.yaml"
  elif [[ "$algorithm_id" == "FULL_PLANCOST_DIRECTION_V1" ]]; then
    params_file="$(dirname "$0")/config/tag_ch2_online_explorer_full_plancost_direction.yaml"
  elif [[ "$algorithm_id" == "FULL_PLANCOST_DA_DIRECTION_V1" ]]; then
    params_file="$(dirname "$0")/config/tag_ch2_online_explorer_full_plancost_da_direction.yaml"
  fi
elif [[ "$algorithm_id" == "ORIGINAL_MRTSP" ]]; then
  params_file="$(dirname "$0")/config/original_mrtsp_explorer.yaml"
elif [[ "$algorithm_id" == "HEURISTIC_DP_ONLINE" ]]; then
  params_file="$(dirname "$0")/config/tag_ch2_online_explorer_heuristic.yaml"
elif [[ "$algorithm_id" == "TWO_STAGE_OURS_ONLINE" ]]; then
  params_file="$(dirname "$0")/config/tag_ch2_online_explorer_ours.yaml"
elif [[ "$algorithm_id" == "FULL_PLANCOST_DP_V1" ]]; then
  params_file="$(dirname "$0")/config/tag_ch2_online_explorer_full_plancost_dp.yaml"
elif [[ "$algorithm_id" == "FULL_PLANCOST_DA_V1" ]]; then
  params_file="$(dirname "$0")/config/tag_ch2_online_explorer_full_plancost_da.yaml"
elif [[ "$algorithm_id" == "FULL_PLANCOST_DIRECTION_V1" ]]; then
  params_file="$(dirname "$0")/config/tag_ch2_online_explorer_full_plancost_direction.yaml"
elif [[ "$algorithm_id" == "FULL_PLANCOST_DA_DIRECTION_V1" ]]; then
  params_file="$(dirname "$0")/config/tag_ch2_online_explorer_full_plancost_da_direction.yaml"
else
  echo E2_ALGORITHM_ID_INVALID >&2
  exit 2
fi
if [[ "$ours_endgame_policy_mode" != off ]]; then
  params_file="$(dirname "$0")/config/tag_ch2_online_explorer_ours_endgame.yaml"
fi
if [[ "$mode" == "preflight" ]]; then
  effective_max_navigate_submissions="NOT_APPLICABLE"
elif [[ "$diagnostic_only" == true ]]; then
  effective_max_navigate_submissions="${diagnostic_max_navigate_submissions:-8}"
else
  effective_max_navigate_submissions="100"
fi
python3 - "$mode" "$algorithm_id" "$episode_id" "$output" "$configuration" "$scene" "$start_name" "$scene_sha" "$enable_nav_stall_observer" "$nav_stall_observer_config" "$diagnostic_only" "$effective_max_navigate_submissions" "$calibration_only" "$engineering_pilot" "$candidate_gain_exponent" <<'PY'
import json, pathlib, sys
from scripts.e2.e2_experiment_config import ALGORITHMS, validate_config
mode, algorithm_id, episode_id, output, config_path, scene, start_name, scene_sha, observer_enabled, observer_config_path, diagnostic_only, effective_max_navigate_submissions, calibration_only, engineering_pilot, candidate_gain_exponent = sys.argv[1:]
cfg = validate_config(json.loads(pathlib.Path(config_path).read_text()))
if algorithm_id not in ALGORITHMS:
    raise SystemExit('E2_ALGORITHM_ID_INVALID')
algo_cfg = dict(cfg['algorithms'][algorithm_id])
if algorithm_id in ('FULL_PLANCOST_DP_V1', 'FULL_PLANCOST_DA_V1', 'FULL_PLANCOST_DIRECTION_V1', 'FULL_PLANCOST_DA_DIRECTION_V1'):
    algo_cfg['candidate_gain_exponent'] = float(candidate_gain_exponent)
root = pathlib.Path(output)
root.mkdir(parents=True, exist_ok=False)
if observer_enabled == 'true' and observer_config_path:
    import hashlib
    from scripts.e2.nav_stall_observer import validate_config as validate_observer_config
    observer_path=pathlib.Path(observer_config_path)
    try:
        observer_data=json.loads(observer_path.read_text()); validate_observer_config(observer_data)
    except Exception as exc:
        raise SystemExit('E2_NAV_STALL_OBSERVER_CONFIG_INVALID: ' + str(exc))
    raw=observer_path.read_bytes()
    (root/'nav_stall_observer_config_identity.json').write_text(json.dumps({'path':str(observer_path),'sha256':hashlib.sha256(raw).hexdigest(),'schema':observer_data.get('schema')},indent=2,sort_keys=True)+'\n')
payload = {'schema':'tag_ch2_e2_episode_request_v1','status':('PREFLIGHT_ONLY' if mode == 'preflight' else 'READINESS_ONLY' if mode == 'readiness' else 'AUTHORIZED_FOR_RUN'),'algorithm_id':algorithm_id,'episode_id':episode_id,'scene_id':scene,'start_name':start_name,'scene_sha256':scene_sha,'configuration':algo_cfg,'real_ros_start_count':0,'real_action_submission_count':0,'max_navigate_submissions':('NOT_APPLICABLE' if effective_max_navigate_submissions == 'NOT_APPLICABLE' else int(effective_max_navigate_submissions)),'diagnostic_navigation_override':(int(effective_max_navigate_submissions) if diagnostic_only == 'true' and effective_max_navigate_submissions not in ('8', 'NOT_APPLICABLE') else None),'nav_stall_observer_enabled':observer_enabled == 'true','engineering_pilot':engineering_pilot == 'true','execution_class':'ENGINEERING_PILOT_ONLY' if engineering_pilot == 'true' else 'CALIBRATION_ONLY' if calibration_only == 'true' else 'DIAGNOSTIC_ONLY' if diagnostic_only == 'true' else 'NORMAL','formal_episode_admission':'NOT_ADMITTED' if calibration_only == 'true' or diagnostic_only == 'true' else 'UNDECIDED'}
(root/'episode_request.json').write_text(json.dumps(payload, indent=2, sort_keys=True)+'\n')
print(json.dumps(payload, sort_keys=True))
PY
if [[ "$mode" == "preflight" || "$mode" == "run" || "$mode" == "readiness" ]]; then
  [[ -n "$source_revision" && -n "$deployment_manifest" ]] || { echo E2_DEPLOYMENT_ARGUMENTS_MISSING >&2; exit 2; }
  runner="$(dirname "$0")/../e1/run_e1_online.sh"
  if [[ -n "${E2_RUNNER_OVERRIDE:-}" ]]; then
    [[ "${E2_CONTROLLED_TEST:-0}" == 1 && -x "$E2_RUNNER_OVERRIDE" ]] || { echo E2_RUNNER_OVERRIDE_NOT_ALLOWED >&2; exit 2; }
    runner="$E2_RUNNER_OVERRIDE"
  fi
  algorithm_mode=$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["algorithms"][sys.argv[2]]["mode"])' "$configuration" "$algorithm_id")
  query_budget=$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["algorithms"][sys.argv[2]]["query_budget"])' "$configuration" "$algorithm_id")
  max_candidates=$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["algorithms"][sys.argv[2]]["max_candidates"])' "$configuration" "$algorithm_id")
  planning_horizon=$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["algorithms"][sys.argv[2]]["planning_horizon"])' "$configuration" "$algorithm_id")
  dp_budget=""
  phase1_alpha=""
  if [[ "$mode" == "preflight" ]]; then
    args=(--preflight --source-revision "$source_revision" --output "$output" --deployment-manifest "$deployment_manifest" --scene "$scene" --start-name "$start_name" --scene-sha "$scene_sha" --lifecycle-gate-mode "$lifecycle_gate_mode" --algorithm-id "$algorithm_id")
  else
    max_navigate_submissions=100
    [[ "$diagnostic_only" == true ]] && max_navigate_submissions=8
    [[ "$diagnostic_only" == true && -n "$diagnostic_max_navigate_submissions" ]] && max_navigate_submissions="$diagnostic_max_navigate_submissions"
    args=(--source-revision "$source_revision" --output "$output" --deployment-manifest "$deployment_manifest" --duration-s "$duration_s" --scene "$scene" --start-name "$start_name" --scene-sha "$scene_sha" --mode EXPERIMENT_MODE --max-decisions 150 --max-planner-submissions 450 --max-navigate-submissions "$max_navigate_submissions" --lifecycle-gate-mode "$lifecycle_gate_mode")
  fi
  args+=(--ours-endgame-policy-mode "$ours_endgame_policy_mode")
  if [[ "$algorithm_id" == "FULL_PLANCOST_DP_V1" || "$algorithm_id" == "FULL_PLANCOST_DA_V1" || "$algorithm_id" == "FULL_PLANCOST_DIRECTION_V1" || "$algorithm_id" == "FULL_PLANCOST_DA_DIRECTION_V1" ]]; then
    args+=(--candidate-gain-exponent "$candidate_gain_exponent")
  fi
  [[ "$calibration_only" == true ]] && args+=(--calibration-only)
  [[ "$ours_endgame_policy_mode" != off ]] && args+=(--params-file "$params_file")
  [[ "$enable_lifecycle_probe" == true ]] && args+=(--enable-lifecycle-probe)
  [[ "$enable_nav_stall_observer" == true ]] && args+=(--enable-nav-stall-observer)
  [[ -n "$nav_stall_observer_config" ]] && args+=(--nav-stall-observer-config "$nav_stall_observer_config")
  [[ "$enable_raw_costmap_pair_observability" == true ]] && args+=(--enable-raw-costmap-pair-observability)
  [[ "$lightweight_raw_cost_currency_enabled" == true ]] && args+=(--enable-lightweight-raw-cost-currency)
  [[ "$engineering_pilot" == true ]] && args+=(--engineering-pilot --require-full-map-tf-collector)
  [[ "$algorithm_id" == "ORIGINAL_MRTSP" ]] && args+=(--skip-tag-ch2)
  if [[ "$mode" != "preflight" ]]; then
    [[ "$mode" == "run" ]] && args+=(--real-execution-authorized) || args+=(--readiness-only)
    args+=(--params-file "$params_file" --algorithm-id "$algorithm_id")
    if [[ "$algorithm_id" != "ORIGINAL_MRTSP" ]]; then
      dp_budget=$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["algorithms"][sys.argv[2]]["dp_budget"])' "$configuration" "$algorithm_id")
      phase1_alpha=$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["algorithms"][sys.argv[2]]["phase1_alpha"])' "$configuration" "$algorithm_id")
      args+=(--query-budget "$query_budget" --planning-horizon "$planning_horizon" --max-candidates "$max_candidates" --episode-query-budget 450 --dp-budget "$dp_budget" --phase1-alpha "$phase1_alpha")
    fi
  fi
  if [[ "$mode" == "preflight" ]]; then
    set +e
    E2_EPISODE_ID="$episode_id" timeout "$wall_time_safety_limit" "$runner" "${args[@]}"
    runner_exit_code=$?
    set -e
    python3 - "$output/runner_invocation_status.json" "$runner_exit_code" "$wall_time_safety_limit" <<'PY'
import json, pathlib, sys, time
path = pathlib.Path(sys.argv[1]); code = int(sys.argv[2])
path.write_text(json.dumps({"schema":"tag_ch2_e2_runner_invocation_status_v1","runner_exit_code":code,
    "timeout_limit_s":float(sys.argv[3]),"timeout_triggered":code == 124,"recorded_wall_time":time.time()},
    indent=2, sort_keys=True) + "\n")
PY
    python3 - "$output" "$episode_id" "$runner_exit_code" <<'PY'
import json, pathlib, sys
root = pathlib.Path(sys.argv[1]); episode_id = sys.argv[2]; runner_code = int(sys.argv[3])
preflight_path = root / "preflight_result.json"
observer_path = root / "nav_stall_observer_request.json"
preflight_status = None; runtime_started = None
try: preflight_status = json.loads(preflight_path.read_text()).get("preflight")
except (OSError, ValueError): pass
try: runtime_started = json.loads(observer_path.read_text()).get("runtime_started")
except (OSError, ValueError): pass
try: request = json.loads((root / "episode_request.json").read_text())
except (OSError, ValueError): request = {}
status = "PASS" if (runner_code == 0 and preflight_status == "PASS" and runtime_started is False
                     and request.get("episode_id") == episode_id and request.get("status") == "PREFLIGHT_ONLY") else "FAIL"
payload = {"schema":"tag_ch2_e2_preflight_forwarding_status_v1","e2_mode":"preflight",
    "e1_invoked":True,"e1_exit_code":runner_code,"e1_timeout":runner_code == 124,
    "preflight_result_path":str(preflight_path),"observer_request_path":str(observer_path),
    "preflight_result_status":preflight_status,"observer_runtime_started":runtime_started,"status":status}
(root / "preflight_forwarding_status.json").write_text(json.dumps(payload, indent=2, sort_keys=True) + "\n")
if status != "PASS": raise SystemExit(runner_code if runner_code else 1)
PY
    exit 0
  fi
  set +e
  E2_EPISODE_ID="$episode_id" timeout "$wall_time_safety_limit" "$runner" "${args[@]}"
  runner_exit_code=$?
  set -e
  python3 - "$output/runner_invocation_status.json" "$runner_exit_code" "$wall_time_safety_limit" <<'PY'
import json, pathlib, sys, time
path = pathlib.Path(sys.argv[1])
code = int(sys.argv[2])
payload = {
    "schema": "tag_ch2_e1_runner_invocation_status_v1",
    "runner_exit_code": code,
    "timeout_limit_s": float(sys.argv[3]),
    "timeout_triggered": code == 124,
    "recorded_wall_time": time.time(),
}
path.write_text(json.dumps(payload, indent=2, sort_keys=True) + "\n")
PY
  metric_finalize_exit=0
  if [[ "$mode" == "run" ]]; then
    set +e
    python3 "$(dirname "$0")/finalize_episode_metrics.py" \
      --episode-root "$output" --output "$output/metrics/episode_metric_admission.json"
    metric_finalize_exit=$?
    set -e
  else
    metric_finalize_exit=0
    cat >"$output/metric_finalization_status.json" <<'JSON'
{"schema":"tag_ch2_metric_finalization_status_v1","metric_finalization_status":"NOT_APPLICABLE","metric_finalization_exit_code":null,"episode_final_admission":"NOT_APPLICABLE"}
JSON
  fi
  if [[ "$mode" == "run" ]]; then
  python3 - "$output/metric_finalization_status.json" "$metric_finalize_exit" "$runner_exit_code" <<'PY'
import json, pathlib, sys
path = pathlib.Path(sys.argv[1])
metric_exit = int(sys.argv[2]); runner_exit = int(sys.argv[3])
path.write_text(json.dumps({
    "schema": "tag_ch2_metric_finalization_status_v1",
    "metric_finalization_exit_code": metric_exit,
    "runner_exit_code": runner_exit,
    "metric_finalization_status": "PASS" if metric_exit == 0 else "NOT_ADMITTED",
    "episode_final_admission": "GRANTED_SYNTHETIC_ONLY" if metric_exit == 0 and runner_exit == 0 else "NOT_GRANTED",
}, indent=2, sort_keys=True) + "\n")
PY
  fi
  if [[ "$runner_exit_code" -ne 0 ]]; then
    exit "$runner_exit_code"
  fi
  exit "$metric_finalize_exit"
fi
