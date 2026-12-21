"""Read-only reconstruction of the extra P decision rounds from original artifacts."""
import csv, json, re, statistics as st
from collections import Counter
from pathlib import Path
from scripts.e2.formal_slot import row_for

OUT=Path(__file__).resolve().parent
def load(folder,name):
    with (OUT.parent/folder/(name+'.csv')).open() as f:return list(csv.DictReader(f))

def audit():
    result=[]; sync=[]
    runs=[x for x in load('v638','pairs') if x['pair']=='P-O' and x['status']=='SUCCESS']
    assert len(runs)==9
    for pair in runs:
        n=pair['method_id']
        plan=row_for(int(n)-635000)
        assert plan['method']=='P' and plan['block_id']==pair['block']
        p=Path(plan['evidence_path'])/'episode'
        log=(p/'frontier_explorer.log').read_text()
        online=(p/'tag_ch2_online.log').read_text()
        events=re.findall(r'\[(\d+\.\d+)\] .*?TAG_CH2 (decision requested;.*|DECISION_ACCEPTED .*|decision cancelled: .*)',log)
        decisions=json.loads((p/'decision_navigation_closure_summary.json').read_text())['decisions']
        assert len(events)==2*len(decisions)
        for j,item in enumerate(decisions):
            k=item['decision_id']
            ts,begin=events[2*j]
            te,end=events[2*j+1]
            assert k==j+1 and begin.startswith('decision requested;') and float(te)>=float(ts)
            stamps=re.findall(fr'MATRIX_START decision={k} batch=(\d+) state=(\w+) request_us=(\d+) wait_us=(\d+)',online)
            state='NO_WAIT_LOG'; ms=None
            if stamps:
                assert stamps[0][1]=='WAIT' and stamps[-1][1] in ('ALIGNED','EXPIRED')
                assert len({v[0] for v in stamps})==1
                state=stamps[-1][1]
                ms=int(stamps[-1][3])/1000
            sync.append(dict(id=n,decision=k,dispatched=int(bool(item['navigate_goal_uuid'])),state=state,wait_ms=ms))
            if item['navigate_goal_uuid']:
                assert end.startswith('DECISION_ACCEPTED ') and f'decision={k} ' in end
                continue
            assert end.startswith('decision cancelled:') and j+1<len(decisions)
            raw=json.loads((p/f'decision_{k}.json').read_text())
            d=json.loads((p/f'decision_{k}_traces.json').read_text())
            assert k==d['decision_id']==raw['decision_id'] and raw['query_cleanup_confirmed']
            assert d['submitted_q']==raw['submitted_queries'] and not d['submission_uncertain_query_count']
            extra=dict(id=n,block=pair['block'],decision=k,submitted=d['submitted_q'],
                       discarded=d['discarded_query_count'],round_ms=round((float(te)-float(ts))*1000,3),
                       next_ms=round((float(events[2*j+2][0])-float(te))*1000,3),
                       diagnostics_truncated=int(d['currency_diagnostics_truncated']))
            extra.update(input_sync=state,sync_ms=ms)
            if 'MAP_REBUILD_REQUIRED' in end:
                assert raw['reason'] in end and d['submitted_q']==d['discarded_query_count']
                first=next(z for z in d['currency_diagnostics'] if z['geometry_incompatible'])
                extra.update(cause=first['event'],offset_ns=first['steady_offset_from_freeze_ns'],
                             changes='+'.join(first['reasons']))
                for layer in ('occupancy','cost'):
                    a,b=[first[f'{prefix}_{layer}_geometry'] for prefix in ('frozen','current')]
                    extra[layer]='+'.join(k for k in a if a[k]!=b[k])
                assert extra['occupancy'] or extra['cost']
            else:
                assert 'TAG_CH2_SELECTED_FRONTIER_BLOCKED' in end
                (veto,layer),=re.findall(fr'phase=selected decision={k} .*?cost=(\d+) result=Current frontier target is blocked in (local|global) costmap',log)
                assert int(veto)>=65 and d['core_selected']
                extra.update(cause=layer.upper()+'_VETO',veto_cost=veto)
            result.append(extra)
    assert len(result)==32 and len(sync)==118
    with (OUT/'sync.csv').open('w') as f:
        w=csv.DictWriter(f,fieldnames=list(sync[0]),lineterminator='\n')
        w.writeheader();w.writerows(sync)
    print(Counter((x['dispatched'],x['state']) for x in sync))
    for flag in [0,1]:
        print(flag,sum(x['wait_ms'] or 0 for x in sync if x['dispatched']==flag))
    with (OUT/'requests.csv').open('w') as f:
        w=csv.DictWriter(f,fieldnames=list(dict.fromkeys(k for z in result for k in z)),lineterminator='\n')
        w.writeheader();w.writerows(result)
    for k in dict.fromkeys(z['cause'] for z in result):
        sub=[z for z in result if z['cause']==k]
        print(k,len(sub),[round(sum(z[t] for z in sub),3) for t in ('submitted','discarded','round_ms','next_ms')])
    print('next ms',st.median(z['next_ms'] for z in result),Counter((bool(z.get('occupancy')),bool(z.get('cost'))) for z in result))
if __name__=='__main__':audit()
