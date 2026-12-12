#!/usr/bin/env python3
"""R6G. Recompute SAT and distinguish retained patch coverage from solver eligibility."""
import argparse
from collections import defaultdict
import json
import math
from pathlib import Path
import numpy as np

from transfer_audit import CASES,MODES,ROOT,sha,require
from transfer_seeds import label
from live_gate import key,provisional
from live_reduced import parse
import verify
from peak_ledger import Geometry,rotation
from peak_lead import vertex_check,move,H


def official(folder,case,mode):
    if case=="source":
        prefix=(ROOT/"reports/cycle6-attempt2-t8" if mode=="stock" else
                folder.parent/"prp02-r4b/prp02-r4b-block-8")
    else:
        prefix=folder.parent/"r6f"/label({"miss":1,"near":5}[case],mode,8)
    meta=json.loads(prefix.with_suffix(".json").read_text())
    rows=provisional.read_rows(prefix.with_suffix(".csv"))
    require(meta["seed"]==CASES[case][0] and len(rows)==360 and meta["substeps"]==4
            and bool(meta.get("research_load_horizon"))==(mode=="horizon"),"official config")
    return int(meta["initial_state_hash"]),{i:key(r) for i,r in enumerate(rows[:34],1)}


def read(folder,case,mode,size):
    prefix=folder/f"{case}-{mode}-{size}"
    raw=prefix.with_suffix(".trace").read_bytes()
    trial=parse(raw)[0] if mode=="horizon" else verify.Trial(raw.decode())
    require(len(trial.steps)==34,"trial duration")
    taps=prefix.with_suffix(".events").read_bytes()
    if size=="one":
        require(taps[:len(taps)//2]==taps[len(taps)//2:],"reset of raw tape")
        taps=taps[:len(taps)//2]
    else:
        require((trial.initial,trial.steps)==official(folder,case,mode),"full vs uninstrumented "+case+" "+mode)
    events=defaultdict(lambda:defaultdict(list))
    for line in taps.decode().splitlines():
        tag,t,s,*row=line.split()
        require(t=="34","unwanted tick")
        ints={"C":1,"T":3,"R":1,"S":1,"L":1,"J":1}.get(tag,1)
        value=tuple(map(int,row[:ints]))+tuple(map(float,row[ints:]))
        require(all(map(math.isfinite,value)) and tag in "CTRSLJBGVIPQ","invalid record")
        events[int(s)][tag].append(value)
    require(list(events)==[0,1,2,3],"missing substep")
    return trial,events,{ext:sha(prefix.with_suffix("."+ext)) for ext in ("events","trace")}


def snapshot(events,trial,case,size,mode):
    wanted=CASES[case][1:]
    pair=tuple(1+trial.ids.index(i) for i in wanted)
    cells=events[0]["C"]
    require(tuple(q[0] for q in cells)==pair,"cell order")
    geo=Geometry([dict(local_com=q[1:4],occupied_voxels=np.array(q[4:]).reshape(-1,3).astype(int))
                  for q in cells])
    out=[]
    for s,d in events.items():
        for tag in "BGVIPQ":
            require(tuple(q[0] for q in d[tag])==pair,"body order")
        for index,(b,g,v,i,q) in enumerate(zip(*(d[k] for k in "BGVIQ"))):
            require(b[2:5]+b[14:]==g[2:5]+g[14:]==v[2:5]+v[14:],"unexpected phase")
            after=move(v,1)
            require(max(abs(x-y) for x,y in zip(after[2:5]+after[14:],i[2:5]+i[14:]))<1e-12,
                    "integrated endpoint")
            if s==3:
                observed=tuple(map(float,trial.bodies[34,wanted[index]].split(",")[4:]))
                require(q[2:5]+q[14:]+q[5:11]+(q[1],)==observed,"trial end")
            else:
                require(q==events[s+1]["B"][index],"continuity")
        sat={}
        for tag in "BIPQ":
            depth=geo.at(d[tag])["depth"]
            vertex_check(geo,d[tag],depth)
            sat[tag]=round(1000*depth,9)
        if s==3:
            if size=="full" and case!="source":
                require(abs(trial.steps[34].oracle_max_overlap_m*1000-sat["Q"])<1e-8,"official SAT")
            wrong=[move(v,1,False) for v in d["V"]]
            require(abs(geo.at(wrong)["depth"]*1000-sat["I"])>1e-5,"spin deletion escaped")
        rows={r[2]:r for r in d["T"] if r[:2]==pair}
        seeded={r[0]:r for r in d["S"]}
        solved={r[0]:r for r in d["J"]}
        require(rows.keys()==seeded.keys()==solved.keys() and len(rows)==len(d["S"])<=8,"row keys")
        def speeds(p):
            ans={}
            for f,*r in d["R"]:
                arm=[rotation(a)@(np.array(r[1+3*k:4+3*k])-com)
                     for k,(a,com) in enumerate(zip(d[p],geo.com))]
                vel=[a[5:8]+np.cross(a[8:11],w) for a,w in zip(d[p],arm)]
                ans[f]=float(np.dot(vel[0]-vel[1],r[7:10]))
            return ans
        normal=speeds("G")
        gaps={v[0]:v[1] for v in d["R"]}
        require(len(gaps)==len(d["R"]) and all(gaps[f]==v[3] for f,v in rows.items()),
                "raw vs solver contacts")
        def projected(k):
            raw={f:1000*(-gap-k*H*normal[f]) for f,gap in gaps.items()}
            return dict(raw=round(max(raw.values()),6) if raw else None,
                        kept=round(max(raw[f] for f in rows),6) if rows else None,
                        sat=round(1000*geo.at([move(a,k) for a in d["G"]])["depth"],6))
        prior=sum(x[1] for x in d["L"])
        positive=sum(v[3]>0 for v in rows.values())
        near=sum(v[3]<=v[6] for v in rows.values())
        closing=sum(-normal[f]-gaps[f]/H>0 for f in rows)
        cold=sum(v[4]==0 for v in rows.values())
        changed=sum(v[4]!=seeded[f][1] for f,v in rows.items())
        disk=sum(bool(v[2]) for v in seeded.values())
        eligible=bool(len(rows)==positive==near==closing==cold==4 and prior>0)
        if mode=='stock':require(not changed and not disk,'unexpected stock change')
        if disk:require(disk==len(rows),"partial block")
        cutoffs=[-normal[f]-gaps[f]/H for f in rows]
        answer=dict(s=s,depth_mm=sat,raw=len(gaps),kept=len(rows),positive=positive,within_margin=near,
                    zero_warm=cold,closing=closing,prior_Ns=round(prior,6),
                    warm_Ns=round(sum(v[4] for v in rows.values()),6),
                    closing_min_m_s=round(min(cutoffs),6) if cutoffs else None,
                    eligible=eligible,impact_block=bool(disk),
                    solved_Ns=round(sum(z[1] for z in solved.values()),6),
                    h_mm=projected(1),two_h_mm=projected(2))
        out.append(answer)
    return out

def first_difference(a,b,ids):
    return next((t for t in range(1,35) if any(a.bodies[t,i]!=b.bodies[t,i] for i in ids)),None)


def report(folder):
    runs={}
    for case,(seed,a,b) in CASES.items():
        item=runs[case]=dict(seed=seed,pair=[a,b])
        results={}
        for mode in MODES:
            full,taps,full_art=read(folder,case,mode,"full")
            one,probe,one_art=read(folder,case,mode,"one")
            results[mode]=(full,one)
            ids=set(one.ids)
            first=first_difference(full,one,ids)
            matching=full.projection(ids,34)==one.projection(ids,34)
            at=snapshot(taps,full,case,"full",mode)
            isolated=snapshot(probe,one,case,"one",mode)
            neighbors=sorted({(i,j) for (t,i,j) in full.cache
                              if i and ((i in ids)!=(j in ids))})
            if first is None:require(at==isolated,"isolated pair changed despite pose match")
            item[mode]=dict(artifacts=dict(full=full_art,one=one_art),first_column_divergence=first,
                            full_column_records_match=matching,full_cross_column_cache=neighbors,
                            isolated_end_mm=isolated[-1]["depth_mm"]["Q"],steps=at)
        for k,name in enumerate(("full","one")):
            item[name+"_pair_mode_divergence"]=first_difference(
                    results["stock"][k],results["horizon"][k],[a,b])
    print(json.dumps(dict(scope="Passive tick 34 pair audit. SAT recomputed; positive is overlap. No modified response.",
                          checked_full_hashes=210,rejected_no_spin=12,
                          world=sha(folder/"world.cpp"),observer=sha(folder/"observe.cpp"),
                          sidecar=sha(Path(__file__).with_name("transfer_audit.hpp")),runs=runs),
                     indent=2,allow_nan=False))


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    report(p.parse_args().folder.resolve())
