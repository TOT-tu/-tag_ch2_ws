"""Plot paired differences and two full blocks of odometry without exporting raw samples."""
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from motion import positions, runs, OUT, csv
plt.rcParams.update({'font.family':'DejaVu Sans','axes.spines.top':False,'axes.spines.right':False,
                     'axes.spines.left':False,'axes.spines.bottom':False,'text.color':'#163248'})
rows=list(csv.DictReader((OUT/'pairs.csv').open()))
fig,axes=plt.subplots(1,3,figsize=(12,6),layout='constrained')
for ax,pair,col,label in zip(axes,['J-P','J-O','J-O'],['explore_distance_m']*2+['total_time_s'],
                              ['Exploration (m)']*2+['Full episode (s)']):
    sub=sorted([r for r in rows if r['pair']==pair],key=lambda r:r['block'])
    assert len(sub)==12
    scale=max(abs(float(r[col])) for r in sub if r[col])
    ax.axvline(0,color='#91a4b0',lw=1)
    for i,r in enumerate(sub):
        if not r[col]:
            ax.text(.04*scale,i,'no pair',va='center',color='#677886')
            continue
        v=float(r[col])
        ax.barh(i,v,.55,color='#0b8080' if v<0 else '#c35327')
        ax.text(v+(.04 if v>=0 else -.04)*scale,i,f'{v:+.2f}',va='center',ha='left' if v>=0 else 'right')
    ax.set_yticks(range(12),[r['block'] for r in sub])
    ax.set_xlim(-1.25*scale if pair=='J-P' else (-1.25*scale if col.endswith('_m') else -6),1.55*scale)
    ax.invert_yaxis()
    ax.set_title(pair+'   /   '+label,weight='bold',pad=14)
    ax.tick_params(length=0)
fig.suptitle('Within-block differences   |   Positive values mean J travelled farther or took longer',fontsize=15)
fig.savefig(OUT/'paired.png',dpi=155)
fig,axes=plt.subplots(2,5,figsize=(14,7),layout='constrained')
for axs,block in zip(axes,['B0-R1','C2-R1']):
    data=[v for v in positions if v['block']==block]
    for ax,m in zip(axs,'OPADJ'):
        row,=[v for v in runs if v['block']==block and v['method']==m]
        line=[v for v in data if v['method']==m]
        for phase,color in [('explore','#0c797d'),('return','#c25327')]:
            seg=[v for v in line if v['phase']==phase]
            ax.plot([v['x'] for v in seg],[v['y'] for v in seg],color=color,lw=1.6)
        ax.scatter([line[0]['x']],[line[0]['y']],color='#13293a',s=24,zorder=4)
        for dim,setlim in [('x',ax.set_xlim),('y',ax.set_ylim)]:
            z=[v[dim] for v in data]
            setlim(min(z)-.6,max(z)+.6)
        ax.set_aspect('equal')
        ax.set_title(m+'  '+row['id']+('  / budget' if row['status']!='SUCCESS' else ''),weight='bold',fontsize=11)
        ax.grid(color='#dde6ea',lw=.6)
        ax.tick_params(length=0,labelsize=8)
    axs[0].set_ylabel(block+'   /   y (m)')
fig.suptitle('Odometry (m)   |   Start in black, exploration in teal, return in orange',fontsize=16)
fig.savefig(OUT/'tracks.png',dpi=155)
ds=list(csv.DictReader((OUT/'decisions.csv').open()))
solved=[r for r in ds if r['changed']]
fig,axs=plt.subplots(1,3,figsize=(13,4),layout='constrained')
for i,m in enumerate('PADJ'):
    s=[r for r in solved if r['method']==m]
    vals=sorted(100*float(r['excess'])/float(r['min_cost']) for r in s if float(r['min_cost'])>0)
    axs[0].scatter(vals,[i]*len(vals),s=18,alpha=.65,color='#0b8080')
axs[0].set_yticks(range(4),list('PADJ'))
axs[0].set_xlim(-.5,10.6)
axs[0].axvline(10,ls='--',color='#c35327')
axs[0].set_title('Excess over positive minimum (%)')
j=[r for r in solved if r['method']=='J']
counts=[sum(int(r['band'])==1 for r in j),sum(int(r['band'])>1 and r['direction_flip']=='0' for r in j),sum(r['direction_flip']=='1' for r in j)]
for ax,labels,nums,title in [(axs[1],['Single','Multi\nDA max*','Multi\nbelow DA*'],counts,'J selection   /   *within 0.0003 m'),
        (axs[2],['1','2','3'],[sum(r['enum_k']==str(k) for r in solved) for k in range(1,4)],'Solved horizon   /   all methods with DP logs')]:
    ax.bar_label(ax.bar(labels,nums,color=['#517491','#0b8080','#c35327']))
    ax.set_title(title,fontsize=11)
    ax.set_ylim(0,max(nums)*1.15)
fig.savefig(OUT/'mechanism.png',dpi=150)
