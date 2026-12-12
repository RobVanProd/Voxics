"""Reconcile the recorded generalized impulses and expose whole components, not just one contact."""
from collections import defaultdict
from dataclasses import dataclass
import json

import numpy as np
from load_frame import ROOT,TICKS,TARGET,sha,require
from transfer_groups import groups
from live_reduced import parse

MU=.7
G=np.array([0.,-9.81/240,0.])


@dataclass
class Body:
    mass: float
    x: np.ndarray
    v: np.ndarray
    w: np.ndarray
    com: np.ndarray
    q: np.ndarray
    I: np.ndarray
    inv: np.ndarray


@dataclass
class Point:
    a: int
    b: int
    feature: int
    gap: float
    target: float
    n: np.ndarray
    ra: np.ndarray
    rb: np.ndarray
    warm: np.ndarray
    actual: np.ndarray

    @property
    def side(self):
        return self.a!=0 and (self.b-self.a)%36!=0


def records(path):
    data=None
    with path.open() as f:
        for line in f:
            k,*v=line.split()
            if k=="D":
                if data is not None:yield t,s,data
                t,s=map(int,v)
                data=defaultdict(list)
            else:
                require(k in ("B","R","J","V"),"log tag")
                data[k].append(v)
    if data is not None:yield t,s,data


def vector(r,x):
    return r.n*x[0]+x[1:]


def scatter(ids,rows,x):
    """Net wrench of the reactions, computed without a Jacobian."""
    out=np.zeros((len(ids),6))
    index={a:k for k,a in enumerate(ids)}
    for r,p in zip(rows,x,strict=True):
        for a,arm,j in ((r.a,r.ra,p),(r.b,r.rb,-p)):
            if a:
                k=index[a]
                out[k,:3]+=j
                out[k,3:]+=np.cross(arm,j)
    return out


def frame(data,trial,t,s,audit):
    body={}
    post={}
    for k,*v in data["B"]:
        x=np.array(v,float)
        require(len(x)==35 and np.isfinite(x).all(),"body input")
        b=Body(x[0],x[1:4],x[4:7],x[7:10],x[10:13],x[13:17],x[17:26].reshape(3,3),x[26:].reshape(3,3))
        require(b.mass>0 and np.max(abs(b.I@b.inv-np.eye(3)))<1e-11,"inertia")
        if s==0:
            prev=np.fromstring(trial.bodies[t-1,int(k)],sep=",")
            require(np.array_equal(np.r_[b.x,b.q,b.v,b.w,b.mass],
                                   np.r_[prev[4:11],prev[11:14]+G,prev[14:18]]),"origin")
            audit["start_matches"]+=1
        body[int(k)]=b
    for k,*v in data["V"]:
        require(len(v)==6,"velocity input")
        post[int(k)]=np.array(v,float)
    require(len(data["B"])==len(body)==len(data["V"]) and body.keys()==post.keys(),"body ids")
    rows=[]
    impulse=[]
    for saved,solved in zip(data["R"],data["J"],strict=True):
        require(saved[:3]==solved[:3] and len(saved)==18 and len(solved)==7,"contact record")
        a,b,f=map(int,saved[:3])
        p=np.array(saved[3:],float)
        j=np.array(solved[3:],float)
        r=Point(a,b,f,p[0],p[1],p[2:5],p[5:8],p[8:11],p[11:],j)
        require(abs(r.n@r.n-1)<1e-10 and j[0]>=0 and abs(r.n@j[1:])<1e-9 and
                np.linalg.norm(j[1:])<=MU*j[0]+1e-9,"impulse cone")
        rows.append(r)
        impulse.append(vector(r,j))
    audit["reactions"]+=len(rows)
    audit["body_checks"]+=len(body)
    if body:
        wrench=scatter(body,rows,impulse)
        delta=np.array([np.r_[b.mass*(post[k][:3]-b.v),b.I@(post[k][3:]-b.w)]for k,b in body.items()])
        error=np.max(abs(delta-wrench))
        require(error<1e-8,"native impulse balance")
        audit["max_native_error"]=max(audit["max_native_error"],float(error))
    return body,rows,post


def selected(folder,i,audit):
    receipt=json.loads((ROOT/"reports/prp02/r6h-groups.json").read_text())["runs"][str(i)]["horizon"]
    file=folder/(str(i)+"-horizon.trace")
    events=file.with_suffix(".events")
    require(sha(file)==receipt["trace"],"reference trace")
    trial,_,_=parse(file.read_bytes())
    audit.update(trace=sha(file),events=sha(events),start_matches=0,body_checks=0,reactions=0,max_native_error=0)
    for (t,s,data),check in zip(records(events),((t,s)for t in TICKS for s in range(4)),strict=True):
        require((t,s)==check,"phase")
        body,rows,post=frame(data,trial,t,s,audit)
        active=next((ids for ids,edges in groups(body,[(r.a,r.b)for r in rows]) if TARGET[i] in ids),[])
        yield t,s,{a:body[a]for a in active},[r for r in rows if r.b in active],{a:post[a]for a in active}
