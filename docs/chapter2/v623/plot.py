from review import *
import matplotlib
matplotlib.use('Agg')
import numpy as np, gzip,hashlib
from matplotlib import pyplot as plt
from matplotlib import font_manager as fm
import subprocess
font=subprocess.check_output(['fc-match','-f','%{file}','Noto Sans CJK SC'],text=True);fm.fontManager.addfont(font)
plt.rcParams.update({'font.family':fm.FontProperties(fname=font).get_name(),'axes.unicode_minus':False})
fig,axes=plt.subplots(1,2,figsize=(12,5.5),facecolor='white')
for j,(ax,stamp) in enumerate(zip(axes,[73350000000,107000000000])):
 f=root/'snapshots'/str(stamp)
 m=read(f.with_suffix('.json')); data=gzip.decompress(f.with_suffix('.gz').read_bytes())
 assert hashlib.sha256(data).hexdigest()==m['data_sha256']
 a=np.frombuffer(data,dtype='int8').reshape(m['height'],m['width']);x,y=m['origin_position_xyz'][:2];r=m['resolution_m']
 from matplotlib.colors import ListedColormap
 ax.imshow(np.where(a<0,0,np.where(a>50,2,1)),origin='lower',extent=(x,x+r*m['width'],y,y+r*m['height']),cmap=ListedColormap(['#e3e9ee','#ffffff','#485667']),interpolation='nearest')
 ax.set(xlim=(-3,10),ylim=(5.6,14));ax.set_xlabel('map  /  m');ax.spines[:].set_visible(False)
 ax.set_title(['D14   |   近处的 A 未入选，先去 C','D18   |   已到右侧，再选左上方 A′'][j],loc='left',fontsize=14,pad=14)
 def mark(pt,col,tag,offset):
  ax.scatter(*pt,s=95,c=col,edgecolors='white',linewidths=1.4,zorder=4)
  ax.annotate(tag,pt,xytext=offset,textcoords='offset points',color=col,fontsize=11,weight='bold',bbox=dict(facecolor='white',edgecolor='none',pad=1,alpha=.9))
 orange='#b84116';teal='#00736c';navy='#1f3c6e'
 if not j:
  mark(xy(pool(14)['robot_position']),navy,'机器人',(-20,-22))
  for c in pool(14)['valid_candidates'][:4]:
   k=c['pooled_candidate_id'];mark(goal(c),orange if k==1 else teal,'ABCD'[k-1]+('  2.42 m' if k==1 else ''),[(7,5),(-18,7),(7,-13),(8,6)][k-1])
 else:
  for i in range(14,19):
   pos=xy(pool(i)['robot_position']);mark(pos,navy,'D'+str(i),[(5,5),(6,-15),(6,-14),(-23,9),(-6,9)][i-14])
  mark(tuple(area[-1][1:3]),orange,'A′',(7,6))
  mark(xy(pool(19)['robot_position']),teal,'D19',(6,6))
fig.subplots_adjust(left=.04,right=.99,top=.9,bottom=.18,wspace=.1)
fig.text(.04,.085,'左图标注直线距离。右图蓝点为各次决策时机器人位置，绿点为折返后的下一次决策位置。',fontsize=11)
fig.text(.04,.035,'底图为 73.35 s 和 107.00 s 的相邻 SLAM 快照，灰区未知。点位来自决策记录，未绘制推测路径。',fontsize=10,color='#536474')
fig.savefig('V623-map.png',dpi=150)
fig.savefig('small.png',dpi=64)
