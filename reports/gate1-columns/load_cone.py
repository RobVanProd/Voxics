#!/usr/bin/env python3
"""Closed-point support cones at R4B discovery. Detached certificates only; no response changes."""
import argparse
from collections import Counter
import json
from pathlib import Path

import numpy as np
from scipy.optimize import linprog
from scipy.sparse import csr_matrix

from load_tap import MU,G,TICKS,TARGET,Point,selected,require,scatter
from load_frame import CASES

OPTIONS=dict(primal_feasibility_tolerance=1e-9,dual_feasibility_tolerance=1e-9)
SCALE=np.array([1.,1.,1.,4.,4.,4.])


def skew(r):
    x,y,z=r
    return np.array([[0.,-z,y],[z,0.,-x],[-y,x,0.]])


def wrenches(ids,rows):
    index={a:k for k,a in enumerate(ids)}
    out=np.zeros((len(ids),6,len(rows),3))
    for l,r in enumerate(rows):
        for a,arm,sign in ((r.a,r.ra,1.),(r.b,r.rb,-1.)):
            if a:
                k=index[a]
                out[k,:3,l]=sign*np.eye(3)
                out[k,3:,l]=sign*skew(arm)
    return out.reshape(6*len(ids),3*len(rows))


def demand(body,arrest=False):
    return np.array([np.r_[-b.mass*b.v,-b.I@b.w] if arrest else np.r_[-b.mass*G,np.zeros(3)]
                     for b in body.values()])


def rays(normal,k,outer):
    e=np.eye(3)[np.argmin(abs(normal),axis=1)]
    u=np.cross(e,normal)
    u/=np.linalg.norm(u,axis=1)[:,None]
    v=np.cross(normal,u)
    a=(np.arange(k)+(.5 if outer else 0.))*(2*np.pi/k)
    radius=MU/(np.cos(np.pi/k) if outer else 1.)
    return normal[:,:,None]+radius*(u[:,:,None]*np.cos(a)+v[:,:,None]*np.sin(a))


def primal_error(ids,rows,goal,x):
    """Check balance directly in physical units, including every circular disk."""
    w=scatter(ids,rows,x)
    n=np.array([p.n for p in rows])
    lam=np.sum(x*n,axis=1)
    excess=np.linalg.norm(x-n*lam[:,None],axis=1)-MU*lam
    return float(max(abs(w-goal).max(),-lam.min(),excess.max()))


def dual_margin(ids,rows,goal,y):
    """Strict positive work on every unit cone section and negative on the demand."""
    index={a:k for k,a in enumerate(ids)}

    def velocity(a,r):
        if not a:return np.zeros(3)
        q=y[index[a]]
        return q[:3]+np.cross(q[3:],r)

    z=np.array([velocity(r.a,r.ra)-velocity(r.b,r.rb)for r in rows])
    n=np.array([p.n for p in rows])
    speed=np.sum(n*z,axis=1)
    slack=speed-MU*np.linalg.norm(z-speed[:,None]*n,axis=1)
    return float(min(slack.min(),-np.sum(y*goal)))


def certificate(ids,rows,goal):
    require(len(rows)>0 and np.max(abs(goal))>0,"empty problem")
    n=np.array([p.n for p in rows])
    m=len(rows)
    size=6*len(ids)
    B=wrenches(ids,rows)*np.tile(SCALE,len(ids))[:,None]
    d=(goal*SCALE).ravel()
    for k in (8,16,32):
        for outer in (False,True):
            gen=rays(n,k,outer)
            A=np.einsum("imj,mjk->imk",B.reshape(size,m,3),gen).reshape(size,m*k)
            if not outer:
                p=linprog(np.ones(m*k),A_eq=csr_matrix(A),b_eq=d,options=OPTIONS,method="highs")
                if p.success:
                    x=np.einsum("mjk,mk->mj",gen,p.x.reshape(m,k))
                    err=primal_error(ids,rows,goal,x)
                    if err<1e-8:
                        return "P",k,err,float(np.linalg.norm(x,axis=1).max())
            else:
                aug=np.ones((m*k+1,size+1))
                aug[:-1,:-1]=-A.T
                aug[-1,:-1]=d
                p=linprog(np.r_[np.zeros(size),-1.],A_ub=csr_matrix(aug),b_ub=np.zeros(m*k+1),
                          bounds=[(-1,1)]*size+[(0,1)],options=OPTIONS,method="highs")
                if p.success:
                    y=p.x[:-1].reshape(-1,6)*SCALE
                    margin=dual_margin(ids,rows,goal,y)
                    if margin>1e-9:return "D",k,margin,None
    return "?",None,None,None


def controls():
    z=np.zeros(3)
    c=Point(0,1,0,0.,0.,np.array([0.,-1.,0.]),z,z,None,None)
    results={}
    for name,x,target in (("vertical",[0,1,0,0,0,0],"P"),("torque",[0,1,0,0,1,0],"D"),
                          ("tangent",[MU,1,0,0,0,0],"P"),("over",[MU+.05,1,0,0,0,0],"D"),
                          ("pull",[0,-1,0,0,0,0],"D")):
        q=certificate([1],[c],np.array([x],float))
        require(q[0]==target,name)
        results[name]=q
    load=np.array([[0.,1.,0.,0.,0.,0.]])
    good=np.array([[0.,-1.,0.]])
    require(primal_error([1],[c],load,good)<1e-12<primal_error([1],[c],load,-good),"sign mutation")
    require(dual_margin([1],[c],-load,load)>0>dual_margin([1],[c],-load,-load),"dual mutation")
    return results


def run(folder,i):
    audit={}
    samples={t:dict(size=[],closed=[],side=[],gravity="",arrest="",no_side="")for t in TICKS}
    stats={name:[]for name in ("gravity","arrest","no_side")}
    for t,s,body,all_rows,post in selected(folder,i,audit):
        rows=[r for r in all_rows if r.gap<=0.]
        s0=samples[t]
        s0["size"].append(len(body))
        s0["closed"].append(len(rows))
        s0["side"].append(sum(r.side for r in rows))
        if not body:
            for name in stats:s0[name]+="-"
            continue
        for name in stats:
            use=rows if name!="no_side" else [r for r in rows if not r.side]
            q=certificate(body,use,demand(body,name=="arrest"))
            s0[name]+=q[0]
            stats[name].append(q)
    counts={}
    for name,seq in stats.items():
        counts[name]=dict(status=Counter(q[0]for q in seq),polygon=Counter(q[1]for q in seq),
                          max_error=max((e for c,k,e,v in seq if c=="P"),default=None),
                          peak_point_Ns=max((v for c,k,e,v in seq if c=="P"),default=None),
                          min_margin=min((e for c,k,e,v in seq if c=="D"),default=None))
    return dict(target=TARGET[i],audit=audit,samples=samples,summary=counts)


if __name__=="__main__":
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("folder",type=Path)
    folder=ap.parse_args().folder
    print(json.dumps(dict(scope="Native closed point contacts, instantaneous demands only.",
                          controls=controls(),cases={i:run(folder,i) for i in CASES}),allow_nan=False))
