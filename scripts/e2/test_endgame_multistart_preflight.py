import json
import pathlib
import tempfile
import unittest

from scripts.e2.prepare_multistart_spawn import prepare, sha
from scripts.e2.verify_bookstore_spawn_clearance import triangle_xy_distance


class MultistartPreflightTests(unittest.TestCase):
    def test_real_spawn_block_only_and_identity_rejection(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = pathlib.Path(tmp)
            block = ('if [[ "${WORLD}" == "bookstore" ]]; then\n'
                     '  SPAWN_X="1.23"\n  SPAWN_Y="6.35"\n'
                     '  SPAWN_Z="0.11"\n  SPAWN_YAW="-3.10"\nfi')
            original = '#!/bin/bash\n' + block + '\necho unchanged\n'
            launch = root / 'launch.sh'
            spawn = root / 'spawn.launch.py'
            world = root / 'bookstore.world'
            launch.write_text(original)
            spawn.write_text('gazebo create x y z yaw\n')
            world.write_text('bookstore SDF\n')
            cfg = {'benchmark_launch_sha256': sha(launch.read_bytes()),
                   'benchmark_spawn_launch_sha256': sha(spawn.read_bytes()),
                   'benchmark_world_sha256': sha(world.read_bytes()),
                   'starts': {'S1': {'world_x_m': -4, 'world_y_m': 5,
                                      'world_z_m': .11, 'world_yaw_rad': -2.5}}}
            config = root / 'starts.json'
            config.write_text(json.dumps(cfg))
            evidence = root / 'manifest.json'
            result = prepare('S1', config, launch, spawn, world, evidence)
            self.assertEqual(launch.read_text(), original.replace(block,
                block.replace('1.23', '-4').replace('6.35', '5').replace('-3.10', '-2.5')))
            self.assertEqual(result['patched_launch_sha256'], sha(launch.read_bytes()))
            self.assertEqual(json.loads(evidence.read_text())['start_name'], 'S1')
            with self.assertRaisesRegex(ValueError, 'BENCHMARK_SOURCE_IDENTITY_MISMATCH'):
                prepare('S1', config, launch, spawn, world, evidence)

    def test_tampered_world_fails_before_spawn_patch(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = pathlib.Path(tmp)
            launch = root / 'launch.sh'
            spawn = root / 'spawn.launch.py'
            world = root / 'world'
            launch.write_text('unchanged')
            spawn.write_text('spawn')
            world.write_text('world')
            cfg = {'benchmark_launch_sha256': sha(launch.read_bytes()),
                   'benchmark_spawn_launch_sha256': sha(spawn.read_bytes()),
                   'benchmark_world_sha256': sha(world.read_bytes()),
                   'starts': {'S1': {'world_x_m': 0, 'world_y_m': 0,
                                      'world_z_m': .11, 'world_yaw_rad': 0}}}
            config = root / 'config.json'
            config.write_text(json.dumps(cfg))
            world.write_text('tampered world')
            with self.assertRaisesRegex(ValueError, 'BENCHMARK_SOURCE_IDENTITY_MISMATCH'):
                prepare('S1', config, launch, spawn, world, root / 'out.json')
            self.assertEqual(launch.read_text(), 'unchanged')

    def test_degenerate_wall_projection_uses_segment_distance(self):
        self.assertAlmostEqual(triangle_xy_distance(2, 1,
            [(0, 0, 0), (1, 0, 1), (1, 0, 0)]), 2 ** .5)


if __name__ == '__main__':
    unittest.main()
