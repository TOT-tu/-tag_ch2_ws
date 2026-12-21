from compare import *
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.patches import Patch
plt.rcParams.update({'font.family':'DejaVu Sans','axes.spines.top':False,'axes.spines.right':False,
                     'axes.spines.left':False,'axes.spines.bottom':False,'text.color':'#163248'})
colors=['#136b80','#d0a22b','#bb5036','#9e7abc','#888888','#3b956b']
f,ax=plt.subplots(figsize=(11,6),layout='constrained')
t=sorted(read('timing'),key=lambda x:float(x['total']))
ax.axvline(0,color='#304657',lw=1)
for i,x in enumerate(t):
    left=[0,0]
    for k,c in zip('move turn still_active still_gap unknown ret'.split(),colors):
        v=num(x,k)
        ax.barh(i,v,.5,left=left[v>0],color=c)
        left[v>0]+=v
    ax.scatter(num(x,'total'),i,color='#162a38',marker='D',zorder=4,s=28)
    ax.text(39,i,'+'+x['total']+' s',va='center')
ax.set_yticks(range(len(t)),[x['block'] for x in t])
ax.set_xlim(-15,48)
ax.set_title('J minus O   |   Simulation time by activity (s)   •   Diamonds mark the net difference',pad=17)
ax.legend(handles=[Patch(color=c,label=l) for c,l in zip(colors,['Travel','Low-speed turn','Still / active','Still / gap','Unknown','Return'])],
          ncol=6,loc='upper center',bbox_to_anchor=(.5,-.05),frameon=False)
f.savefig(out/'time.png',dpi=155)
d=read('deviations')
f,axs=plt.subplots(1,2,figsize=(12,7),layout='constrained')
for ax,m in zip(axs,'JD'):
    group=[x for x in d if x['method']==m]
    for i,x in enumerate(group):
        v=num(x,'delta_first_m')
        ax.barh(i,v,.58,color=colors[0] if v<0 else colors[2])
        a=x['local_angle_deg']
        ax.text(5.85,i,(f'{float(a):.0f}°' if a else 'n/a'),va='center',color='#a0311c' if a and float(a)>=120 else '#314759')
    ax.axvline(0,color='#304657',lw=1)
    ax.set_yticks(range(len(group)),[x['id']+' / '+x['decision']+(' *' if x['direction']=='1' else '') for x in group],fontsize=9)
    ax.set_xlim(-4,7.25)
    ax.invert_yaxis()
    ax.set_title(m+'  |  Episode / decision',weight='bold')
    ax.set_xlabel('First-leg planned length minus DP first leg (m)')
f.suptitle('Selected departures from DP   |   Right column: observed turn   |   * below max distance advantage',fontsize=14)
f.savefig(out/'choices.png',dpi=150)
