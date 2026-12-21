set -eo pipefail
for file in scripts/e1/run_e1_online.sh scripts/e2/{run_ch2_formal_bookstore,run_e2_experiment}.sh; do bash -n "$file"; done
export PYTHONPATH=.:scripts/e1:scripts/e2 PYTHONDONTWRITEBYTECODE=1
python3 -m unittest -v test_readiness_responses test_prestart_parameter_gate test_formal_slot test_v641_pilot test_formal_runtime_cleanup test_ch2_formal_bookstore_source_gate test_v635_shutdown test_v635h
bash docs/chapter2/v634a/seedtest
bash docs/chapter2/v634a/chain
