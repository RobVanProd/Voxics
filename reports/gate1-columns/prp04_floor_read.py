"""C7 independent support-envelope test. Not a solver; never synthesizes a contact.
The envelope contains every occupied material point at/below a specified
height. Support outside that envelope is disallowed only in the diagnostic."""
from argparse import ArgumentParser
from collections import Counter
from itertools import product
from pathlib import Path
from math import hypot
import json,resource
import numpy as np
from prp04_shapes import Scene,read
from prp04_live import collect
from prp04_tip_read import capture
from prp04_tip_tape import TOP
from load_tap import MU,G
from fixed_runs import sha,require

LIMITS=(0.,.0015,.005,.025)

def vertices(cells,h):
    # Every occupied cube contributes all 12 edges. Clipping one plane
    # introduces vertices only where that plane crosses these edges.
    ids={}
    edges=set()
    for cell in cells:
        for bits in product((0,1),repeat=3):
            p=tuple(int(a+b) for a,b in zip(cell,bits))
            i=ids.setdefault(p,len(ids))
            for axis,b in enumerate(bits):
                if b:continue
                q=tuple(x+int(k==axis)for k,x in enumerate(p))
                j=ids.setdefault(q,len(ids))
                edges.add((i,j))
    return np.array(list(ids),dtype=float)*h,np.array(sorted(edges),dtype=int).T

def clip(v,edges,eps):
    flag=v[:,1]<=eps
    if not np.any(flag):return np.empty((0,3))
    i,j=edges
    cut=flag[i]!=flag[j]
    a,b=v[i[cut]],v[j[cut]]
    points=a+(b-a)*((eps-a[:,1])/(b[:,1]-a[:,1]))[:,None]
    return np.concatenate([v[flag],points])

def cross(a,b,c):
    return (b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0])

def lower(ps):
    h=[]
    for q in ps:
        while len(h)>1 and cross(h[-2],h[-1],q)<=0:h.pop()
        h.append(q)
    return h

def assess(points,com):
    if not len(points):return 'E',None
    xz=(points-com)[:,[0,2]]
    seq=sorted(set(map(tuple,xz)))
    h=lower(seq)[:-1]+lower(reversed(seq))[:-1] if len(seq)>1 else seq
    center=(0.,0.)
    # Projection strictly in the hull: a vertical distribution exists.
    sides=list(zip(h,h[1:]+h[:1]))
    if len(h)>=3 and all(cross(a,b,center)>1.e-13 for a,b in sides):return 'P',None
    r=MU*(max(points[:,1])-min(points[:,1]))*.5
    # Search separating directions in 2D; verify against ALL clipped vertices.
    best=-float('inf')
    for (x,z),(a,b)in sides:
        dx,dz=a-x,b-z
        den=dx*dx+dz*dz
        t=max(0.,min(1.,-(x*dx+z*dz)/den))if den else 0.
        vx,vz=x+t*dx,z+t*dz
        norm=hypot(vx,vz)
        if norm<1.e-15:continue
        n=np.array([vx/norm,vz/norm])
        best=max(best,float(np.min(xz@n))-r)
    if best>1.e-9:return 'X',best
    return '?',None

def controls():
    cube,edges=vertices([[0,0,0]],.1)
    require(len(cube)==8 and len(edges[0])==12,'cube')
    for h,expected in ((-.01,'E'),(.05,'P'),(.15,'P')):
        actual=assess(clip(cube,edges,h),np.array([.05,.05,.05]))[0]
        require(actual==expected,'interior')
    c=clip(cube,edges,.05)
    require(len(c)==8 and abs(float(np.max(c[:,1]))-.05)<1.e-14,'height')
    code,sep=assess(c,np.array([.14,.05,.05]))
    require(code=='X'and abs(sep-(.04-.05*.7*.5))<1.e-12,'lever')
    require(assess(c,np.array([.11,.05,.05]))[0]=='?','friction allowance')
    return dict(interior=True,air=True,clipped_height=True,dual_m=sep,insufficient_margin=True)

def scene(d,k,mode,awake):
    r,h=collect(d,k,4,mode,awake,True,run=False)
    path=d/'floor'/(r['label']+'.csv')
    meta=json.loads(path.with_suffix('.json').read_bytes())
    require(sha(path)==meta['file']and sha(d/'floor'/'observe')==meta['binary']and
            r['states']==meta['states']and TOP[k]==meta['target'],'tape')
    tape=read(path)
    require([x[0]for x in tape['I']]+[x[1]for x in tape['H']]==h,'history')
    s=Scene(tape)
    require(s.ids==[TOP[k]-36,TOP[k]]and len(s.poses)==640,'scope')
    return meta,s

def case(d,k,mode):
    c,t=scene(d,k,mode,True)
    s,u=scene(d,k,mode,False)
    _,tap=capture(d,k,mode)
    tip=TOP[k]
    a=[x for x in t.d['P']if int(x[3])==tip]
    b=[x for x in u.d['P']if int(x[3])==tip]
    require(len(a)==len(b)==640 and t.d['V']==u.d['V'],'motion identities')
    drift=next(([int(x[0]),int(x[1])]for x,y in zip(a,b)if x!=y),None)
    h,xyz=t.raw[tip]
    require(h==.1,'voxel unit')
    v,edges=vertices(xyz,h)
    report={}
    side=Counter()
    for tick in range(277,361):
        for sub in range(4):
            frame=tap[tick,sub]
            body=t.poses[tick,sub,'B'][tip]
            dat=np.array(frame['B'][0],dtype=float)
            require(np.array_equal(dat[2:5],body.com) and np.array_equal(dat[5:8],body.v+G)
                    and np.array_equal(dat[8:11],body.w),'independent registration')
            # The prior i5 trajectory has an additional dynamic contact.
            # Keep it as a positive contamination control; do not interpret
            # a floor-only impossibility certificate for this extra arm.
            for tag in ('U','J'):
                for row in frame.get(tag,()):
                    if row[0]!='0':
                        side[tag+':'+row[0]]+=1
                        if float(row[10])>0:side['positive:'+row[0]]+=1
                        continue
                    require(row[3]=='2'and np.array_equal(np.array(row[4:7],float),[0.,1.,0.]),'tilted floor')
                    require(abs(float(row[2])-(body.com[1]+float(row[8])))<1.e-10,'row height')
            points=v@body.R.T+body.t
            for eps in LIMITS:
                code,separation=assess(clip(points,edges,eps),body.com)
                report.setdefault(eps,[]).append((code,separation,tick,sub))
    if mode=='cov':
        require(not side,'other dynamic counterparty')
    else:
        require(k=='i5' and side['J:177']>0,'missed non-floor control')
    levels={}
    for eps,runs in report.items():
        evidence=[(d,t,s)for status,d,t,s in runs if status=='X']
        summary={name:dict(Counter(q[0]for q in vals))for name,vals in
                 [('277_300',runs[:96]),('301_360',runs[96:]),('all',runs)]}
        levels[str(eps)]=dict(summary=summary,codes=''.join(x[0]for x in runs),
                          min_margin_m=min(evidence,default=None),max_margin_m=max(evidence,default=None))
    # Do not infer ordinary support from a no-sleep pose on a divergent path.
    # Recompute directly on every ordinary start. No claim about actual row use.
    original={}
    for eps in LIMITS:
        result=[]
        for tick in range(277,361):
            for sub in range(4):
                body=u.poses[tick,sub,'B'][tip]
                points=v@body.R.T+body.t
                code,gap=assess(clip(points,edges,eps),body.com)
                result.append(code)
        original[str(eps)]=dict(through300=dict(Counter(result[:96])),tail=dict(Counter(result[96:])),
                                codes=''.join(result))
        require(drift is not None or ''.join(result)==levels[str(eps)]['codes'],'matched pose disagreement')
    return dict(awake=c,ordinary=s,first_ordinary_pose_difference=drift,occupied_voxels=len(xyz),
                ordinary_geometry=original,side_rows_no_sleep=dict(side),
                unique_corners=len(v),unique_edges=len(edges[0]),levels=levels)

if __name__=='__main__':
    p=ArgumentParser(description=__doc__)
    p.add_argument('folder',type=Path)
    p.add_argument('keys',nargs='+',choices=['h6','h7','i5','i5-A'])
    args=p.parse_args()
    z=resource.getrusage(resource.RUSAGE_SELF)
    result=dict(controls=controls(),window='277..360, 4 substeps each, discovery',
                cases={k:case(args.folder.resolve(),k.split('-')[0],'rub'if '-' in k else 'cov')for k in args.keys})
    q=resource.getrusage(resource.RUSAGE_SELF)
    result['cpu_s']=q.ru_utime+q.ru_stime-z.ru_utime-z.ru_stime
    print(json.dumps(result,sort_keys=True,allow_nan=False,separators=(',',':')))
