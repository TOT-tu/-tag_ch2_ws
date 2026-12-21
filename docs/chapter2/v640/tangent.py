"""Offline design reference only. Caller validates map frame and both query endpoints."""
import math

def tangent(path,length=.75):
    if not path or any(not math.isfinite(x) for p in path for x in p):return None
    left=length
    end=path[0]
    for a,b in zip(path,path[1:]):
        step=math.dist(a,b)
        if step==0:continue
        f=min(1,left/step)
        end=tuple(x+f*(y-x) for x,y in zip(a,b))
        left-=step
        if left<=0:break
    if math.dist(end,path[0])<.30:return None
    return math.atan2(end[1]-path[0][1],end[0]-path[0][0])

def guard(band,angles,heading):
    if heading is None or any(angles.get(i) is None for i in band):return band
    return [i for i in band if math.cos(angles[i]-heading)>=-.5-1e-12] or band

if __name__=='__main__':
    assert __debug__
    p=[(0,0),(0,0),(.5,0),(.5,1)]
    assert tangent(p,.5)==0
    assert abs(tangent(p)-math.atan2(.25,.5))<1e-10
    assert abs(tangent(p,1)-math.pi/4)<1e-10
    assert tangent([(0,0),(0,.4)])==math.pi/2
    for p in ([],[(0,0)],[(0,0),(.1,0)],[(0,0),(.4,0),(0,0)],[(0,0),(math.nan,0)]):
        assert tangent(p) is None
    b=[1,2]
    assert guard(b,{1:math.pi,2:math.radians(120)},0)==[2]
    assert guard(b,{1:math.pi,2:-math.pi},0)==b
    assert guard(b,{1:math.pi},0)==b
    assert guard(b,{1:math.pi,2:0},None)==b
    assert guard(b,{1:math.pi,2:0},-math.pi)==[1]
    print('PASS synthetic arc interpolation, invalid input and in-band fallback')
