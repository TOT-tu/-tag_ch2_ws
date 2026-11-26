#!/usr/bin/env bash
set -euo pipefail

usage(){ echo "usage: $0 --problem DIR --manifest-sha SHA --output DIR [--preflight|--execute]" >&2; }
problem= manifest_sha= output= mode=
while (($#)); do case "$1" in
  --problem) problem=$2; shift 2;;
  --manifest-sha) manifest_sha=$2; shift 2;;
  --output) output=$2; shift 2;;
  --preflight) mode=preflight; shift;;
  --execute) mode=execute; shift;;
  -h|--help) usage; exit 0;; *) usage; exit 2;;
esac; done
[[ -d "$problem" && -n "$manifest_sha" && -n "$output" && -n "$mode" ]] || { usage; exit 2; }
[[ "$output" = /* && ! -e "$output" && ! -L "$output" ]] || { echo OUTPUT_MUST_BE_NEW >&2; exit 2; }
algorithm_sha=$(git -C /home/robot/tag_ch2_ws rev-parse HEAD)
python3 - "$problem" "$manifest_sha" "$output" "$mode" "$algorithm_sha" <<'PY'
import hashlib,json,sys
from pathlib import Path
root=Path.cwd();sys.path[:0]=[str(root/'scripts/c2'),str(root/'scripts/verification')]
from c1_problem_reader import read_c1_problem, plain
problem,expected,out,mode,algorithm=sys.argv[1:]
p=Path(problem); manifest=p/'problem_manifest.json'; actual=hashlib.sha256(manifest.read_bytes()).hexdigest()
loaded=read_c1_problem(p); m=int(plain(loaded.manifest)['candidate_count'])
if actual != expected: raise SystemExit('MANIFEST_SHA_MISMATCH')
if loaded.problem_id != '0b7702fcf09a7f4edeb4d9043cc3e0df23f7f231f84fc4e8d604024215cfdaf6': raise SystemExit('UNAUTHORIZED_PROBLEM_ID')
if m != 2: raise SystemExit('UNAUTHORIZED_CANDIDATE_COUNT')
events=Path('/home/robot/TAG_CH2_C4_3_SIMPLIFIED_PILOT_REMAINING_20261126/EP03/attempt_01/attempt/c1_export/capture_events.jsonl')
items=[json.loads(x) for x in events.read_text().splitlines() if x.strip()]
event=next((x for x in items if x.get('problem_id')==loaded.problem_id),None)
if event is None or event.get('run_id') != '43003' or event.get('batch_id') != '1' or event.get('source_revision') != '37db975e0ec26cba504a194b0d5dad2a22d6d012': raise SystemExit('CAPTURE_EVENT_BINDING_INVALID')
payload={'schema':'tag_ch2_c4_3_single_case_reference_authorization_v1','status':'PRE_QUERY_SELECTED_PILOT_CASE','problem_id':loaded.problem_id,'problem_manifest_sha256':actual,'problem_source':str(p.resolve()),'environment_id':'controlled_reference_c2','episode_id':'EP03','run_id':'43003','session_id':event['session_id'],'batch_id':event['batch_id'],'capture_sequence':1,'selection_design_sha256':hashlib.sha256(Path('TAG_CH2_C4_3_SIMPLIFIED_CAPTURE_DESIGN_V1.md').read_bytes()).hexdigest(),'selection_amendment_sha256':hashlib.sha256(Path('TAG_CH2_C4_3_SIMPLIFIED_CAPTURE_DESIGN_V1_AMENDMENT_1.md').read_bytes()).hexdigest(),'capture_configuration_id':json.loads(Path('TAG_CH2_C4_3_PILOT_CAPTURE_CONFIGURATION_V3.json').read_text())['capture_configuration_id'],'expected_legal_relations':4,'algorithm_source_sha':algorithm,'explorer_source_revision':'37db975e0ec26cba504a194b0d5dad2a22d6d012','qualification_evidence':{'c1_validation_report':str((p/'validation_report.json').resolve()),'capture_event':str(events.resolve())},'execution_authorized':mode=='execute'}
Path(out).mkdir(parents=True)
(Path(out)/'pre_query_case_authorization.json').write_text(json.dumps(payload,indent=2,sort_keys=True)+'\n')
print(json.dumps(payload,sort_keys=True))
PY
if [[ "$mode" == preflight ]]; then exit 0; fi
IMAGE_NAME=autonomous-exploration-benchmark:jazzy-harmonic
IMAGE_ID=sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59
DEPLOYMENT_ROOT=/home/robot/TAG_CH2_C4_1_C2_VERIFY_4_SERVICE_DISCOVERY_FIX_RUN1_DEPLOY_20261124_R1
FRONTIER_REPO=/home/robot/TAG_CH2_FRONTIER_FROZEN_SOURCE_37db975e
FRONTIER_SHA=37db975e0ec26cba504a194b0d5dad2a22d6d012
CONTROLLED_SHA=34d364c2780ced2896f4f7574fa5ae2d6e240cc3a1daaed78a9ab6ecfd7ac2db
PASSIVE_SHA=26314abcd6ef63807a7c0f13aa6d7ef1e048c6435d57f1107c9f6ed3e2424e8b
actual_image=$(docker image inspect "$IMAGE_NAME" --format '{{.Id}}')
[[ "$actual_image" == "$IMAGE_ID" ]] || { echo IMAGE_ID_MISMATCH >&2; exit 3; }
controlled="$DEPLOYMENT_ROOT/deployment_ws/install/tag_ch2_ros_adapter/lib/tag_ch2_ros_adapter/tag_ch2_controlled_query_probe"
passive="$DEPLOYMENT_ROOT/deployment_ws/install/tag_ch2_ros_adapter/lib/tag_ch2_ros_adapter/tag_ch2_graph_discovery_probe"
[[ "$(sha256sum "$controlled"|awk '{print $1}')" == "$CONTROLLED_SHA" ]] || { echo CONTROLLED_SHA_MISMATCH >&2; exit 3; }
[[ "$(sha256sum "$passive"|awk '{print $1}')" == "$PASSIVE_SHA" ]] || { echo PASSIVE_SHA_MISMATCH >&2; exit 3; }
[[ -z "$(git -C /home/robot/tag_ch2_ws status --porcelain --untracked-files=all)" ]] || { echo ALGORITHM_WORKTREE_NOT_CLEAN >&2; exit 3; }
[[ "$(git -C "$FRONTIER_REPO" rev-parse HEAD)" == "$FRONTIER_SHA" ]] || { echo FROZEN_FRONTIER_SHA_MISMATCH >&2; exit 3; }
mkdir -p "$output"
container="tag_ch2_c4_3_case_reference_${$}_$(date +%s)"; created=false
cleanup(){ if [[ "$created" == true ]] && docker inspect "$container" >/dev/null 2>&1; then docker rm -f "$container" >/dev/null || true; fi; }
trap cleanup EXIT
docker create --name "$container" --network none -e ROS_DISTRO=jazzy -e ROS_DOMAIN_ID=198 -e ROS_LOCALHOST_ONLY=1 \
  -e TAG_CH2_IMAGE_ID="$IMAGE_ID" -e GIT_CONFIG_COUNT=2 -e GIT_CONFIG_KEY_0=safe.directory -e GIT_CONFIG_VALUE_0=/workspace/tag_ch2_ws \
  -e GIT_CONFIG_KEY_1=safe.directory -e GIT_CONFIG_VALUE_1=/workspace/frontier_exploration_ros2 \
  -v /home/robot/tag_ch2_ws:/workspace/tag_ch2_ws:ro -v "$FRONTIER_REPO":/workspace/frontier_exploration_ros2:ro \
  -v "$problem":/input/c1_problem:ro -v "$DEPLOYMENT_ROOT":/evidence:ro -v "$output":/m3 \
  "$IMAGE_NAME" bash -lc 'set -eo pipefail; set +u; source /opt/ros/jazzy/setup.bash; source /evidence/deployment_ws/install/setup.bash; set -u; export PYTHONPATH=/workspace/tag_ch2_ws/scripts/c2:/workspace/tag_ch2_ws/scripts/c3:/workspace/tag_ch2_ws/scripts/verification:$PYTHONPATH; exec /usr/bin/python3 /workspace/tag_ch2_ws/scripts/c3/c3_c3_full_m2_action.py "$@"' bash \
  --problem /input/c1_problem --output /m3/run --probe /evidence/deployment_ws/install/tag_ch2_ros_adapter/lib/tag_ch2_ros_adapter/tag_ch2_controlled_query_probe --expected-probe-sha "$CONTROLLED_SHA" \
  --passive-probe /evidence/deployment_ws/install/tag_ch2_ros_adapter/lib/tag_ch2_ros_adapter/tag_ch2_graph_discovery_probe --expected-passive-probe-sha "$PASSIVE_SHA" \
  --complete-preflight-required --execute-full-m2 --algorithm-repo /workspace/tag_ch2_ws --algorithm-sha "$algorithm_sha" \
  --frontier-repo /workspace/frontier_exploration_ros2 --frontier-sha "$FRONTIER_SHA" --deployment-image-id "$IMAGE_ID" > "$output/container_id.txt"
created=true
docker inspect "$container" > "$output/container_inspect.json"
set +e
docker start -a "$container" > "$output/execution.log" 2>&1
code=$?
set -e
docker inspect "$container" > "$output/container_state.json"
printf '%s\n' "$code" > "$output/container_exit_code.txt"
cleanup
created=false
[[ "$code" -eq 0 ]] || exit "$code"
