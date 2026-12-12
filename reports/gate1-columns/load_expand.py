#!/usr/bin/env python3
"""Bound what the original discovery contains before reduction. Never apply these impulses."""
import argparse
from collections import defaultdict,Counter
import json
from pathlib import Path
import numpy as np

from load_frame import ROOT,CASES,TICKS,sha,require
from load_tap import selected,Point
from load_cone import certificate,demand
from live_reduced import parse


def rawlog(path):
    saved=defaultdict(list)
    with path.open() as inp:
        for line in inp:
            tag,t,s,a,b,f,*v=line.split()
            p=np.array(v,float)
            require(tag=="X" and len(p)==10 and p[0]<=0 and np.isfinite(p).all() and
                    abs(p[1:4]@p[1:4]-1)<1e-10,"raw point")
            saved[int(t),int(s)].append(Point(int(a),int(b),int(f),p[0],0.,p[1:4],p[4:7],p[7:10],None,None))
    return saved


def key(r):
    return (r.a,r.b,r.feature,r.gap,*r.n,*r.ra,*r.rb)


def validate(kept,raw):
    keys={key(r) for r in raw}
    return all(key(r) in keys for r in kept)


def samples(folder,i,audit):
    stem=str(i)+"-horizon"
    original=folder.parent/"r6j"
    trace=folder/(stem+".trace")
    path=folder/(stem+".raw")
    require(parse(trace.read_bytes())[2]==parse((original/trace.name).read_bytes())[2],"physical records")
    raw=rawlog(path)
    audit.update(raw=sha(path),trace=sha(trace),retained_checks=0,all_points=0,unique_points=0)
    for t,s,body,rows,post in selected(original,i,{}):
        if not body:continue
        keep=[r for r in rows if r.gap<=0.]
        points=[r for r in raw[t,s]if r.a in body or r.b in body]
        require(all((r.a==0 or r.a in body)and r.b in body for r in points),"missing endpoint")
        require(validate(keep,points),"retained row lost")
        # Canonical geometry has identical wrench and cone for any alias;
        # summing its impulses is exact in the physical-cone question.
        unique={}
        for r in points:
            k=key(r)
            group=k[:2]+k[3:]
            if group not in unique or r.feature<unique[group].feature:unique[group]=r
        audit["retained_checks"]+=len(keep)
        audit["all_points"]+=len(points)
        audit["unique_points"]+=len(unique)
        yield t,s,body,keep,list(unique.values())


def control():
    z=np.zeros(3)
    def row(k,x):
        return Point(0,1,k,-.0001,0.,np.array([0.,-1.,0.]),z,np.array([x,0.,0.]),None,None)
    p,q=row(1,-1.),row(2,1.)
    goal=np.array([[0.,1.,0.,0.,0.,0.]])
    answer=[certificate([1],points,goal)[0]for points in ([p],[p,q],[p,row(2,-2.)])]
    require(answer==["D","P","D"] and validate([q],[p,q]) and not validate([q],[p]),"discard control")
    return answer


def run(folder,i):
    old=json.loads((ROOT/"reports/prp02/r6j-cones.json").read_text())["cases"][str(i)]
    audit={}
    answers=defaultdict(dict)
    stats=defaultdict(list)
    for t,s,body,kept,points in samples(folder,i,audit):
        for label in ("gravity","arrest","no_side"):
            previous=old["samples"][str(t)][label][s]
            require(previous in ("P","D"),"unclassified R6J")
            if previous=="P":
                status="="
            else:
                options=[r for r in points if not r.side or label!="no_side"]
                output=certificate(body,options,demand(body,label=="arrest"))
                stats[label].append(output)
                status=output[0]
            answers[t][label]=answers[t].get(label,"")+status
    summary={}
    for label,seq in stats.items():
        summary[label]=dict(status=Counter(q[0]for q in seq),polygon=Counter(q[1]for q in seq),
                            max_error=max((e for c,k,e,v in seq if c=="P"),default=None),
                            peak_point_Ns=max((v for c,k,e,v in seq if c=="P"),default=None),
                            min_margin=min((e for c,k,e,v in seq if c=="D"),default=None))
    return dict(audit=audit,samples=answers,summary=summary)


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    folder=p.parse_args().folder
    print(json.dumps(dict(scope="Current raw closed-point upper bound, = already certified on reduced.",
                          control=control(),cases={i:run(folder,i)for i in CASES}),allow_nan=False))
