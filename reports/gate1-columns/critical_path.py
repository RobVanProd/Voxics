#!/usr/bin/env python3
"""R6D: optimistic time budgets, unsplittable islands and phase ablations on fixed work."""
import argparse
from collections import defaultdict
from datetime import datetime,timezone
import json
from pathlib import Path
import statistics as st
import subprocess
from pair_capture import ROOT,HERE,FLAGS,replace,require
from pair_probe import timed
from pair_matrix import parse
from pair_report import sha,FIELDS,PINS
from join_front import PIN

def build(d,base):
    d.mkdir(parents=True)
    require(all(sha(base/k)==v for k,v in PIN.items()),"R5L pin")
    h=timed((base/"collision.cpp").read_text(),False)
    code=(HERE/"pair_replay.cpp").read_text()
    anchor="        const auto start=std::chrono::steady_clock::now();"
    code=replace(code,anchor,"""        pair_profile::sample_ns=pair_profile::patch_ns=pair_profile::reduce_ns=0;
"""+anchor)
    anchor="        if(!call.matches(m) || semantic(stats)!=call.physical) {"
    code=replace(code,anchor,r"""        if(!raw) {
            std::cout<<"D "<<call.tick<<' '<<call.sub<<' '<<call.a<<' '<<call.b<<' '<<dt<<' '
                <<pair_profile::sample_ns<<' '<<pair_profile::patch_ns<<' '
                <<pair_profile::reduce_ns<<'\n';
        }
"""+anchor)
    code=replace(code,"    run(batch,raw);","    for(int i=0;i<(raw?1:3);++i)run(batch,raw);")
    src=d/"phases.cpp"
    src.write_text('#include "pair_profile.hpp"\n'+h+'\n'+code)
    inputs=["build/"+s+".o" for s in ("plane","brickmap","world","narrowphase_executor")]
    subprocess.run([*FLAGS,"-DPRP_ALTERNATIVE_WORK",src,base/"manifold.o",*inputs,
                    "-o",d/"profile"],cwd=ROOT,check=True)

def measure(d,tape):
    require(all(sha(tape/(k+".bin"))==v for k,v in PINS.items()),"wrong input tapes")
    for mode in ("raw","timed"):
        print(datetime.now(timezone.utc).isoformat(),mode,flush=True)
        with (d/(mode+".out")).open("x") as f:
            subprocess.run([d/"profile",tape,mode],check=True,cwd=ROOT,stdout=f)
    print(datetime.now(timezone.utc).isoformat(),"done",flush=True)

def costs(d,base):
    ref=parse(base/"raw.out")
    def verify(data):
        for a,b in zip(ref,data,strict=True):
            require(all(b[k]==v for k,v in a.items() if k not in ("sdf_ns","plane_ns")),"parity")
    verify(parse(d/"raw.out"))
    records=defaultdict(list)
    observations=[]
    with (d/"timed.out").open() as f:
        for run in range(3):
            sums=[[0,0] for _ in ref]
            prev=(0,0,0,0)
            for index in range(63861):
                tag,*parts=f.readline().split()
                t,s,a,b,total,sample,patch,reducer=map(int,parts)
                key=t,s,a,b
                require(tag=="D" and prev<key and 1<=t<=360 and 0<=s<4 and 0<=a<b<=216,"task")
                require(total>=sample+patch+reducer and min(sample,patch,reducer)>=0,"negative overhead")
                require(a or not (sample+patch+reducer),"floor stage mismatch")
                sums[t-1][int(not a)]+=total
                prev=key
                require(len(records[key])==run,"task key changed")
                records[key].append((total,sample,patch,reducer))
            summary=[]
            for pos in range(360):
                tag,*parts=f.readline().split()
                row=dict(zip(FIELDS,map(int,parts),strict=True))
                require(tag=="F" and row["tick"]==pos+1 and sums[pos]==[row["sdf_ns"],row["plane_ns"]],
                        "clock accounting")
                summary.append(row)
            verify(summary)
            observations.append([sum(v[i] for v in sums) for i in range(2)])
        require(not f.read(),"trailing clock data")
    require(len(records)==63861 and sum(not k[2] for k in records)==11524,"coverage")
    tasks=defaultdict(list)
    for (t,s,a,b),values in records.items():
        total,ordinary,patch,reduce=map(st.median,zip(*values))
        tasks[t,s].append((a,b,total,ordinary,patch,reduce))
    return tasks,observations

def groups(entries):
    # Two independent partitions. The static floor never connects
    # otherwise distinct dynamic islands.
    parent=list(range(217))
    def root(x):
        while parent[x]!=x:
            parent[x]=parent[parent[x]]
            x=parent[x]
        return x
    adj=defaultdict(set)
    for a,b,*_ in entries:
        adj[b]
        if a:
            parent[root(a)]=root(b)
            adj[b].add(a);adj[a].add(b)
    ids={}; left=set(adj)
    while left:
        stack=[left.pop()]
        rep=stack[0]
        while stack:
            current=stack.pop()
            ids[current]=rep
            for other in adj[current]&left:
                stack.append(other);left.remove(other)
    require(len({root(a) for a in adj})==len(set(ids.values())),"group count")
    require(all(ids[a]==ids[root(a)] for a in adj),"group identity")
    costs=defaultdict(int)
    for a,b,elapsed,*_ in entries:
        costs[root(b)]+=elapsed
    return list(costs.values())

def validate(v,assignment,reported):
    seen=set()
    check=[0]*8
    for job,thread in assignment:
        if job in seen or not 0<=thread<8 or not 0<=job<len(v):return False
        check[thread]+=v[job]
        seen.add(job)
    return len(seen)==len(v) and max(check)==reported and sum(check)==sum(v)

def schedule(v):
    load=[0]*8
    a=[]
    for j in sorted(range(len(v)),key=lambda i:-v[i]):
        thread=load.index(min(load))
        a.append((j,thread))
        load[thread]+=v[j]
    high=max(load)
    lower=max(sum(v)/8,max(v,default=0))
    require(validate(v,a,high) and high>=lower,"bad assignment")
    if a:require(not validate(v,a[:-1],high),"omission survived")
    return lower,high

def row(entries):
    elapsed=[q[2] for q in entries]
    costs=groups(entries)
    require(sum(costs)==sum(elapsed),"island cost")
    pl,ph=schedule(elapsed)
    il,ih=schedule(costs)
    result=dict(calls=len(entries),islands=len(costs),serial=sum(elapsed),fluid=sum(elapsed)/8,
                pair_bound=pl,pair_lpt=ph,island_bound=il,island_lpt=ih)
    for k,name in ((3,"ordinary"),(4,"patch"),(5,"reduce")):
        v=[e[2]-e[k] for e in entries]
        require(min(v,default=0)>=0,"incompatible medians")
        result[name]=sum(e[k] for e in entries)
        result["zero_"+name+"_fluid"]=sum(v)/8
        result["zero_"+name+"_pair"]=max(sum(v)/8,max(v,default=0))
    return result

def windows(tasks):
    profile=[row(tasks[t,s]) for t in range(1,361) for s in range(4)]
    ticks=[{k:sum(r[k] for r in profile[i:i+4]) for k in profile[0]} for i in range(0,1440,4)]
    def summarize(a,b):
        data=ticks[a-1:b]
        def metrics(k):
            unit=1 if k in ("calls","islands") else 1e6
            vals=sorted(r[k]/unit for r in data)
            return [round(op,6) for op in (st.mean(vals),st.median(vals),vals[(99*len(vals)-1)//100],max(vals))]
        result={k:metrics(k) for k in data[0]}
        result["costly_batches"]=sum(r["calls"]>0 for r in profile[(a-1)*4:b*4])
        result["budget_counts"]={k:[sum(r[k]<v for r in data) for v in (4500000,3500000,2500000)]
                                 for k in data[0] if k.endswith(("_pair","_fluid","_bound","_lpt")) or k=="fluid"}
        result["island_to_pair"]=round(result["island_lpt"][0]/result["pair_lpt"][0],6)
        return result
    return dict(crowded=summarize(36,65),active_window=summarize(1,140),all=summarize(1,360))

def report(d,base):
    tasks,reps=costs(d,base)
    profile=windows(tasks)
    print(json.dumps(dict(scope="Measured serial clock reallocation model only. No pipeline or ablation executed.",
        units="Counts or ms/tick [mean,median,nearest rank p99,maximum]; budget_counts strictly below 4.5/3.5/2.5 ms.",
        kernels=PIN,tapes=PINS,artifacts={k:sha(d/k) for k in ("profile","phases.cpp","raw.out","timed.out")},
        measured_sdf_plane_ns=reps,profiles=profile),indent=2,allow_nan=False))

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("action",choices=("build","measure","report"))
    p.add_argument("d",type=Path)
    p.add_argument("--base",type=Path,default=Path("build/r5l2/lookup"))
    p.add_argument("--tape",type=Path,default=Path("build/r5/export"))
    a=p.parse_args()
    if a.action=="build":build(a.d.resolve(),a.base.resolve())
    elif a.action=="measure":measure(a.d.resolve(),a.tape.resolve())
    else:report(a.d,a.base)
