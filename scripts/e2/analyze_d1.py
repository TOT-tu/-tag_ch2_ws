#!/usr/bin/env python3
"""Descriptive D1 risk/route-bias analysis; never grants dataset admission."""
from __future__ import annotations
import argparse, csv, json, math
from collections import Counter
from pathlib import Path

def rank(values):
    order = sorted(range(len(values)), key=lambda i: values[i]); result = [0.0] * len(values); i = 0
    while i < len(values):
        j = i
        while j + 1 < len(values) and values[order[j + 1]] == values[order[i]]: j += 1
        r = (i + j) / 2.0 + 1.0
        for k in range(i, j + 1): result[order[k]] = r
        i = j + 1
    return result

def spearman(a, b):
    if len(a) < 2: return None
    ra, rb = rank(a), rank(b); ma, mb = sum(ra)/len(ra), sum(rb)/len(rb)
    num = sum((x-ma)*(y-mb) for x,y in zip(ra,rb)); den = math.sqrt(sum((x-ma)**2 for x in ra)*sum((y-mb)**2 for y in rb))
    return None if den == 0 else num / den

def read_rows(path, level):
    with path.open(newline='', encoding='utf-8') as handle: rows = list(csv.DictReader(handle))
    out=[]
    for row in rows:
        # The two input files are the Core/Extended partition; data_tier is
        # the risk口径 (A/B), not the file partition.  Keep both risk policies
        # as rows and report them separately in the derived tables.
        if row.get('d1_eligibility') != 'PASS' or row.get('final_status') != 'SUCCESS': continue
        try:
            numeric={k:float(row[k]) for k in ('risk_score','occupied_ratio','unknown_ratio','cost_exposure','lower_cost','reference_cost','delta_cost','relative_length_distortion')}
        except (KeyError,ValueError): continue
        numeric.update({'case_id':row['case_id'],'episode_group':row['episode_group'],'risk_input_policy':row['risk_input_policy'],'relation_identity':row['relation_identity']}); numeric['absolute_cost_error']=abs(numeric['reference_cost']-numeric['lower_cost']); out.append(numeric)
    return out

def analyze(rows):
    features=('risk_score','occupied_ratio','unknown_ratio','cost_exposure')
    correlations={feature:spearman([x[feature] for x in rows],[x['absolute_cost_error'] for x in rows]) for feature in features}
    groups={label:[x['absolute_cost_error'] for x in rows if ((0 <= x['risk_score'] < 1/3 and label=='[0,1/3)') or (1/3 <= x['risk_score'] < 2/3 and label=='[1/3,2/3)') or (2/3 <= x['risk_score'] <= 1 and label=='[2/3,1]'))] for label in ('[0,1/3)','[1/3,2/3)','[2/3,1]')}
    return {'rows':len(rows),'episodes':len({x['episode_group'] for x in rows}),'problems':len({x['case_id'] for x in rows}),'directed_relations':len(rows),'undirected_corridor_groups':None,'correlations_spearman_absolute_cost_error':correlations,'risk_bins':{k:{'count':len(v),'mean_absolute_cost_error':(sum(v)/len(v) if v else None)} for k,v in groups.items()},'classification':'PILOT_DESCRIPTIVE_ANALYSIS','formal_thesis_statistics':'NOT_AUTHORIZED'}

def main():
    p=argparse.ArgumentParser(); p.add_argument('--core',type=Path,required=True); p.add_argument('--extended',type=Path,required=True); p.add_argument('--output',type=Path,required=True); args=p.parse_args(); args.output.mkdir(parents=True,exist_ok=True)
    reports={}
    all_rows=[]
    for label,path in (('core',args.core),('extended',args.extended)):
        rows=read_rows(path,label.upper()); reports[label]=analyze(rows); all_rows.extend(rows)
        with (args.output/f'd1_{label}_rows.csv').open('w',newline='',encoding='utf-8') as handle:
            fields=['case_id','episode_group','risk_input_policy','relation_identity','risk_score','absolute_cost_error','relative_length_distortion']; writer=csv.DictWriter(handle,fieldnames=fields); writer.writeheader(); writer.writerows({k:r.get(k) for k in fields} for r in rows)
    fields=['case_id','episode_group','risk_input_policy','relation_identity','risk_score','absolute_cost_error','relative_length_distortion']
    with (args.output/'d1_risk_descriptive_summary.csv').open('w',newline='',encoding='utf-8') as handle:
        writer=csv.DictWriter(handle,fieldnames=fields); writer.writeheader(); writer.writerows({k:r.get(k) for k in fields} for r in all_rows)
    with (args.output/'d1_risk_correlation.csv').open('w',newline='',encoding='utf-8') as handle:
        writer=csv.DictWriter(handle,fieldnames=['partition','feature','spearman_absolute_cost_error','rows']); writer.writeheader()
        for partition,summary in reports.items():
            for feature,value in summary['correlations_spearman_absolute_cost_error'].items(): writer.writerow({'partition':partition,'feature':feature,'spearman_absolute_cost_error':value,'rows':summary['rows']})
    (args.output/'d1_risk_descriptive_summary.json').write_text(json.dumps(reports,indent=2,sort_keys=True)+'\n')
    try:
        import matplotlib.pyplot as plt
        for label,path in (('core',args.core),('extended',args.extended)):
            rows=read_rows(path,'CORE' if label=='core' else 'EXTENDED'); x=[r['risk_score'] for r in rows]; y=[r['absolute_cost_error'] for r in rows]; plt.figure(); plt.scatter(x,y,s=8); plt.xlabel('risk_score'); plt.ylabel('absolute unified-cost error'); plt.title(f'D1 {label} PILOT_DESCRIPTIVE_ANALYSIS'); plt.savefig(args.output/f'd1_{label}_risk_cost.png',dpi=140); plt.savefig(args.output/f'd1_{label}_risk_cost.svg'); plt.close()
    except Exception as exc:
        (args.output/'plot_status.txt').write_text('PLOT_NOT_AVAILABLE:'+str(exc)+'\n')
    print(json.dumps(reports,sort_keys=True))
if __name__=='__main__': main()
