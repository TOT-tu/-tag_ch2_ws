from replay import *
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
plt.rcParams.update({'font.family':'DejaVu Sans','axes.spines.top':False,'axes.spines.right':False,
                     'axes.spines.left':False,'axes.spines.bottom':False,'text.color':'#173446'})
def draw():
    p=read('v638','pairs')
    f,axes=plt.subplots(1,3,figsize=(12,6),layout='constrained')
    for ax,col,title in zip(axes,['explore_m','total','still'],['Exploration distance (m)','Total time (s)','Stationary time (s)']):
        ax.axvline(0,color='#546373',lw=.8)
        scale=max(abs(float(x[col])) for x in p if x[col])
        for i,x in enumerate(p):
            y=i%12+(-.18 if i<12 else .18)
            color='#176981' if i<12 else '#bd562a'
            if x[col]:
                v=float(x[col])
                ax.barh(y,v,height=.31,color=color)
                ax.text(v+(.02 if v>=0 else -.02)*scale,y,f'{v:+.1f}',va='center',ha='left' if v>=0 else 'right',fontsize=8)
            else:ax.text(scale*.02,y,'timeout' if x['status']=='TIME_LIMIT_REACHED' else 'budget',va='center',color=color,fontsize=8)
        ax.axhline(5.5,color='#b0bdc6',lw=.9)
        ax.set_yticks(range(12),[x['block'] for x in p[:12]])
        ax.set_xlim(min(float(x[col]) for x in p if x[col])-.28*scale,1.3*scale)
        ax.set_title(title,weight='bold')
        ax.invert_yaxis()
        ax.tick_params(length=0)
    f.suptitle('Matched blocks   |   J minus O (blue, upper)     P minus O (orange, lower)',fontsize=15)
    f.savefig(D/'blocks.png',dpi=160)
if __name__=='__main__':draw()
