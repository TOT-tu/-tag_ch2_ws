"""Check commanded velocities during each same-goal retry, excluding half a second at both ends."""
from compare import *

def active(t):
    return math.hypot(t['linear_x'],t['linear_y'])>=.02 or abs(t['angular_z'])>=.1

def main():
    rs=[]
    for f in read('failures'):
        p=Path(row_for(int(f['id'])-635000)['evidence_path'])/'episode'
        seq=[x for x in read('dispatch') if x['id']==f['id']]
        sel=[b for a,b in zip(seq,seq[1:]) if a['no_progress']=='1' and num(a,'next_delta')<=.05]
        assert len(sel)==int(f['same'])
        for x in sel:
            x['seconds']=num(x,'end')-num(x,'start')
        for name in ['upstream','collision_input','collision_output']:
            vel=[(y['latest_clock_ns']/1e9,active(y['payload'])) for y in records(p/'nav_diagnostic'/f'velocity_{name}.jsonl') if y['record_validity']=='VALID' and y['latest_clock_ns']]
            for x in sel:
                a,b=num(x,'start')+.5,num(x,'end')-.5
                vals=[v for t,v in vel if a<t<b]
                x[name+'_n']=len(vals)
                x[name+'_active']=sum(vals)
        for x in sel:
            rs.append({k:v for k,v in x.items() if k in ['id','dispatch','decision','actual_m','seconds'] or k.endswith(('_n','_active'))})
        print(f['id'],[(k,add(sel,k)) for k in rs[-1] if k.endswith(('_n','_active'))],min(x['seconds'] for x in sel))
    save('velocity',rs)
if __name__=='__main__':main()
