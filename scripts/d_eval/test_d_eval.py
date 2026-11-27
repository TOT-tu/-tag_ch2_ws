#!/usr/bin/env python3
"""Small deterministic checks for D0-EVAL preparation and runner rejection paths."""
import argparse,importlib.util,json,subprocess,tempfile,shutil
from pathlib import Path

HERE=Path(__file__).resolve().parent
def module(name):
    s=importlib.util.spec_from_file_location(name,HERE/(name+'.py'));m=importlib.util.module_from_spec(s);s.loader.exec_module(m);return m
prep=module('d_eval_prepare_input')
p=argparse.ArgumentParser();p.add_argument('--evaluator',type=Path,required=True);args=p.parse_args()
with tempfile.TemporaryDirectory() as td:
    out=Path(td)/'prepared';result=prep.prepare(Path(__file__).resolve().parents[2]/'TAG_CH2_C4_3_ACCEPTED_EVIDENCE_V1.json',out)
    assert result['status']=='PASS' and len(result['legal_relations'])==4
    assert (out/'historical_A.input').read_text()!= (out/'historical_B.input').read_text()
    try:prep.prepare(Path(__file__).resolve().parents[2]/'TAG_CH2_C4_3_ACCEPTED_EVIDENCE_V1.json',out);raise AssertionError('overwrite accepted')
    except ValueError as e:assert str(e)=='OUTPUT_ALREADY_EXISTS'
    damaged=Path(td)/'damaged.input';damaged.write_text((out/'historical_A.input').read_text().replace('reference\t0\t1','reference\t0\t0',1))
    common=[str(args.evaluator),'--strategy','RANDOM','--query-budget','1','--dp-budget','32']
    assert subprocess.run([*common,'--input',str(damaged)],capture_output=True).returncode!=0
    missing=Path(td)/'missing.input';missing.write_text('\n'.join(x for x in (out/'historical_A.input').read_text().splitlines() if not x.startswith('reference\t0\t1'))+'\n')
    assert subprocess.run([*common,'--input',str(missing)],capture_output=True).returncode!=0
    altered=Path(td)/'altered_prepared';shutil.copytree(out,altered)
    altered_input=altered/'historical_A.input'
    altered_input.write_text(altered_input.read_text().replace('reference\t0\t1', 'reference\t0\t2', 1))
    run_out=Path(td)/'altered_run'
    runner=[str(HERE/'d_eval_run.py'),'--evaluator',str(args.evaluator),'--prepared-input',str(altered),'--output',str(run_out)]
    rejected=subprocess.run(runner,text=True,capture_output=True)
    assert rejected.returncode != 0 and 'PREPARED_INPUT_HASH_MISMATCH' in rejected.stderr
print('DE-T5 prepare/reject/reproducibility fixtures PASS')
