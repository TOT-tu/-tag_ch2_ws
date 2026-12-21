"""Audited odometry only. Do not project map-frame target labels into odom."""
import matplotlib as mpl
mpl.use('Agg')
import matplotlib.pyplot as plt
from analyze import tracks,get,D,np
mpl.rcParams.update({'font.family':'Noto Sans CJK JP','axes.unicode_minus':False})
fig,axs=plt.subplots(2,2,figsize=(10,8),gridspec_kw={'height_ratios':[1.48,1]},constrained_layout=True)
for row,b in enumerate(['B0-R2','C1-R2']):
    for col,m in enumerate('OJ'):
        ax=axs[row,col]
        ax.set_aspect('equal')
        ax.set_axisbelow(True)
        ax.grid(color='#dce3e8',linewidth=.7)
        for spine in ax.spines.values():spine.set_visible(False)
        stages=([1,8] if m=='O' else [1,6]) if not row else ([1,3] if m=='O' else [1,4])
        for v,p in zip(get(b,m),tracks[b,m]):
            i=v['step']
            color=['#58697a','#147678','#bf492f'][sum(i>k for k in stages)]
            ax.plot(*p.T,color=color,lw=2.4)
            if (b,m,i) in [('B0-R2','O',2),('B0-R2','O',3)]:continue
            k=len(p)//2
            if len(p)>5:ax.annotate('',p[k+2],p[k-2],arrowprops=dict(arrowstyle='-|>',lw=1.4,color=color))
            label='1–3' if (b,m,i)==('B0-R2','O',1) else str(i)
            ax.text(*p[-1],label,ha='center',va='center',color='white',fontsize=9,
                    bbox=dict(boxstyle='round,pad=0.24',fc=color,ec='white',lw=.6))
        ax.scatter(0,0,s=100,marker='*',color='#192936',zorder=5)
        ax.set_xlim((-3,11) if not row else (-1,16))
        ax.set_ylim((-1,14.5) if not row else (-4.5,5))
        ax.set_title(f'{b}   ·   {m} (4/4)',loc='left',weight='bold')
        ax.set_ylabel('odom y (m)');ax.set_xlabel('odom x (m)')
fig.suptitle('探索段实走轨迹    ★ 起点    数字为导航终态步号    灰 / 青 / 橙对应三个对账阶段',fontsize=14)
fig.savefig(D/'routes.png',dpi=165)
