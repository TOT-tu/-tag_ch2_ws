from review import *

def read(name):
    with (out/f'{name}.csv').open() as f:
        return list(csv.DictReader(f))
def num(x,k):return float(x[k])
def add(rs,k):return sum(num(x,k) for x in rs)
def contrast(a,b,k):return num(a,k)-num(b,k)
def indexed(rs):return {(x['block'],x['method']):x for x in rs}

def compare():
    episodes=read('episodes')
    e=indexed(episodes)
    traj=defaultdict(list)
    for g in read('dispatch'):traj[g['id']].append(g)
    d=read('deviations')
    ds=rows('decisions')
    for m in 'JD':
        assert {(x['id'],x['decision']) for x in ds if x['method']==m and
            (x['changed']=='1' or x['direction_flip']=='1')}=={(x['id'],x['decision']) for x in d if x['method']==m}
    failures=[]; timing=[]; paired=[]
    for r in episodes:
        b=r['block']; o=e[b,'O']
        run=traj[r['id']]
        if r['status'] in ('GLOBAL_BUDGET','TIME_LIMIT_REACHED'):
            hits=[(x,y) for x,y in zip(run,run[1:]) if x['no_progress']=='1' and num(x,'next_delta')<=.05]
            last=run[-1]; og=traj[o['id']]
            np=[x for x in run if x['no_progress']=='1']
            assert all(x['terminal']=='5' and x['above_min']=='0' for x in np)
            assert all(x['decision']!=y['decision'] for x,y in hits)
            rep=[y for x,y in hits]
            failures.append(dict(id=r['id'],block=b,method=r['method'],O=o['id'],O_goals=o['goals'],O_longest=o['longest_5cm'],
                nearest_O_m=min(math.dist(xy(last),xy(y)) for y in og),x=last['x'],y=last['y'],np=len(np),
                eligible_next=r['after_np'],same=len(hits),same_grid_stamp=sum(x['grid_ns']==y['grid_ns'] for x,y in hits),
                same_source=sum(x['source']==y['source'] for x,y in hits),band1=sum(x['band']=='1' for x in np),
                queries=r['queries'],repeat_q=add(rep,'queries'),repeat_m=add(rep,'actual_m'),
                repeat_s=sum(num(x,'end')-num(x,'start') for x in rep),
                repeat_still=sum(num(x,'actual_m')<.05 for x in rep),
                repeat_gap_median=st.median(num(y,'start')-num(x,'end') for x,y in hits)))
        if r['method']!='J' or r['status']!='SUCCESS':continue
        row=dict(block=b,J=r['id'],O=o['id'],J_map=r['return_map'],O_map=o['return_map'],J_ret=r['ret'],O_ret=o['ret'],
                 J_queries=r['queries'],J_wall=r['request_wall'],J_retries=r['retries'])
        for k in 'move turn still_active still_gap unknown ret total move2 move10 return_map endpoint ret_m explore_s explore_m'.split():
            row[k]=contrast(r,o,k)
        row['pause']=sum(row[k] for k in ['turn','still_active','still_gap'])
        assert abs(row['move']+row['pause']+row['unknown']+row['ret']-row['total'])<1e-5
        timing.append(row)
        for m in 'PD':
            other=e[b,m]
            if other['status']!='SUCCESS':continue
            extras=[x for x in d if x['id']==r['id'] and x['above_min']=='1']
            z=traj[other['id']]
            # Only compare successive goals from the start, never match decision numbers across runs.
            pre=0
            for x,y in zip(run,z):
                if math.dist(xy(x),xy(y))>.2:break
                pre+=1
            paired.append(dict(block=b,control=m,J=r['id'],other=other['id'],delta_m=contrast(r,other,'explore_m'),
                delta_s=contrast(r,other,'explore_s'),delta_goals=len(run)-len(z),J_deviations=len(extras),
                common_prefix=pre,first_deviation=min([int(x['dispatch']) for x in extras],default=None),
                other_deviations=sum(x['above_min']=='1' for x in z)))
    save('failures',failures);save('timing',timing);save('internal',paired)
    for scope,vals in [('mean',timing),('central',sorted(timing,key=lambda x:x['total'])[4:6])]:
        print(scope,{k:round(st.mean(num(x,k) for x in vals),4) for k in 'move turn still_active still_gap unknown pause ret total move2 move10 J_wall'.split()})
    for m in 'JD':
        s=[x for x in d if x['method']==m and x['above_min']=='1']
        print(m,len(s),sum(num(x,'delta_first_m')<0 for x in s),sum(bool(x['local_angle_deg']) for x in s),
              sum(float(x['local_angle_deg'] or 0)>=120 for x in s),st.median(num(x,'arc_minus_chord') for x in s),
              st.median(num(x,'extra_pct') for x in s),sum(x['terminal']=='5' for x in s))
if __name__=='__main__':compare()
