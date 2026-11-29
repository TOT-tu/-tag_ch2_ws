#!/usr/bin/env python3
"""Build a conservative medium-M planning list from the tracked inventory."""
import argparse,csv
from pathlib import Path

def main():
 p=argparse.ArgumentParser();p.add_argument('--inventory',type=Path,required=True);p.add_argument('--output',type=Path,required=True);a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True)
 rows=list(csv.DictReader(a.inventory.open(newline='',encoding='utf-8'))); selected=[]
 for r in rows:
  try:m=int(r['M'])
  except (KeyError,ValueError):continue
  if 4<=m<=8:
   selected.append({'case_id':r['case_id'],'episode_id':r['episode_group'],'problem_id':r['problem_id'],'M':m,'K':r['K'],'legal_directed_relations':r['relation_count'],'existing_finite_reference_count':'NOT_VERIFIED','trusted_no_valid_path_count':'NOT_VERIFIED','missing_reference_count':'NOT_VERIFIED','source_status':r['source_status'],'selection_status':'CANDIDATE_REQUIRES_REFERENCE_REVIEW' if r['source_status']=='PASS' else 'EXCLUDED_UNVERIFIED_SOURCE'})
 fields=['case_id','episode_id','problem_id','M','K','legal_directed_relations','existing_finite_reference_count','trusted_no_valid_path_count','missing_reference_count','source_status','selection_status']
 for name in ('medium_problem_inventory.csv','reference_query_supplement_plan.csv'):
  with (a.output/name).open('w',newline='',encoding='utf-8') as h:w=csv.DictWriter(h,fieldnames=fields);w.writeheader();w.writerows(selected)
 print('candidates',len(selected))
if __name__=='__main__':main()
