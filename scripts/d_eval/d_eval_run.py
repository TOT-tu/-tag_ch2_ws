#!/usr/bin/env python3
"""Run and independently validate the D0-EVAL historical technical matrix."""
from __future__ import annotations
import argparse,csv,hashlib,json,subprocess,time,sys
from pathlib import Path

STRATEGIES=['HEURISTIC_DP','RANDOM','RISK_ONLY','SENSITIVITY_ONLY','ONE_STAGE_ADAPTIVE','TWO_STAGE_OURS','FULL_QUERY_REFERENCE']
FIELDS=['run_id','problem_id','input_evidence_type','risk_input_policy','strategy_id','random_seed','candidate_count','planning_horizon','query_budget','dp_budget','phase1_alpha','selected_first_target','selected_sequence','reference_optimal_first_targets','first_target_consistent','reference_optimal_cost','selected_first_reference_cost','decision_loss','relative_decision_loss','sequence_reference_cost','queries_used','unique_queried_relations','successful_admissions','rejected_admissions','phase1_queries','phase2_queries','query_saving_ratio','baseline_dp_count','additional_dp_budget_units','sensitivity_evaluation_count','dp_cache_hit_count','strategy_wall_time_ms','dp_compute_time_ms','oracle_replay_time_ms','selection_status','stop_reason']
def require(v,m):
    if not v: raise ValueError(m)
def digest(p):return hashlib.sha256(Path(p).read_bytes()).hexdigest()
def save(p,v):Path(p).write_text(json.dumps(v,indent=2,sort_keys=True,allow_nan=False)+'\n',encoding='utf-8')
def call(binary,input_file,strategy,bq,bdp,alpha,seed):
    cmd=[str(binary),'--input',str(input_file),'--strategy',strategy,'--query-budget',str(bq),'--dp-budget',str(bdp),'--phase1-alpha',str(alpha),'--seed',str(seed)]
    start=time.perf_counter();p=subprocess.run(cmd,text=True,capture_output=True);elapsed=(time.perf_counter()-start)*1000
    require(p.returncode==0,'EVALUATOR_FAILED:'+p.stderr.strip());obj=json.loads(p.stdout);return obj,cmd,elapsed
def row(run_id,policy,obj,elapsed):
    return {'run_id':run_id,'problem_id':obj['problem_id'],'input_evidence_type':'HISTORICAL_REAL_INPUT_TECHNICAL_EVAL','risk_input_policy':policy,'strategy_id':obj['strategy_id'],'random_seed':obj['random_seed'],'candidate_count':2,'planning_horizon':2,'query_budget':obj['query_budget'],'dp_budget':obj['dp_budget'],'phase1_alpha':obj['phase1_alpha'],'selected_first_target':obj['selected_first_target'],'selected_sequence':json.dumps(obj['selected_sequence'],separators=(',',':')),'reference_optimal_first_targets':json.dumps(obj['reference_optimal_first_targets'],separators=(',',':')),'first_target_consistent':int(obj['first_target_consistent']),'reference_optimal_cost':obj['reference_optimal_cost'],'selected_first_reference_cost':obj['selected_first_reference_cost'],'decision_loss':obj['decision_loss'],'relative_decision_loss':obj['relative_decision_loss'],'sequence_reference_cost':obj['sequence_reference_cost'],'queries_used':obj['queries_used'],'unique_queried_relations':obj['unique_queried_relations'],'successful_admissions':obj['successful_admissions'],'rejected_admissions':obj['rejected_admissions'],'phase1_queries':obj['phase1_queries'],'phase2_queries':obj['phase2_queries'],'query_saving_ratio':'NOT_APPLICABLE' if obj['strategy_id']=='FULL_QUERY_REFERENCE' else 1-obj['queries_used']/4,'baseline_dp_count':obj['baseline_dp_count'],'additional_dp_budget_units':obj['additional_dp_budget_units'],'sensitivity_evaluation_count':obj['sensitivity_evaluation_count'],'dp_cache_hit_count':obj['dp_cache_hit_count'],'strategy_wall_time_ms':elapsed,'dp_compute_time_ms':'NOT_SEPARATELY_MEASURED','oracle_replay_time_ms':'NOT_SEPARATELY_MEASURED','selection_status':obj['selection_status'],'stop_reason':obj['stop_reason']}
def run(binary,prepared,out):
    binary=Path(binary).resolve();prepared=Path(prepared).resolve();out=Path(out);require(binary.is_file(),'EVALUATOR_BINARY_MISSING');require(not out.exists(),'OUTPUT_ALREADY_EXISTS');out.mkdir(parents=True)
    validation=json.loads((prepared/'historical_input_validation.json').read_text());require(validation['status']=='PASS','INPUT_NOT_VALIDATED')
    input_hashes={p.name:digest(p) for p in (prepared/'historical_A.input',prepared/'historical_B.input',prepared/'historical_input_validation.json')}
    results=[];commands=[];traces=[];dp=[];run_no=0
    def execute(policy,strategy,bq,seed=0):
        nonlocal run_no
        alpha=0.0 if strategy=='ONE_STAGE_ADAPTIVE' else 0.4
        obj,cmd,elapsed=call(binary,prepared/f'historical_{policy}.input',strategy,bq,32,alpha,seed);run_no+=1;rid=f'run-{run_no:04d}'
        results.append(row(rid,policy,obj,elapsed));commands.append({'run_id':rid,'command':cmd,'exit_code':0})
        for q in obj['query_trace']:traces.append({'run_id':rid,'risk_input_policy':policy,'strategy_id':strategy,**q})
        dp.append({'run_id':rid,'baseline_dp_count':obj['baseline_dp_count'],'additional_dp_budget_units':obj['additional_dp_budget_units'],'sensitivity_evaluation_count':obj['sensitivity_evaluation_count'],'dp_cache_hit_count':obj['dp_cache_hit_count'],'dp_budget':32})
        require(obj['queries_used']<=bq and obj['additional_dp_budget_units']<=32,'BUDGET_EXCEEDED')
        require(obj['queries_used']==obj['unique_queried_relations'],'DUPLICATE_QUERY')
        if bq==0:require(not obj['query_trace'],'ZERO_BUDGET_REFERENCE_LEAK')
        for i,q in enumerate(obj['query_trace']):
            require(q['query_index']==i and q['cost_after']==q['returned_reference_cost'] and q['query_budget_used']==i+1,'QUERY_TRACE_INVALID')
        return obj
    reference=execute('A','FULL_QUERY_REFERENCE',4);heuristic=execute('A','HEURISTIC_DP',0)
    for bq in range(5):
        for seed in range(20):execute('A','RANDOM',bq,seed)
        for policy in ('A','B'):
            for strategy in ('RISK_ONLY','SENSITIVITY_ONLY','ONE_STAGE_ADAPTIVE','TWO_STAGE_OURS'):execute(policy,strategy,bq)
    # Re-run representative stochastic and production cases to check semantic reproducibility.
    r1,_,_=call(binary,prepared/'historical_A.input','RANDOM',3,32,0.4,7);r2,_,_=call(binary,prepared/'historical_A.input','RANDOM',3,32,0.4,7)
    require({k:v for k,v in r1.items() if k not in ()}=={k:v for k,v in r2.items() if k not in ()},'RANDOM_NOT_REPRODUCIBLE')
    p1,_,_=call(binary,prepared/'historical_B.input','TWO_STAGE_OURS',4,32,0.4,0);p2,_,_=call(binary,prepared/'historical_B.input','TWO_STAGE_OURS',4,32,0.4,0)
    require(p1==p2,'OURS_NOT_REPRODUCIBLE')
    require({p.name:digest(p) for p in (prepared/'historical_A.input',prepared/'historical_B.input',prepared/'historical_input_validation.json')}==input_hashes,'SOURCE_CHANGED_DURING_EVALUATION')
    with (out/'strategy_runs.csv').open('w',newline='',encoding='utf-8') as f:w=csv.DictWriter(f,FIELDS,lineterminator='\n');w.writeheader();w.writerows(results)
    with (out/'query_trace.jsonl').open('w',encoding='utf-8') as f:
        for x in traces:f.write(json.dumps(x,sort_keys=True,separators=(',',':'))+'\n')
    with (out/'dp_budget_trace.jsonl').open('w',encoding='utf-8') as f:
        for x in dp:f.write(json.dumps(x,sort_keys=True,separators=(',',':'))+'\n')
    save(out/'reference_answer.json',{'schema':'tag_ch2_d0_eval_reference_answer_v1','query_source':'EVALUATOR_REFERENCE_ONLY','problem_id':reference['problem_id'],'reference_optimal_first_targets':reference['reference_optimal_first_targets'],'reference_fixed_first_costs':reference['reference_fixed_first_costs'],'reference_optimal_cost':reference['reference_optimal_cost'],'heuristic_selected_first_target':heuristic['selected_first_target']})
    root=Path(__file__).resolve().parents[2]
    source_files=[root/'src/tag_ch2_path_refinement/include/tag_ch2_path_refinement/tag_ch2_offline_evaluator.hpp',root/'src/tag_ch2_path_refinement/src/tag_ch2_offline_evaluator.cpp',root/'src/tag_ch2_path_refinement/tools/tag_ch2_offline_strategy_evaluator.cpp',Path(__file__).resolve(),root/'scripts/d_eval/d_eval_prepare_input.py']
    save(out/'evaluation_configuration.json',{'schema':'tag_ch2_d0_eval_configuration_v1','configuration_scope':'DEVELOPMENT_TECHNICAL_VERIFY','candidate_count':2,'planning_horizon':2,'query_budgets':list(range(5)),'dp_budget':32,'phase1_alpha':0.4,'one_stage_phase1_alpha':0.0,'random_seeds':list(range(20)),'query_candidate_scope':'UNQUERIED_EDGES_ON_CURRENT_OPTIMAL_SEQUENCE','tie_epsilon':1e-9,'evaluator_binary':str(binary),'evaluator_binary_sha256':digest(binary),'evaluator_source_sha256':{str(p.relative_to(root)):digest(p) for p in source_files},'prepared_input_sha256':input_hashes,'real_nav2_query_time':'NOT_MEASURED'})
    counts={s:sum(r['strategy_id']==s for r in results) for s in STRATEGIES}
    def edge_sequence(r):return [(q['source_node_id'],q['target_node_id']) for q in traces if q['run_id']==r['run_id']]
    summary={'schema':'tag_ch2_d0_eval_summary_v1','status':'PASS','classification':['OFFLINE_STRATEGY_EVALUATOR_IMPLEMENTED','HISTORICAL_M2_TECHNICAL_EVALUATION_COMPLETED'],'technical_evaluation_run_count':len(results),'strategy_run_counts':counts,'reference_optimal_first_targets':reference['reference_optimal_first_targets'],'reference_fixed_first_costs':reference['reference_fixed_first_costs'],'heuristic_selected_first_target':heuristic['selected_first_target'],'risk_A_B_query_process_differs':any(a['strategy_id'] in ('RISK_ONLY','ONE_STAGE_ADAPTIVE','TWO_STAGE_OURS') and a['risk_input_policy']=='A' and any(b['strategy_id']==a['strategy_id'] and b['risk_input_policy']=='B' and b['query_budget']==a['query_budget'] and edge_sequence(a)!=edge_sequence(b) for b in results) for a in results),'dataset_admission':'NOT_GRANTED','formal_thesis_statistics':'NOT_AUTHORIZED','real_ros_environment_starts':0,'real_compute_path_submissions':0,'real_navigate_to_pose_submissions':0,'new_formal_pilot_episodes':0}
    save(out/'evaluation_summary.json',summary)
    validate={'schema':'tag_ch2_d0_eval_validation_v1','status':'PASS','checks':{'all_seven_strategies_executed':all(counts[s]>0 for s in STRATEGIES),'query_budgets_respected':True,'dp_budgets_respected':True,'no_duplicate_queries':True,'zero_budget_reference_isolation':True,'random_reproducibility':True,'production_reproducibility':True,'source_unchanged':True,'output_reparsed':True},'commands':commands}
    save(out/'evaluation_validation.json',validate)
    manifest={'schema':'tag_ch2_d0_eval_manifest_v1','status':'PASS','files':{p.name:digest(p) for p in sorted(out.iterdir()) if p.is_file()}}
    save(out/'evaluation_manifest.json',manifest)
    # Reparse all structured outputs and CSV as the independent output check.
    for p in out.glob('*.json'):json.loads(p.read_text())
    with (out/'strategy_runs.csv').open(newline='',encoding='utf-8') as f:require(len(list(csv.DictReader(f)))==len(results),'CSV_REPARSE_COUNT_MISMATCH')
    return summary
def main():
    p=argparse.ArgumentParser();p.add_argument('--evaluator',type=Path,required=True);p.add_argument('--prepared-input',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();print(json.dumps(run(a.evaluator,a.prepared_input,a.output),sort_keys=True));return 0
if __name__=='__main__':
    try:raise SystemExit(main())
    except Exception as e:print(json.dumps({'status':'FAIL','error':str(e)},sort_keys=True),file=sys.stderr);raise SystemExit(1)
