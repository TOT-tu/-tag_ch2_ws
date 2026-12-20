"""Verify a frozen row. No registry writes, no ROS and no execution authority."""
import hashlib
import json
from pathlib import Path

from scripts.e2.multistart_contract import (
    FROZEN, canonical_sha256, identity_contract_error, verify_episode_identity,
)

ROOT = Path(__file__).resolve().parents[2]
PLAN = ROOT / 'docs/chapter2/v634/plan.jsonl'
PLAN_SHA = '560f01c21f4e944875a4059449dd86f4476f255c62db5e6cc60944636484699a'
ORIGINAL_ROOT = Path('/home/robot/TAG_CH2_V633O_snapshots/source')


def row_for(slot):
    raw = PLAN.read_bytes()
    if hashlib.sha256(raw).hexdigest() != PLAN_SHA:
        raise ValueError('FORMAL_PLAN_CHANGED')
    if str(slot) == '61':
        # One replacement identity for the original slot 15. Do not append a trial.
        row = json.loads(raw.splitlines()[14])
        row.update(plan_index=61, recovery_of=635015, original_plan_index=15,
                   formal_run_id=635061, episode_id='CH2_FORMAL_FULL_PLANCOST_DA_V1_S1_635061',
                   evidence_path='/home/robot/TAG_CH2_V635/runs/B1-R1_A_635061',
                   identity_sha256='fe08fc1eb08e3a5fe09b6484e460ac6b94bb156bf6d84a4acc533e1f6b0a92b5')
        return row
    if str(slot) not in {str(n) for n in range(1, 61)}:
        raise ValueError('FORMAL_SLOT_INVALID')
    return json.loads(raw.splitlines()[int(slot) - 1])


def verify_binding(slot, identity, *, output=None):
    row = row_for(slot)
    if not verify_episode_identity(identity) or identity_contract_error(identity):
        raise ValueError('FORMAL_IDENTITY_INVALID')
    # The frozen digest includes two checkout-dependent metadata paths. Verify
    # the actual digest first, then compare all fields in the frozen namespace.
    canonical = dict(identity)
    canonical.pop('identity_sha256')
    for key, spec in [('start_config_path', 'start_file'), ('roi_definition_path', 'roi_file')]:
        suffix = FROZEN[row['scene_id']][spec]
        if not Path(identity[key]).is_absolute() or Path(identity[key]).parts[-len(Path(suffix).parts):] != Path(suffix).parts:
            raise ValueError('FORMAL_CONFIG_PATH_INVALID')
        canonical[key] = str(ORIGINAL_ROOT / suffix)
    if canonical_sha256(canonical) != row['identity_sha256']:
        raise ValueError('FORMAL_SLOT_IDENTITY_MISMATCH')
    if output is not None:
        expected = Path('/evidence_parent') / Path(row['evidence_path']).name / 'episode'
        if Path(output) != expected:
            raise ValueError('FORMAL_OUTPUT_MISMATCH')
    return row


def check_host(slot, scene, start, algorithm, run, seed, repetition, key, output):
    row = row_for(slot)
    expected = [row[k] for k in ('scene_id', 'start_alias', 'algorithm_cli', 'formal_run_id',
                                 'seed', 'repetition', 'plan_key', 'evidence_path')]
    if list(map(str, expected)) != [scene, start, algorithm, run, seed, repetition, key, output]:
        raise ValueError('FORMAL_SLOT_ARGUMENT_MISMATCH')
    if str(Path(output).resolve()) != output:
        raise ValueError('FORMAL_OUTPUT_MISMATCH')


if __name__ == '__main__':
    import sys
    check_host(*sys.argv[1:])
