#!/usr/bin/env bash
set -euo pipefail
# Preparation-only entry point. It refuses to execute ROS or ComputePathToPose
# until a frozen selection_result is supplied by the authorized C4-3-C2 stage.
usage(){ echo "usage: $0 --selection FILE --configuration FILE --output DIR [--image-id ID]" >&2; }
selection= configuration= output= image_id=sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59
while (($#)); do case "$1" in
  --selection) selection=$2; shift 2;; --configuration) configuration=$2; shift 2;;
  --output) output=$2; shift 2;; --image-id) image_id=$2; shift 2;;
  -h|--help) usage; exit 0;; *) usage; exit 2;; esac; done
[[ -f "$selection" && -f "$configuration" && -n "$output" && ! -e "$output" ]] || { echo INVALID_INPUT >&2; exit 2; }
python3 - "$selection" "$configuration" "$output" "$image_id" <<'PY'
import json,hashlib,sys
from pathlib import Path
selection=Path(sys.argv[1]); configuration=Path(sys.argv[2]); output=Path(sys.argv[3]); image_id=sys.argv[4]
s=json.loads(selection.read_text()); c=json.loads(configuration.read_text())
if s.get('schema')!='tag_ch2_c4_selection_result_v1': raise SystemExit('SELECTION_SCHEMA_INVALID')
if c.get('docker_image',{}).get('id')!=image_id: raise SystemExit('IMAGE_ID_MISMATCH')
if not isinstance(s.get('selection_protocol_id'),str) or not isinstance(s.get('capture_configuration_id'),str): raise SystemExit('SELECTION_IDENTITY_MISSING')
if not any(x.get('selection_status')=='SELECTED_PRE_QUERY' for x in s.get('records',[])): raise SystemExit('NO_FROZEN_SELECTED_CASE')
if output.exists(): raise SystemExit('OUTPUT_MUST_BE_NEW')
output.mkdir(parents=True)
payload={'schema':'tag_ch2_c4_reference_entry_preflight_v1','status':'PASS','ros_initialized':False,'compute_path_submissions':0,'selection_sha256':hashlib.sha256(selection.read_bytes()).hexdigest(),'configuration_sha256':hashlib.sha256(configuration.read_bytes()).hexdigest(),'selection_protocol_id':s['selection_protocol_id'],'capture_configuration_id':s['capture_configuration_id'],'image_id':image_id,'execution_status':'PREPARATION_ONLY_NOT_EXECUTED'}
(output/'reference_entry_preflight.json').write_text(json.dumps(payload,indent=2,sort_keys=True)+'\n')
print(json.dumps(payload,sort_keys=True))
PY
