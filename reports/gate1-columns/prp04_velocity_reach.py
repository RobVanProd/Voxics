"""Can a different velocity solve at the unchanged state reach quiet speeds?
Conditional momentum exclusion over actual voxel corners, not a new contact law."""
from collections import Counter
import json,sys
from pathlib import Path
import numpy as np
from fixed_runs import require,sha
from load_tap import G
from prp04_floor_read import vertices,scene
from prp04_tip_read import capture
from prp04_tip_tape import TOP

DT=1/240
def bound(M,x,loads):
    # Lower bound on kinetic energy after arbitrary vector impulses at just
    # these points. Conservation of angular momentum at one point, or
    # its projection onto a line through two points. No slip assumption.
    if len(loads)>2:return 0.
    if not loads:return .5*x@M@x
    r=loads[0]
    def twist(axis):
        return np.r_[np.cross(r,axis),axis]
    Z=np.column_stack([twist(a)for a in (np.eye(3) if len(loads)==1 else [loads[1]-r])])
    L=Z.T@M@x
    return .5*L@np.linalg.solve(Z.T@M@Z,L)

def independently(M,x,loads):
    # Full set of unconstrained impulses via minimum-norm fit in
    # kinetic coordinates. Distinct from the momentum certificate.
    W=np.linalg.cholesky(M)
    y=W.T@x
    if loads:
        B=np.column_stack([np.r_[e,np.cross(r,e)]for r in loads for e in np.eye(3)])
        A=np.linalg.solve(W,B)
        y-=A@np.linalg.lstsq(A,y,rcond=1.e-11)[0]
    return .5*(y@y)

def checks():
    M=np.eye(6)
    x=np.array([1.,0.,0.,0.,0.,0.])
    o=np.zeros(3)
    r=np.array([0.,1.,0.])
    s=np.array([1.,1.,0.])
    for pts,want in (([],.5),([o],0.),([r],.25),([r,s],0.),([r,r+[0,0,1]],.25)):
        require(abs(bound(M,x,pts)-want)<1.e-12 and abs(independently(M,x,pts)-want)<1.e-12,'pivot control')
    return True

def analyze(d,k):
    m,records=capture(d,k,'cov')
    f,scene0=scene(d,k,'cov',True)
    a,ordinary=scene(d,k,'cov',False)
    idx=TOP[k]
    def filtered(sc):return [r for r in sc.d['P']if int(r[3])==idx]
    same=filtered(scene0)==filtered(ordinary)
    require(same==(k in ('h6','h7')),'ordinary equivalence')
    h,xyz=scene0.raw[idx]
    raw,edges=vertices(xyz,h)
    lattice=np.rint(raw/h).astype(np.int64)
    require(np.max(np.abs(h*lattice-raw))<1.e-12,'lattice')
    dt=[]
    compact=dict(layout=k,body=idx,arm='C01',voxel_m=h,cells=xyz.tolist(),mass_kg=None,
            history=m['states'],ordinary_history=a['states'],same_poses=same,frames=[])

    for (t,s),samples in sorted(records.items()):
        if t<277:continue
        pose=scene0.poses[t,s,'B'][idx]
        pre,post=(np.asarray(samples[x][0],float)for x in ('B','V'))
        mass=pose.m
        require(pre[0]==post[0]==mass and np.array_equal(pre[2:5],pose.com)
            and np.array_equal(pre[5:8],pose.v+G)and np.array_equal(pre[8:11],pose.w),'registration')
        centers=pose.centers-pose.com
        C=mass/len(centers)*centers.T@centers
        I=(C.trace()+mass*h*h/6)*np.eye(3)-C
        require(np.max(np.abs(centers.mean(axis=0)))<1.e-12 and
            all(np.linalg.norm(I@p[8:11]-p[11:14])<1.e-10 for p in (pre,post)),'inertia')
        M=np.zeros((6,6))
        M[:3,:3]=mass*np.eye(3)
        M[3:,3:]=I
        x=pre[5:11]
        y=post[5:11]
        P=raw@pose.R.T+pose.t
        r=P-pose.com
        small,_,large=np.linalg.eigvalsh(I)
        require(small>0,'inertia sign')
        cap=.5*(mass+large*large/small)*.05**2
        velocity=.05+.05*large/small*np.linalg.norm(r[:,[0,2]],axis=1)
        actual=[]
        error=[]
        for row in samples.get('J',[]):
            require(row[0]=='0'and row[3]=='2','other support')
            local=np.array(row[7:10],float)
            i=np.linalg.norm(r-local,axis=1).argmin()
            require(np.linalg.norm(r[i]-local)<1.e-10 and abs(P[i,1]-float(row[2]))<1.e-10,'material')
            if float(row[10])>0:
                actual.append(i)
                error.append(abs((y[:3]+np.cross(y[3:],r[i]))[1]+max(0.,P[i,1])/DT))
        def solution(ids):
            pts=[r[i]for i in ids]
            if len(pts)>2:
                cells=lattice[ids]
                collinear=np.all(np.cross(cells[1]-cells[0],cells-cells[0])==0)
                basis=pts[:2] if collinear else pts
            else:
                basis=pts
            lo=bound(M,x,basis)
            least=independently(M,x,pts)
            require(abs(lo-least)<1.e-8,'lower bound verification')
            return (len(pts),float(lo),abs(float(lo-least)))
        if t<=300:
            if compact['mass_kg'] is None:compact['mass_kg']=mass
            require(mass==compact['mass_kg'],'fixed body')
            compact['frames'].append([t,s,pose.t.tolist(),pose.R.tolist(),pose.com.tolist(),
                x[:3].tolist(),x[3:].tolist(),pre[11:14].tolist()])
        scope={'recorded':solution(actual)}
        for name,tol in [('ideal',0.),('plus20',.02),('plus100',.1)]:
            scope[name]=solution(np.where(P[:,1]<=DT*(velocity+tol)+1.e-10)[0])
        for name,band in [('slop',.0015),('margin',.005),('wide',.025)]:
            scope[name]=solution(np.where(P[:,1]<=band+1.e-10)[0])
        dt.append(dict(t=t,s=s,cap=float(cap),maxgap=float(max(velocity+.02)*DT),scopes=scope,
                       error=float(max(error,default=0.)),K1=float(.5*y@M@y)))
    require(len(dt)==336,'time range')
    def stats(data):
        def high(key):
            z=max(data,key=lambda r:r[key]);return [z[key],z['t'],z['s']]
        out=dict(n=len(data),quiet_ceiling_J=high('cap'),largest_gap_upper_m=high('maxgap'),
                 largest_measured_residual_m_s=high('error'),largest_observed_energy_J=high('K1'))
        for name in data[0]['scopes']:
            def excluded(r):return r['scopes'][name][1]>r['cap']+1.e-7
            worst=min(data,key=lambda r:r['scopes'][name][1])
            out[name]=dict(corners=dict(Counter(z['scopes'][name][0]for z in data)),
                  max_abs_difference_J=max(z['scopes'][name][2]for z in data),
                  impossible=sum(excluded(r)for r in data),
                  final_substeps_impossible=sum(excluded(r)for r in data if r['s']==3),
                  minimum_J=[worst['scopes'][name][1],worst['t'],worst['s']])
        return out
    file=d/('pivot-'+k+'.json')
    file.write_text(json.dumps(compact,sort_keys=True,separators=(',',':'),allow_nan=False)+'\n')
    return dict(id=idx,packet=sha(file),poses=f,ordinary=a,ordinary_pose_equals_awake=same,velocity=m,
                through300=stats(dt[:96]),tail=stats(dt[96:]))


if __name__=='__main__':
    print(json.dumps(dict(unit_checks=checks(),cases={k:analyze(Path(sys.argv[1]).resolve(),k)for k in ('h6','h7','i5')}),
        indent=2,sort_keys=True,allow_nan=False))
