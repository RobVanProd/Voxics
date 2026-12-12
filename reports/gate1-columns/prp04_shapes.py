"""Independent maximum minimum-axis depth using every occupied cell; never used by the World."""
from pathlib import Path
from collections import defaultdict
from itertools import product
from math import acos, degrees
import csv
import numpy as np

def require(ok,what):
    if not ok:
        raise RuntimeError(what)


def read(path):
    d=defaultdict(list)
    for row in csv.reader(path.open()):
        # R is also used for the 17-column per-tick block report.
        if row[0]=="R" and len(row)==17:continue
        d[row[0]].append(row[1:])
    return d


def rotation(q):
    w,x,y,z=q/np.linalg.norm(q)
    return np.array([[1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w)],
                     [2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w)],
                     [2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)]])


class Body:
    def __init__(self,raw,idx,pose):
        self.idx=idx
        self.h,self.xyz=raw
        p=np.array(pose,dtype=np.float64)
        self.t=p[:3]
        self.R=rotation(p[3:7])
        self.com=p[7:10]
        self.v=p[10:13]
        self.w=p[13:16]
        self.m=p[16]
        self.centers=(self.xyz+.5)*self.h@self.R.T+self.t

    def point(self,local):
        return self.t+self.R@local

    def local(self,world):
        return self.R.T@(world-self.t)

    def velocity(self,world):
        return self.v+np.cross(self.w,world-self.com)


class Scene:
    def __init__(self,d):
        self.d=d
        rows=defaultdict(list)
        for idx,h,*cell in d["V"]:
            rows[int(idx)].append([float(h),*map(int,cell)])
        ids=sorted(rows)
        self.ids=ids
        self.raw={i:(rows[i][0][0],np.array([p[1:] for p in rows[i]],dtype=int)) for i in ids}
        self.poses=defaultdict(dict)
        for t,s,stage,i,*data in d["P"]:
            self.poses[int(t),int(s),stage][int(i)]=Body(self.raw[int(i)],int(i),data)

    def pair(self,t,s,stage="B"):
        group=self.poses[t,s,stage]
        return tuple(group[i] for i in self.ids)

    def select(self,kind,t,s):
        return [x[2:] for x in self.d[kind] if int(x[0])==t and int(x[1])==s]


def gaps(a,b):
    axes=np.concatenate((a.R.T,b.R.T,np.cross(a.R.T[:,None,:],b.R.T[None,:,:]).reshape(-1,3)))
    lengths=np.linalg.norm(axes,axis=1)
    require(np.all(lengths>1.e-10),"degenerate oracle axis")
    axes/=lengths[:,None]
    widths=.5*a.h*np.abs(axes@a.R).sum(axis=1)+.5*b.h*np.abs(axes@b.R).sum(axis=1)
    separation=(a.centers@axes.T)[:,None,:]-(b.centers@axes.T)[None,:,:]
    distances=np.abs(separation)-widths
    return axes,separation,distances


def near(a,b):
    axes,separation,distance=gaps(a,b)
    g=distance.max(axis=2)
    i,j=np.unravel_index(g.argmin(),g.shape)
    k=distance[i,j].argmax()
    n=np.sign(separation[i,j,k])*axes[k]
    return dict(gap_m=float(g[i,j]),overlaps=int(np.sum(g<0)),a=a.xyz[i].tolist(),
                b=b.xyz[j].tolist(),axis=int(k),n=n.tolist())


def angle(mask,x):
    selected=sum(v*v for i,v in enumerate(x) if mask & (1<<(2*i+int(v<0))))
    return degrees(acos(np.sqrt(min(1.,max(0.,selected)))))


if __name__=="__main__":
    from sys import argv
    for path in argv[1:]:
        scene=Scene(read(Path(path)))
        for t,s,stage in sorted(scene.poses):
            if stage!="B":continue
            n=scene.select("N",t,s)
            if not n:continue
            a,b=scene.pair(t,s)
            x=near(a,b)
            x1=near(*scene.pair(t,s,"C"))
            z=scene.select("S",t,s)
            angles=[angle(int(p[2]),np.array(p[18:21],dtype=float)) for p in z]
            print(Path(path).stem,f"{t}.{s}",round(x["gap_m"]*1000,3),round(x1["gap_m"]*1000,3),x["axis"],x["a"],x["b"],"cand/kept",n[0][2:4],"least angle",round(min(angles),3) if angles else "-")


def crossed(a,b,q):
    """Retrieve the two actual open edges in the independent axis witness."""
    k,l=divmod(q["axis"]-6,3)
    require(0<=k<3,"not a crossed-axis case")
    n=np.array(q["n"])
    def edge(body,cell,dir,x):
        v=body.R.T@dir
        u=np.sign(v)*.5
        u[x]=0
        xyz=(np.array(cell)+.5+u)*body.h
        # An open lattice segment has four incident quadrants. Require
        # exactly one occupied: exclude seams, re-entrants and diagonals.
        mask=np.all(np.abs((body.xyz+.5)*body.h-xyz)<=body.h*.50001,axis=1)
        require(mask.sum()==1,"not a convex exposed edge")
        return xyz,v
    ua,na=edge(a,q["a"],-n,k)
    ub,nb=edge(b,q["b"],n,l)
    step=np.linalg.lstsq(np.stack([a.R[:,k],-b.R[:,l]],axis=-1),b.point(ub)-a.point(ua),rcond=None)[0]
    ends=.5*np.array([a.h,b.h])-np.abs(step)
    require(min(ends)>0,"closest lines outside the open segments")
    ua[k]+=step[0]
    ub[l]+=step[1]
    va,vb=a.point(ua),b.point(ub)
    vn=float(n@(a.velocity(va)-b.velocity(vb)))
    residual=float(np.linalg.norm(va-vb-n*q["gap_m"]))
    require(residual<1.e-12,"cross-axis line separation")
    return dict(local_a=ua.tolist(),local_b=ub.tolist(),out_a=na.tolist(),out_b=nb.tolist(),
                end_clearance_m=ends.tolist(),rel_normal_speed_m_s=vn,
                predicted_gap_m=q["gap_m"]+vn/240,anchor_residual_m=residual)
