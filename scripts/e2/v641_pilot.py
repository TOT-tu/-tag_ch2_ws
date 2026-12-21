"""V6.41 engineering identities. Reference numbers only select an archived seed."""
from scripts.e2.formal_slot import row_for

REFERENCES = {641001: 12, 641002: 30, 641003: 32, 641004: 50, 641005: 25}
MODE = 'FULL_PLANCOST_DA_DIRECTION_V1'


def reference(run_id, scene, alias, repetition, seed):
    slot = REFERENCES.get(int(run_id))
    if slot is None:
        raise ValueError('V641_ID')
    row = row_for(slot)
    if (scene, alias, int(repetition), int(seed), 'J') != (
            row['scene_id'], row['block_id'].split('-')[0],
            int(row['block_id'][-1]), row['seed'], row['method']):
        raise ValueError('V641_PAIR')
    return slot


if __name__ == '__main__':
    import sys
    print(reference(*sys.argv[1:]))
