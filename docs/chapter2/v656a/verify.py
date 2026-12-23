"""Verify the published ZIP without ROS or any external data."""
import csv
import hashlib
import io
import json
from pathlib import Path
import sys
import zipfile

if not __debug__:
    raise RuntimeError("Validation requires Python assertions")
here = Path(__file__).resolve().parent
digest, name = (here / 'SHA256SUMS').read_text().split()
archive = here / name
assert hashlib.sha256(archive.read_bytes()).hexdigest() == digest, 'ZIP_SHA256'
with zipfile.ZipFile(archive) as z:
    manifest = json.loads(z.read('manifest.json'))
    assert len(z.namelist()) == len(set(z.namelist())) == 166
    assert set(z.namelist()) == set(manifest['files']) | {'manifest.json'}
    for path, expected in manifest['files'].items():
        assert hashlib.sha256(z.read(path)).hexdigest() == expected, path
    for doc in here.glob('*.md'):
        if doc.name != 'README.md':
            assert z.read(next(p for p in z.namelist() if p.endswith('/' + doc.name))) == doc.read_bytes()

    def rows(path):
        return list(csv.DictReader(io.StringIO(z.read(path).decode())))

    runs = rows('01_tables/runs_162.csv')
    assert len(runs) == len({r['run_id'] for r in runs}) == 162
    assert sum(r['endpoint'] == 'PASS' for r in runs) == 145
    tracks = rows('03_plot_trajectories_and_maps/trajectory_index.csv')
    assert len(tracks) == 36 and len({r['run_id'] for r in tracks}) == 35
    assert [r['seed'] for r in tracks if r['block'] == 'C0-N3'] == ['20264814'] * 6
    for r in tracks:
        prefix = r['folder'] + '/'
        points = rows(prefix + 'odom.csv')
        assert len(points) == int(r['samples']) > 0
        failed = r['run_id'] == '650013'
        assert r['frame'] == ('terminal_failure_last_valid' if failed else 'exploration_end')
        assert {p['phase'] for p in points} == ({'explore'} if failed else {'explore', 'return'})
        assert len(json.loads(z.read(prefix + 'alignment.json'))['windows']) == 12
    assert any(r['run_id'] == '650013' and r['endpoint'] == 'FAIL' for r in tracks)
    print('PASS ZIP + 165 hashes, 162 runs, 36 index rows, 35 tracks')
    if len(sys.argv) == 2:
        with zipfile.ZipFile(sys.argv[1]) as other:
            assert sorted(z.namelist()) == sorted(other.namelist())
            for path in z.namelist():
                assert z.read(path) == other.read(path), path
        print('PASS 166 identical members')
