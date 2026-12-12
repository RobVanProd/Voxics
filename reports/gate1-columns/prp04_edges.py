"""Independent C2 geometry from occupied-cell incidence. No World, no time stepping."""
import argparse
import csv
from functools import lru_cache
import json
import math
from pathlib import Path
import numpy as np
from prp04_shapes import near,Body,require
from prp03_live import CASES
from fixed_runs import sha


@lru_cache(maxsize=4)
def shapes(seed):
    x=seed
    def draw():
        nonlocal x
        x^=(x<<13)&0xffffffff
        x^=x>>17
        x^=(x<<5)&0xffffffff
        return x
    result={}
    for index in range(216):
        occupied=[]
        for z in range(5):
            for y in range(5):
                for u in range(5):
                    bounds=sum(b==0 or b==4 for b in (u,y,z))
                    if bounds==3 or (bounds==2 and (draw()+index)%4==0):continue
                    occupied.append([u,y,z])
        result[index+1]=(.1,np.array(occupied,dtype=int))
        for _ in range(3):draw()
    return result


def exposed(body):
    # Construct every lattice edge by exact incidence, excluding re-entrant
    # edges, diagonally touching cells and interior cell seams.
    xyz=body.xyz
    coords={}
    for k in range(3):
        i,j=(k+1)%3,(k+2)%3
        d=np.zeros((4,3),dtype=int)
        d[1:,i]=[0,1,1]
        d[1:,j]=[1,0,1]
        data=(xyz[:,None,:]+d).reshape(-1,3)
        uniq,idx,num=np.unique(data,axis=0,return_index=True,return_counts=True)
        for side,c in enumerate(d):
            chosen=uniq[(num==1)&(idx%4==side)]*body.h
            coords[k,2*c[i]-1,2*c[j]-1]=chosen
    return coords


def witnesses(a,b,margin):
    A,B=exposed(a),exposed(b)
    candidates=[]
    for k in range(3):
        u=a.R[:,k]
        for l in range(3):
            v=b.R[:,l]
            f=u@v
            square=1-f*f
            if square<=1.e-12:continue
            cross=np.cross(u,v)/math.sqrt(square)
            for n in (cross,-cross):
                ax=[-n@a.R[:,i%3] for i in (k+1,k+2)]
                bx=[ n@b.R[:,j%3] for j in (l+1,l+2)]
                if min(abs(x) for x in ax+bx)<=1.e-10:continue
                ea=A[k,*np.sign(ax).astype(int)]
                eb=B[l,*np.sign(bx).astype(int)]
                # Independent closest segment-interior solution.
                D=(ea@a.R.T+a.t)[:,None,:]-(eb@b.R.T+b.t)[None,:,:]
                g=D@n
                xx=(f*(D@v)-(D@u))/square
                yy=D@v+f*xx
                good=(g>=0)&(g<=margin)&(xx>margin)&(xx<a.h-margin)&(yy>margin)&(yy<b.h-margin)
                for i,j in zip(*np.where(good)):
                    ua=ea[i].copy()
                    ub=eb[j].copy()
                    ua[k]+=xx[i,j]
                    ub[l]+=yy[i,j]
                    gap=g[i,j]
                    va,vb=a.point(ua),b.point(ub)
                    residual=np.linalg.norm(va-vb-n*gap)
                    require(residual<1.e-10,"line mismatch")
                    vn=(a.velocity(va)-b.velocity(vb))@n
                    if vn>=0:continue
                    candidates.append(dict(a=ua.tolist(),b=ub.tolist(),n=n.tolist(),gap_m=gap,
                        vn_m_s=vn,pred_m=-gap-vn/240,entry_s=gap/-vn,residual_m=residual,
                        clearance_m=min(xx[i,j],a.h-xx[i,j],yy[i,j],b.h-yy[i,j])))
    return sorted(candidates,key=lambda d:d["entry_s"])


def events(directory,k):
    data=shapes(CASES[k])
    x=directory/(k+".csv")
    receipt=json.loads((directory/(k+".json")).read_bytes())
    require(receipt["file"]==sha(x),"bad tape")
    pending={}
    with x.open() as f:
        for row in csv.reader(f):
            if row[0] not in ("E","Z"):continue
            t,s,i,j=idx=tuple(map(int,row[1:5]))
            if row[0]=="E":
                require(len(row)==47 and idx not in pending and int(row[10])==0,"event encoding")
                a,b=Body(data[i],i,row[11:29]),Body(data[j],j,row[29:47])
                pending[idx]=(a,b,float(row[5]),float(row[6]),int(row[7]),int(row[8]))
            else:
                require(len(row)==19 and idx in pending,"end pose")
                x,y=Body(data[i],i,row[5:12]+[0]*10),Body(data[j],j,row[12:19]+[0]*10)
                yield idx,(*pending.pop(idx),x,y)
    require(not pending,"truncated end pose")


def test(d,k):
    result=[]
    summary=json.loads((d/(k+".json")).read_bytes())
    eligible=[]
    inner=0
    for idx,(a,b,reach,margin,spec,pen,x,y) in events(d,k):
        contact=witnesses(a,b,margin)
        predicted=[p for p in contact if p["pred_m"]>0]
        quantum=.25*min(a.h,b.h)
        final=near(x,y)
        if predicted or final["gap_m"]<0 or pen:
            event=dict(idx=idx,reach_m=reach,spec=spec,pen=pen,before_m=near(a,b)["gap_m"],
                      corrected_m=final["gap_m"],approaching=len(contact),closing=len(predicted))
            if predicted:
                event["crossing"]=predicted[0]
                if predicted[0]["pred_m"]>quantum:
                    require(reach>quantum,"inward speed bound")
                    eligible.append(idx)
            result.append(event)
        inner+=1
    require(inner==summary["counts"][4],"event count")
    return dict(trace=summary,observations=result,eligible=eligible)


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    p.add_argument("cases",nargs="+",choices=CASES)
    a=p.parse_args()
    print(json.dumps({k:test(a.folder,k) for k in a.cases},sort_keys=True,indent=2,allow_nan=False))
