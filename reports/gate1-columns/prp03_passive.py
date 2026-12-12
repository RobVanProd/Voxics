#!/usr/bin/env python3
"""P1: frozen measurements from the P0 physics observer only."""
import argparse
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path

import numpy as np
from prp03_tape import P0, LABELS, require

# Header, State, Row, Danger from prp03_tape.hpp (native doubles).
STATE = np.dtype([("mass","d"),("pos","3d"),("v","3d"),("w","3d"),("inertia","(3,3)d"),
                  ("inv","(3,3)d"),("vs","3d"),("ws","3d"),("k0","d"),("ki","d"),("kq","d"),("yq","d")])
ROW = np.dtype([("a","d"),("b","d"),("gap","d"),("ra","3d"),("rb","3d"),("n","3d"),("warm","d"),
                ("wt","3d"),("applied","d"),("tangent","3d"),("solved","d"),("st","3d"),("disk","d")])
DANGER = np.dtype([(k,"d") for k in "a b n kept closing gaplo gaphi old raw1 kept1 raw2 kept2 radius_h".split()])
H = 1/240.
G = np.array([0.,-9.81,0.])
U = .1
QUANTUM = U*.25
MARGIN = U*.05
SLOP = .0015


def frames(path):
    data = np.memmap(path, mode="r", dtype="d")
    off = 0
    def get(count, dtype):
        nonlocal off
        n = count*(dtype.itemsize//8)
        sub = data[off:off+n].view(dtype).view(np.ndarray)
        off += n
        return sub
    for tick in range(1,361):
        for substep in range(4):
            t, s, n, nr, npair = map(int, data[off:off+5])
            off += 5
            require(t==tick and s==substep and n==217 and min(nr,npair)>=0, "tape header")
            yield t,s,get(n,STATE),get(nr,ROW),get(npair,DANGER)
    require(off==len(data), "trailing bytes")


def dot(x,y):
    return np.einsum("...i,...i->...",x,y)


def state_hash(path):
    trace = [line.split(",") for line in path.read_text().splitlines()]
    words = [int(r[1] if r[0]=="I" else r[2]) for r in trace if r[0] in ("I","H")]
    require(len(words)==361,"incomplete trace")
    return sha256(b"".join(w.to_bytes(8,"little") for w in words)).hexdigest()


def relative(v,w,r,a,b):
    return v[a]+np.cross(w[a],r["ra"])-v[b]-np.cross(w[b],r["rb"])


def alerts(path, key):
    census = Counter()
    samples = []
    target = {"i1":(113,149),"i5":(137,173)}.get(key)
    for t,s,z,r,p in frames(path):
        potential = ((p["raw1"]>QUANTUM) & (p["kept1"]<=QUANTUM))
        early = ((p["raw2"]>QUANTUM) & (p["kept2"]<=QUANTUM) & (p["old"]>0)
                 & (p["gaplo"]>0) & (p["gaphi"]<=MARGIN))
        census["dynamic"] += len(p)
        census["uncovered"] += int(np.count_nonzero(potential))
        census["early"] += int(np.count_nonzero(early))
        consider = potential & (p["gaphi"]<=0)
        if target and t==34 and s in (2,3):
            consider |= (p["a"]==target[0]) & (p["b"]==target[1])
        for pair in p[consider]:
            a,b = int(pair["a"]),int(pair["b"])
            rows = r[(r["a"]==a)&(r["b"]==b)]
            if not len(rows):
                continue
            require(len(rows)==pair["kept"] and pair["n"]>=pair["kept"] and
                    all(pair["raw"+k]>=pair["kept"+k]-1e-12 for k in ("1","2")), "patch bounds")
            v = relative(z["v"],z["w"],rows,a,b)
            speed = dot(v,rows["n"])
            close = (speed<0)&(rows["warm"]==0)
            separate = (speed>0)&(rows["warm"]>0)
            turnover = bool(np.any(close) and np.any(separate))
            hazard = bool(pair["raw1"]>QUANTUM and pair["kept1"]<=QUANTUM and pair["gaphi"]<=0)
            census["loaded_turn"] += int(hazard and turnover)
            alert = bool(hazard and turnover and pair["kept1"]+MARGIN <= QUANTUM)
            if alert or (target==(a,b) and t==34 and s in (2,3)):
                census["alerts"] += int(alert)
                samples.append(dict(t=t,s=s,pair=[a,b],alert=alert,open_loaded=int(np.sum(separate)),
                                    closing_cold=int(np.sum(close)),warm_Ns=float(np.sum(rows["warm"])),
                                    load_moving_apart_Ns=float(np.sum(rows["warm"][separate])),
                                    survey_mm={k:float(1000*pair[k]) for k in (
                                        "raw1","raw2","kept1","kept2","gaplo","gaphi","radius_h")}))
    return dict(census=dict(census),samples=samples)


def linkage(path, k):
    # Labels identify outcomes of the baseline, never conditions in the solver.
    roots = [27,28,34] if k.startswith("i4") else [1,7,13]
    ids = np.array([x+36*h for x in roots for h in range(6)])
    traces = {}
    values = []
    largest = 0.
    for t,s,z,r,_ in frames(path):
        if t<35:
            continue
        # Select the same 18 throughout to prevent membership motion from
        # becoming energy. Include exchanges on unilateral boundary rows.
        left,right = (np.isin(r[name],ids) for name in ("a","b"))
        mask = left|right
        rows = r[mask]
        left,right = left[mask],right[mask]
        a,b = rows["a"].astype(int),rows["b"].astype(int)
        side = (a!=0)&(a%36!=b%36)
        for j in np.flatnonzero(side & (rows["solved"]>0)):
            traces.setdefault(str(a[j])+"/"+str(b[j]),[t,s])
        # Inputs are pre-gravity; all row endpoints are awake (or plane).
        vf = z["v"]+(z["mass"]>0)[:,None]*(H*G)
        mid = (vf+z["vs"])*.5
        spin = (z["w"]+z["ws"])*.5
        rel = (mid[a]+np.cross(spin[a],rows["ra"]))*left[:,None] \
             -(mid[b]+np.cross(spin[b],rows["rb"]))*right[:,None]
        solved = rows["n"]*rows["solved"][:,None]+rows["st"]
        work = dot(solved,rel)
        touched = np.intersect1d(ids,np.r_[a,b])
        q = z[touched]
        delta = (q["mass"]*(dot(q["vs"],q["vs"])-dot(vf[touched],vf[touched]))+
                 np.einsum("ij,ijk,ik->i",q["ws"]-q["w"],q["inertia"],q["ws"]+q["w"]))/2
        largest = max(largest,abs(float(np.sum(work)-np.sum(delta))))
        q = z[ids]
        delta_k = q["kq"]-q["k0"]
        delta_u = q["mass"]*9.81*(q["yq"]-q["pos"][:,1])
        corr = q["mass"]*9.81*(q["yq"]-q["pos"][:,1]-q["vs"][:,1]*H)+q["kq"]-q["ki"]
        values.append([t,s,np.sum(delta_k),np.sum(delta_u),np.sum(corr),
                       np.sum(work[side]),np.sum(rows["solved"][side]),
                       np.max(np.linalg.norm(q["vs"],axis=1)),np.max(np.linalg.norm(q["ws"],axis=1))])
    require(largest<1e-8, "work audit")
    m = np.array(values)
    stats = {}
    for lo,hi in ((35,44),(45,59),(60,99),(100,159),(160,239),(240,300),(301,360)):
        x=m[(lo<=m[:,0])&(m[:,0]<=hi)]
        require(len(x)==4*(hi-lo+1), "window")
        stats[str(lo)+"-"+str(hi)] = dict(zip(
            ("delta_K_J","delta_U_J","position_J","side_J","side_normal_Ns","speed_m_s","spin_rad_s"),
            [float(y) for y in np.r_[np.sum(x[:,2:7],axis=0),np.max(x[:,7:],axis=0)]]))
    return dict(roots=roots,first_positive=traces,work_closure_J=largest,windows=stats)


def main(folder):
    report={}
    baseline=json.loads(P0.read_text())["runs"]
    for key in [*LABELS,"i4-awake","i7-awake"]:
        path = folder/(key+".tape")
        trajectory = state_hash(folder/(key+".trace"))
        h = sha256()
        with path.open("rb") as stream:
            for block in iter(lambda:stream.read(1024*1024),b""):
                h.update(block)
        result = dict(tape=h.hexdigest(),states=trajectory)
        if key in baseline:
            require(trajectory==baseline[key]["states"], "P0 changed "+key)
            result["impact"]=alerts(path,key)
        if key.startswith(("i4","i7")):
            result["linked"]=linkage(path,key)
        report[key]=result
    print(json.dumps(report,sort_keys=True,indent=2,allow_nan=False))


if __name__=="__main__":
    arg=argparse.ArgumentParser(description=__doc__)
    arg.add_argument("folder",type=Path)
    main(arg.parse_args().folder)
