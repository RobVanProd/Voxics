#!/usr/bin/env python3
"""R6L: can one current closed point substitute for one of the same pair and normal class?"""
import argparse
from collections import Counter,defaultdict
from itertools import combinations,product
import json
from pathlib import Path
import numpy as np
from scipy.optimize import linprog

from load_tap import MU,Point
from load_cone import SCALE,OPTIONS,rays,wrenches,demand,certificate,dual_margin
from load_expand import ROOT,samples,require,key,sha


DIRECTIONS=np.vstack([np.array([[1.,0,0],[-1.,0,0],[0,1.,0],[0,-1.,0],[0,0,1.],[0,0,-1.]]),
                      np.array(list(product((1.,-1.),repeat=3)))*0.57735026918962576451])


def group(p):
    x,y,z=p.n
    values=(DIRECTIONS[:,0]*x+DIRECTIONS[:,1]*y)+DIRECTIONS[:,2]*z
    return (p.a,p.b,int(np.argmax(values)))


def area(rows):
    """Largest triangle or crossed-diagonal product is the convex-area formula for <=4 points."""
    n=DIRECTIONS[group(rows[0])[2]]
    p=[r.ra for r in rows]
    a=max((abs(n@np.cross(y-x,z-x))for x,y,z in combinations(p,3)),default=0.)
    if len(p)==4:
        for i,j,k in ((1,2,3),(2,1,3),(3,1,2)):
            a=max(a,abs(n@np.cross(p[i]-p[0],p[j]-p[k])))
    return float(a*.5)


def permitted(group_rows,new,old):
    mandatory=min(group_rows,key=lambda r:(r.gap,r.feature))
    if mandatory is old:return False
    rest=[p for p in group_rows if p is not old]+[new]
    return (old.gap<0 and new.gap<0 and group(old)==group(new) and
            len(group_rows)==len(rest) and area(rest)+1e-12>=area(group_rows))


def separator(body,rows,goal):
    B=wrenches(body,rows)*np.tile(SCALE,len(body))[:,None]
    n=np.array([p.n for p in rows])
    d=(goal*SCALE).ravel()
    size=len(d)
    for k in (8,16,32):
        m=len(rows)
        gen=rays(n,k,True)
        A=np.einsum("imj,mjk->imk",B.reshape(size,m,3),gen).reshape(size,m*k)
        aug=np.ones((m*k+1,size+1))
        aug[:-1,:-1]=-A.T
        aug[-1,:-1]=d
        p=linprog(np.r_[np.zeros(size),-1.],A_ub=aug,b_ub=np.zeros(m*k+1),
                  bounds=[(-1,1)]*size+[(0,1)],options=OPTIONS,method="highs")
        if p.success:
            y=p.x[:-1].reshape(-1,6)*SCALE
            margin=dual_margin(body,rows,goal,y)
            if margin>1e-9:return y,margin
    raise RuntimeError("missing strict reduced separator")


def rank(r):
    return r.gap,r.feature


def exchanges(body,keep,raw,goal):
    y,sep=separator(body,keep,goal)
    omitted=[]
    now=defaultdict(list)
    candidates=defaultdict(list)
    identities={key(r)for r in keep}
    for r in keep:now[group(r)].append(r)
    for r in raw:
        candidates[group(r)].append(r)
        if key(r)not in identities:omitted.append(r)
    for g,source in candidates.items():
        if min(r.gap for r in source)<0:
            require(g in now and rank(min(now[g],key=rank))==rank(min(source,key=rank)),"deepest")
    num=Counter()
    found=[]
    smaller=[]
    for p in omitted:
        bucket=now[group(p)]
        if p.gap>=0:continue
        sl=dual_margin(body,[p],goal,y)
        if sl>1e-9:
            num["excluded_added_points"]+=1
            continue
        num["inconclusive_points"]+=1
        for old in bucket:
            if old is min(bucket,key=rank):continue
            num["swaps"]+=1
            if old.gap>=0:
                num["class"]+=1
                continue
            strict=permitted(bucket,p,old)
            changed=[r for r in keep if r is not old]+[p]
            answer=certificate(body,changed,goal)
            num[("" if strict else "area_loss_")+answer[0]]+=1
            if answer[0]=="P":
                newgroup=[r for r in bucket if r is not old]+[p]
                (found if strict else smaller).append(dict(pair=[p.a,p.b],bucket=group(p)[2],count=len(bucket),
                                  old=old.feature,new=p.feature,deepest=min(bucket,key=rank).feature,
                                  side=p.side,area_m2=[area(bucket),area(newgroup)],certificate=answer))
    return dict(separator=sep,raw=len(raw),closed=len(keep),counts=num,
                full_patch_rescues=sum(p["count"]==4 for p in found),examples=found[:3],
                best_area_loss=min(smaller,key=lambda p:p["area_m2"][0]-p["area_m2"][1],default=None))


def independent_area():
    from scipy.spatial import ConvexHull
    g=np.random.default_rng(224)
    errors=[]
    for n in DIRECTIONS:
        d=np.eye(3)[np.argmin(abs(n))]
        u=np.cross(n,d)
        u/=np.linalg.norm(u)
        v=np.cross(n,u)
        for size in (3,4):
            for _ in range(32):
                x=g.normal(size=(size,3))
                p=[Point(1,2,0,-1.,0.,n,y,y,None,None)for y in x]
                errors.append(abs(area(p)-ConvexHull(x@np.stack([u,v]).T).volume))
    require(max(errors)<1e-12,"independent area")
    return len(errors)


def controls():
    def foot(k,x,z):
        point=np.array([x,0.,z])
        return Point(0,1,k,-.0001*k,0.,np.array([0.,-1.,0.]),point,point,None,None)
    old=[foot(1,-1.,-1.),foot(2,-1.,1.),foot(3,-2.,1.),foot(4,-2.,-1.)]
    extra=foot(0,1.,-1.)
    extra.gap=-.00005
    goal=np.array([[0.,1.,0.,0.,0.,0.]])
    require(area(old)==2. and area(old[1:]+[extra])==4.,"hull")
    require(not permitted(old,extra,old[3]),"mandatory")
    require(not permitted(old,foot(1,-1.1,0.),old[0]),"area mutation")
    result=exchanges([1],old,old+[extra],goal)
    require(result["full_patch_rescues"]>=1,"single rescue")
    return result


def solve(folder,i,t0,s0):
    ref=json.loads((ROOT/"reports/prp02/r6k-expanded.json").read_text())["cases"][str(i)]
    require(sha(folder/f"{i}-horizon.raw")==ref["audit"]["raw"] and
            ref["samples"][str(t0)]["gravity"][s0]=="P","source")
    for t,s,b,keep,raw in samples(folder,i,{}):
        if (t,s)==(t0,s0):
            result=exchanges(b,keep,raw,demand(b))
            result["phase"]=[t,s]
            return result
    raise RuntimeError("no selected phase")


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    folder=p.parse_args().folder
    print(json.dumps(dict(scope="Gravity only. Single same-class penetrating exchange.",
                          control=controls(),area_checked=independent_area(),cases={4:solve(folder,4,160,0),7:solve(folder,7,248,2)}),allow_nan=False))
