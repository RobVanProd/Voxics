#!/usr/bin/env python3
"""Recompute the R6I control, projections, contact-law residuals and work."""
import argparse
from collections import defaultdict
from itertools import combinations
import json
import math
from pathlib import Path
import numpy as np

from transfer_shadow import CASES_I,sha,require
from transfer_coverage import Geometry,rotation,vertex_check,move,H,verify
from peak_lead import CORNERS


def parse(path):
    shapes={};hist={};measure={};bounds={};modes={}
    for line in path.read_text().splitlines():
        tag,*fields=line.split()
        if tag=="C":
            k,r=map(int,fields[:2]);v=list(map(float,fields[2:]))
            shapes[k]=dict(id=r,local_com=np.array(v[:3]),inertia=np.array(v[3:12]).reshape(3,3),
                           occupied_voxels=np.array(v[12:]).reshape(-1,3).astype(int))
        elif tag=="H":hist[int(fields[0])]=int(fields[1])
        elif tag=="M":
            mode=fields[0];pair=tuple(map(int,fields[1:]))
            modes[mode]=defaultdict(lambda:defaultdict(list))
        elif tag=="A":
            s,attempt,status,stages,solves,n=map(int,fields)
            require(int(mode)==s and attempt==1 and status==0 and mode not in measure,"unaccepted solve")
            measure[mode]=dict(stages=stages,linearizations=solves,points=n)
        elif tag=="Z":
            a,b,c=map(float,fields)
            require(0<=a<=2 and b<=.005000000000001,"motion")
            bounds[mode]=dict(motion_voxels=a,position_surface_mm=b*1000,budget_ratio=c)
        else:
            s=int(fields[0])
            require(tag in "BGFSJVIPQ","record kind")
            n=3 if tag in "FSJ" else 1
            row=tuple(map(int,fields[1:n+1]))+tuple(map(float,fields[n+1:]))
            require(all(map(math.isfinite,row)),"finite")
            if n==1:
                require(len(row)==15,"body record")
                row=row[:11]+(0.,0.,0.)+row[11:]
            else:require(len(row)==20,"contact record")
            modes[mode][s][tag].append(row)
    require(list(hist)==list(range(35)) and set(modes)=={"native","-1","2","3"},"controls")
    require(modes["native"]==modes["-1"],"detached discovery/hydration/resolution differs from native")
    return pair,shapes,hist,modes,measure,bounds


def verify_block(shapes,d):
    force=np.zeros((len(shapes)+1,3));torque=force.copy()
    complementarity=disk=cone=friction=terminal=kinetic=0.
    members=set();points=0
    for old,seed,solved in zip(*(d[k]for k in "FSJ"),strict=True):
        require(old[:6]==seed[:6]==solved[:6] and old[7:16]==seed[7:16]==solved[7:16],"changed row")
        if not seed[6]:continue
        points+=1
        a,b,_,gap,target=solved[:5]
        if gap>0:target=-gap/H
        n=np.array(solved[7:10])
        lam=solved[16];t=np.array(solved[17:20])
        j=lam*n+t
        slip=np.zeros(3)
        for i,k in enumerate((a,b)):
            if not k:continue
            members.add(k)
            sign=1 if i==0 else -1
            z=d["V"][k]
            r=rotation(z)@(solved[10+3*i:13+3*i]-shapes[k]["local_com"])
            force[k]+=sign*j;torque[k]+=sign*np.cross(r,j)
            slip+=sign*(z[5:8]+np.cross(z[8:11],r))
        vn=slip@n
        vt=slip-vn*n
        complementarity=max(complementarity,abs(vn-target) if lam>0 else target-vn)
        cone=max(cone,-lam,np.linalg.norm(t)-.7*lam,abs(t@n))
        # Different projected-gradient scale from the production polish.
        tangent=t-100*vt
        if np.linalg.norm(tangent)>.7*lam:tangent*=.7*lam/np.linalg.norm(tangent)
        disk=max(disk,np.linalg.norm(tangent-t)/100)
        friction=max(friction,t@vt)
        terminal+=j@slip
    discrepancy=0.
    for k in members:
        g,v=d["G"][k],d["V"][k]
        r=rotation(g)
        inertia=r@shapes[k]["inertia"]@r.T
        delta=lambda i:np.subtract(v[i:i+3],g[i:i+3])
        discrepancy=max(discrepancy,np.linalg.norm(force[k]-g[1]*delta(5)),
                        np.linalg.norm(torque[k]-inertia@delta(8)))
        def energy(z):
            a,b=np.array(z[5:8]),np.array(z[8:11])
            return .5*(g[1]*(a@a)+b@inertia@b)
        kinetic+=energy(v)-energy(g)
    require(complementarity<1e-8 and disk<1e-8 and cone<1e-9 and friction<1e-8
            and terminal<=1e-8 and kinetic<=1e-8 and discrepancy<1e-8,"residual or work")
    return dict(members=sorted(members),verified_points=points,linear_or_angular_impulse_error=discrepancy,
                normal_residual_m_s=complementarity,tangent_residual_m_s=disk,
                cone_excess_Ns=cone,positive_friction_work_J=friction,terminal_work_J=terminal,
                delta_K_J=kinetic)


def geometry(shapes,states,pair):
    bounds={};floor=0.
    for k,v in shapes.items():
        z=states[k]
        corners=(.1*v["occupied_voxels"][:,None,:]+CORNERS-v["local_com"])@rotation(z).T+z[2:5]
        lo=corners.min(axis=(0,1))
        bounds[k]=(lo,corners.max(axis=(0,1)))
        floor=max(floor,-lo[1])
    top=0.;selected=None
    for a,b in combinations(shapes,2):
        if (a,b)!=pair and (np.any(bounds[a][1]<bounds[b][0]) or np.any(bounds[b][1]<bounds[a][0])):
            continue
        geo=Geometry([shapes[a],shapes[b]])
        poses=[states[a],states[b]]
        depth=geo.at(poses)["depth"]
        if (a,b)==pair:
            vertex_check(geo,poses,depth)
            selected=depth
        top=max(top,depth)
    require(selected is not None,"missing measured pair")
    return dict(pair_mm=round(1000*selected,9),max_dynamic_mm=round(1000*top,9),floor_mm=round(1000*floor,9))


def evaluate(folder,name):
    path=folder/(name+".trial")
    pair,shapes,hist,modes,measure,bounds=parse(path)
    base=folder.parent/"r6g"/(("source" if name=="alone" else name)+"-stock-"+
                             ("full" if name=="source" else "one")+".trace")
    ref=verify.Trial(base.read_text())
    ids={k:v["id"]for k,v in shapes.items()}
    if name!="source":
        require(ref.initial==hist[0] and all(v.state_hash==hist[t] for t,v in ref.steps.items()),"native hashes")
    for k,j in ids.items():
        q=modes["native"][3]["Q"][k]
        end=tuple(map(float,ref.bodies[34,j].split(",")[4:]))
        require(q[2:5]+q[14:]+q[5:11]+(q[1],)==end,"native pose")
    result=dict(sha256=sha(path),ids=list(ids.values()),watched=[ids[i]for i in pair],response={})
    reference=modes["native"]
    for mode in ("-1","2","3"):
        trial=modes[mode]
        report=dict(bounds=bounds[mode])
        if mode!="-1":
            s=int(mode);d=trial[s]
            require(all(trial[j]==reference[j] for j in range(s))
                    and all(d[k]==reference[s][k]for k in "BGF"),"noncausal difference")
            facts=verify_block(shapes,d)
            require(facts["verified_points"]==measure[mode]["points"],"seed mask")
            report["solve"]={**measure[mode],**facts}
        for s in (2,3):
            for v,w in zip(trial[s]["V"][1:],trial[s]["I"][1:],strict=True):
                q=move(v,1)
                require(max(abs(a-b)for a,b in zip(q[2:5]+q[14:],w[2:5]+w[14:]))<1e-12,"integration")
            for tag in ("I","Q"):
                report[f"{s}{tag}"]=geometry(shapes,trial[s][tag],pair)
        result["response"][mode]=report
    return result


def main(d):
    data={name:evaluate(d,name)for name in CASES_I}
    print(json.dumps(dict(scope="One offline response only. Second projected discovery at s=3 is stock when s=2 is changed.",
          sources={file:sha(d/file)for file in ("control.cpp","shadow_generated.hpp")},
          cases=data),indent=2,allow_nan=False))


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    main(p.parse_args().folder.resolve())
