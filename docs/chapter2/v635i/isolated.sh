set -eo pipefail
docker run --rm --network none --pull=never --user "$(id -u):$(id -g)" -e HOME=/tmp -v "$PWD:/algo:ro" -w /algo sha256:8a4fb7bc31bc7ea81893e34e5d979acd02bf8f220ed95f17c56500242c2a1e59 bash -ec '
source /opt/ros/jazzy/setup.bash
source /opt/benchmark_ws/install/setup.bash
export PYTHONDONTWRITEBYTECODE=1 PYTHONPATH="/algo:/algo/scripts/e1:/algo/scripts/e2:$PYTHONPATH"
python3 scripts/e2/test_v635i_shutdown.py
python3 scripts/e2/test_episode_metric_ros_transport.py
python3 -m unittest -v scripts.e2.test_episode_metric_boundary scripts.e2.test_experiment_metrics scripts.e2.test_metric_admission
'
