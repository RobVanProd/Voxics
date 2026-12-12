#!/usr/bin/env python3
"""Replay late sleeping decisions and classify graph failures without changing any of them."""
import argparse
from collections import Counter,defaultdict
from hashlib import sha256
import json
import math
from pathlib import Path

from transfer_rest import CASES,SEEDS,MODES,sha,require
from transfer_coverage import verify,key,provisional,parse,label

NAMES="speed spin correction_linear correction_angular corrected_depth starting_depth envelope unsupported".split()


def records(path):
    with path.open() as f:
        result=None
        for line in f:
            if line[0]=="D":
                if result is not None:yield result
                _,t,s=line.split()
                result=(int(t),int(s),defaultdict(list))
            elif result is not None and result[0]>=141:
                fields=line.split()
                result[2][fields[0]].append(fields[1:])
        if result is not None:yield result


def groups(active,pairs):
    parent={a:a for a in active}
    def root(x):
        while parent[x]!=x:x=parent[x]
        return x
    for a,b in pairs:
        if a:
            x,y=root(a),root(b)
            parent[max(x,y)]=min(x,y)
    members=defaultdict(list)
    edges=defaultdict(list)
    for a in sorted(active):members[root(a)].append(a)
    for e in pairs:edges[root(e[1])].append(e)
    return [(ids,edges[k])for k,ids in members.items()]


def diagnose(ids,edges,patches,job,energy):
    nt=sum(patches[e][0] for e in edges)
    if job:
        size,impact,tried,status=job
        require(size==nt,"job size")
        if tried:return ("impact_" if impact else "load_")+("ok","capacity","invalid","exhausted","residual")[status]
    if not edges:return "no_rows"
    if nt>24:return "over_24_rows"
    neighbors=Counter(x for e in edges for x in e)
    if neighbors[0]!=1 or max(neighbors.values())>2 or len(edges)!=len(ids):return "not_chain"
    if nt<20:return "short"
    if any(patches[e][0]!=4 for e in edges):return "count"
    if any(patches[e][2]>0 or patches[e][3] for e in edges):return "open"
    if max(energy[a]for a in ids)>1:return "energy"
    if any(not patches[e][4] for e in edges):return "unloaded"
    return "eligible_stock" if job is None else "unresolved"


def window():
    return dict(body_substeps=0,dispatch=Counter(),island_size=Counter(),side_patches=0,
                side_loaded=0,side_positive_gap=0,side_live_reaction=0,
                awake_tests=0,reasons=Counter(),failed_body_ticks=0,failed_ticks=0,
                reset_bodies=Counter(),maxima=[0.]*6,contact_wakes=0,body_max_energy_ratio=0.)


def addgraph(w,ids,edges,patches,solved,classification,energy):
    w["body_substeps"]+=len(ids)
    w["dispatch"][classification]+=len(ids)
    w["island_size"][len(ids)]+=1
    w["body_max_energy_ratio"]=max(w["body_max_energy_ratio"],*(energy[a]for a in ids))
    for e in edges:
        if e[0] and (e[1]-e[0])%36:
            w["side_patches"]+=1
            w["side_loaded"]+=int(patches[e][4]>0)
            w["side_positive_gap"]+=int(patches[e][1]>0)
            w["side_live_reaction"]+=int(solved[e]>0)


def read(folder,case,mode):
    out=folder/f"{case}-{mode}"
    raw=out.with_suffix(".trace").read_bytes()
    if mode=="horizon":
        trial,metrics,_=parse(raw)
    else:
        trial=verify.Trial(raw.decode())
    base=folder.parent/"r6f"/label(case,mode,8)
    data=json.loads(base.with_suffix(".json").read_text())
    rows=provisional.read_rows(base.with_suffix(".csv"))
    require(data["seed"]==SEEDS[case] and trial.initial==int(data["initial_state_hash"])
            and trial.steps=={t:key(v) for t,v in enumerate(rows,1)} and len(rows)==360,"full hash mismatch")
    timers={}
    asleep=set()
    state={}
    for (t,k),text in trial.bodies.items():
        fields=text.split(",")
        state[t,k]=(float(fields[2]),bool(int(fields[3])))
    all_ids=set(trial.ids)
    require(all_ids==set(range(1,217)),"body ids")
    old=140
    asleep={k for k in all_ids if state[old,k][1]}
    timers={k:state[old,k][0] for k in all_ids}
    windows={k:window() for k in ("141:240","241:300","301:360")}
    sample={}
    wakes=[]
    waits={}
    final=defaultdict(list)
    for t,a,b in trial.cache:final[t].append((a,b))
    traces=0
    for number,(t,s,d) in enumerate(records(out.with_suffix(".events"))):
        require((t-1)*4+s==number,"substep index")
        if t<141:continue
        traces+=1
        w=windows["141:240" if t<=240 else ("241:300" if t<=300 else "301:360")]
        if s==0:
            wake_count=0;row_count=0;jobs_seen=Counter()
        woke=set(int(k) for k, in d["W"])
        require(woke<=asleep,"waking awake body")
        for k in woke:timers[k]=0.
        wake_count+=len(woke); w["contact_wakes"]+=len(woke)
        asleep-=woke
        active=all_ids-asleep
        energy={int(k):float(v) for k,v in d["A"]}
        require(active==energy.keys(),"awake set")
        pairs={(int(a),int(b)):(int(n),float(lo),float(hi),int(r),int(warm),float(load))
               for a,b,n,lo,hi,r,warm,load in d["P"]}
        solved={(int(a),int(b)):float(v) for a,b,v in d["S"]}
        require(len(pairs)==len(d["P"])==len(solved)==len(d["S"]) and pairs.keys()==solved.keys(),"patch count")
        row_count+=sum(q[0] for q in pairs.values())
        jobs={(int(a),int(b)):tuple(map(int,job)) for a,b,*job in d["J"]}
        require(len(jobs)==len(d["J"]) and jobs.keys()<=pairs.keys(),"job assignment")
        if mode=="stock":require(not jobs,"unexpected stock job")
        for ids,edges in groups(active,pairs):
            if woke.intersection(ids):
                require(set(ids)-woke,"no wake source")
            job=jobs.pop(edges[0],None) if edges else None
            kind=diagnose(ids,edges,pairs,job,energy)
            if mode=="horizon":require(kind not in ("eligible_stock","unresolved"),"unclassified group")
            if job and job[2]:
                channel="impact" if job[1] else "load"
                jobs_seen[channel+"_trials"]+=1
                if not job[3]:jobs_seen[channel+"_accepts"]+=1
            addgraph(w,ids,edges,pairs,solved,kind,energy)
        require(not jobs,"unassigned jobs")
        if woke:
            cross=[]
            for e,v in pairs.items():
                if e[0] and ((e[0] in woke)!=(e[1] in woke)):
                    q=dict(pair=e,points=v[0],min_gap_mm=1000*v[1],max_gap_mm=1000*v[2],
                           immediate_Ns=solved[e],first_impulse=None)
                    cross.append(q)
                    waits[e]=q
            require(cross,"wake without crossing")
            wakes.append(dict(tick=t,substep=s,ids=sorted(woke),crossings=cross))
        for e,q in list(waits.items()):
            if solved.get(e,0)>0:
                q["first_impulse"]=[t,s,solved[e]]
                del waits[e]
        if s<3:
            require(not d["Q"],"premature sleep check")
            continue
        require(trial.steps[t].contact_wake_events==wake_count and trial.steps[t].total_contact_rows==row_count,
                "tick totals")
        if mode=="horizon":
            for k in ("impact_trials","impact_accepts","load_trials","load_accepts"):
                require(metrics[t][k]==jobs_seen[k],"job count "+k)
        quiet=defaultdict(dict)
        failures={}
        for v in d["Q"]:
            k,g=map(int,v[:2])
            x=list(map(float,v[2:8]))
            tests=[x[j]>=.05 for j in range(4)]+[x[4]>.003,x[5]>.003,v[8]=="0",v[9]=="0"]
            passed=not any(tests)
            require(passed==bool(int(v[10])) and float(v[11])==timers[k],"quiet test")
            timers[k]=timers[k]+1/60 if passed else 0.
            quiet[g][k]=timers[k]
            w["awake_tests"]+=1
            w["maxima"]=[max(a,b)for a,b in zip(w["maxima"],x)]
            if not passed:
                failures[k]=[name for name,b in zip(NAMES,tests) if b]
                w["reset_bodies"][k]+=1
                w["reasons"].update(failures[k])
        require(not d.keys()-set("WAPJSQ"),"unknown log tag")
        w["failed_body_ticks"]+=len(failures)
        w["failed_ticks"]+=bool(failures)
        require({k for q in quiet.values()for k in q}==active,"quiet coverage")
        active_final=[e for e in final[t]if e[1] in active or e[0] in active]
        expected=groups(active,active_final)
        require({tuple(m)for m,_ in expected}=={tuple(sorted(m))for m in quiet.values()},"final islands")
        for members in quiet.values():
            if min(members.values())>=.4:asleep.update(members.keys())
        require(all(state[t,k]==(timers[k],k in asleep)for k in all_ids),"sleep transition")
        if t in (300,360):
            sample[t]=dict(islands=[sorted(m)for m in quiet.values() if set(m)-asleep],
                           minimum_timer=min((v for k,v in timers.items() if k not in asleep),default=None))
    require(traces==220*4,"missing traces")
    for w in windows.values():
        w["reset_bodies"]=w["reset_bodies"].most_common(6)
    distance,k=max((math.dist(trial.pose(240,k).p,trial.pose(360,k).p),k)for k in all_ids)
    end=trial.pose(360,k)
    movement=dict(body=k,delta_m=distance,delta_y_m=end.p[1]-trial.pose(240,k).p[1],end_m_s=math.hypot(*end.v))
    return dict(largest_center_change_240_to_360=movement,trace=sha256(raw).hexdigest(),events=sha(out.with_suffix(".events")),windows=windows,
                sample=sample,wakes=wakes)


def main(d):
    data={i:{m:read(d,i,m)for m in MODES}for i in CASES}
    print(json.dumps(dict(scope="Tick 141+ direct quiet and support conditions on unchanged R4B or stock.",
            sources={name:sha(d/name)for name in ("world.cpp","rest_dispatch.hpp","observe.cpp")},
            runs=data),indent=None,allow_nan=False))


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    main(p.parse_args().folder.resolve())
