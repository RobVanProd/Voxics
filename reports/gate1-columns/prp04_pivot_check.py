"""Recheck the last 24 ticks of the C01 rigid-pivot exclusion with stdlib only.
Uses raw material corners, a single angular-momentum component and conservative
Gershgorin inertia bounds. No solver, recorded contacts or NumPy required."""
from hashlib import sha256
from itertools import product
import json
from math import fsum
from pathlib import Path
import sys


def require(condition, what):
    if not condition:
        raise ValueError(str(what))


def add(a,b):
    return tuple(x+y for x,y in zip(a,b,strict=True))


def sub(a,b):
    return tuple(x-y for x,y in zip(a,b,strict=True))


def scale(a,b):
    return tuple(a*y for y in b)


def dot(a,b):
    return fsum(x*y for x,y in zip(a,b,strict=True))


def cross(a,b):
    x,y,z=a
    i,j,k=b
    return (y*k-z*j,z*i-x*k,x*j-y*i)


def mul(A,x):
    return tuple(dot(row,x) for row in A)


def sample(cells,points,m,h,frame):
    tick,substep,translation,R,com,v,w,L=frame
    for i,j in product(range(3),repeat=2):
        require(abs(dot(R[i],R[j])-(1. if i==j else 0.))<1.e-10,'rotation')
    require(dot(R[2],cross(R[0],R[1]))>0,'handedness')
    def world(q):
        return add(translation,mul(R,scale(h,q)))
    centers=[sub(world(add(c,(.5,.5,.5))),com)for c in cells]
    require(max(abs(fsum(x))for x in zip(*centers))<1.e-9,'mass center')
    def coefficient(i,j):
        return m/len(cells)*fsum((dot(x,x)+h*h/6 if i==j else 0.)-x[i]*x[j]for x in centers)
    I=[[coefficient(i,j) for j in range(3)]for i in range(3)]
    require(max(map(abs,sub(mul(I,w),L)))<1.e-9,'angular momentum')
    radius=[fsum(abs(y)for j,y in enumerate(row)if i!=j)for i,row in enumerate(I)]
    a=min(I[i][i]-radius[i]for i in range(3))
    b=max(I[i][i]+radius[i]for i in range(3))
    require(a>0,'positive inertia bound')
    cap=.5*(m+b*b/a)*.05**2
    selected=[q for q in points if world(q)[1]<=.0015+1.e-10]
    if not selected:
        return .5*(m*dot(v,v)+dot(L,w)),cap
    r=sub(world(selected[0]),com)
    angular=sub(L,cross(r,scale(m,v)))
    if len(selected)==1:
        # This projection need not be the strongest possible one.
        axis=angular
    else:
        direction=sub(selected[1],selected[0])
        if any(cross(direction,sub(q,selected[0]))!=(0,0,0)for q in selected[2:]):
            return 0.,cap
        axis=mul(R,direction)
    if dot(axis,axis)==0:return 0.,cap
    shift=cross(r,axis)
    projection=dot(axis,angular)
    lower=projection**2/(2*(dot(axis,mul(I,axis))+m*dot(shift,shift)))
    return lower,cap


def verify(root):
    records=json.loads((root/'reach.json').read_bytes())['cases']
    data={}
    for k in ('h6','h7','i5'):
        source=(root/('pivot-'+k+'.json')).read_bytes()
        case=records[k]
        require(sha256(source).hexdigest()==case['packet'],'wrong packet')
        packet=json.loads(source)
        require(packet['layout']==k and packet['body']==case['id']and
                packet['history']==case['velocity']['states']and
                packet['ordinary_history']==case['ordinary']['states']and
                packet['same_poses']==(k!='i5'),'case')
        frames=packet['frames']
        require([f[:2]for f in frames]==[[i,j]for i in range(277,301)for j in range(4)],'coverage')
        cells=packet['cells']
        require(cells and len(set(map(tuple,cells)))==len(cells),'duplicate cell')
        corners=sorted({add(p,b)for p in cells for b in product((0,1),repeat=3)})
        sample_set=[sample(cells,corners,packet['mass_kg'],packet['voxel_m'],f)for f in frames]
        excluded=[x>y+1.e-7 for x,y in sample_set]
        result=dict(least_lower_J=min(x for x,y in sample_set),largest_quiet_ceiling_J=max(y for x,y in sample_set),
                    impossible=sum(excluded),last_substep_impossible=sum(excluded[3::4]))
        require(result['impossible']==case['through300']['slop']['impossible']==(0 if k=='i5' else 96),
                'not reproduced')
        data[k]=result
    return data


if __name__=='__main__':
    root=Path(sys.argv[1])if len(sys.argv)>1 else Path('reports/prp04/coverage/c01')
    print(json.dumps(verify(root),indent=2,sort_keys=True))
