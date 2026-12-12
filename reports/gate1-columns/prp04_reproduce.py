"""Check the C0 baseline against A, publish sparse evidence for the C1 diagnosis."""
from argparse import ArgumentParser
from pathlib import Path
import json
from collections import Counter
from math import fsum
import numpy as np

from fixed_runs import ROOT, sha, require
from prp03_live import collect
from prp04_shapes import Scene, angle, crossed, near, read


def load(path):
    return json.loads(path.read_text())


def reference(folder):
    results={}
    binary=None
    prior=ROOT/"reports/prp03/physics"
    for name in ("nine","transfer"):
        expected=load(prior/("a-"+name+".json"))
        for k,x in expected["cases"].items():
            r,history=collect(folder,k,4,"rub",False,True,run=False)
            require(r["states"]==x["states"] and r["peaks"]==x["peaks"] and
                    r["sleeping"]==x["sleep"] and r["physical"]==all(x["checks"].values()) and
                    len(history)==361,"not A: "+k)
            if binary is None:
                binary=r["cost"]["binary"]
            require(r["cost"]["binary"]==binary,"mixed binaries")
            results[k]=dict(states=r["states"],peaks=r["peaks"],sleep=r["sleeping"],
                            physical=r["physical"],cost=r["cost"],start=r["utc"],t34=r["t34_ms"],
                            replay=r["replay"],times_unisolated_ms=r["work"]["times_ms"])
    return dict(cases=results,binary=binary,cpu_s=fsum(x["cost"]["cpu_s"] for x in results.values()))


def cone(scene,t,s):
    stats=scene.select("N",t,s)
    require(len(stats)==1,"not a unique call")
    st=stats[0]
    data=dict(zip("queries raw kept spec_rejected pen_rejected invalid recovered unrecovered projection_failure saturated outside".split(),
                  map(int,st[1:]),strict=True))
    raw=scene.select("R",t,s)
    require(len(raw)==data["raw"] and sum(int(r[0]) for r in raw)==data["kept"],"raw count")
    sample=scene.select("S",t,s)
    counts=Counter()
    smallest=180.
    for p in sample:
        mask=int(p[2])
        u,v=angle(mask,np.array(p[15:18],float)),angle(mask,np.array(p[18:21],float))
        require((u<=5)==bool(int(p[7])) and (v<=5)==bool(int(p[8])),"cone disagreement")
        smallest=min(smallest,v)
        if v>5:
            if float(p[6])>=0:
                counts["spec_rejected"]+=1
            elif int(p[3]) or float(p[5])>=0 or u>5:
                counts["pen_rejected"]+=1
            else:
                counts["compatible_retry"]+=1
        else:
            counts["direct"]+=1
    require(all(counts[k]==data[k] for k in ("spec_rejected","pen_rejected")) and
            counts["compatible_retry"]==data["recovered"]+data["unrecovered"],"rejection accounting")
    data.update(in_range_samples=len(sample),min_projected_angle_deg=smallest if sample else None,
                direct_accepted=counts["direct"],margin_m=float(st[0]))
    return data


def fast(scene,t,s):
    a,b=scene.pair(t,s)
    raw=scene.select("R",t,s)
    results=[]
    for kept,id_,gap,*v in raw:
        n,u,w=np.array(v,float).reshape(3,3)
        va,vb=a.velocity(a.point(u)),b.velocity(b.point(w))
        speed=float(n@(va-vb))
        results.append(dict(id=id_,speed=speed,gap_m=float(gap),pred_m=-float(gap)-speed/240,kept=bool(int(kept))))
    best=max(results,key=lambda x:x["pred_m"])
    retained=max((r for r in results if r["kept"]),key=lambda x:x["pred_m"])
    rows=scene.select("J",t,s)
    return dict(worst_raw=best,worst_kept=retained,normal_impulse_Ns=fsum(float(r[4]) for r in rows))


def late(scene,old):
    samples={}
    for t,s,stage,i,mass,*v in scene.d["L"]:
        if stage=="C" and int(s)==3:
            samples[int(t)]=np.array(v,float)
    active={t:v for t,v in samples.items() if t>300}
    fastest=max(active,key=lambda t:np.linalg.norm(active[t][3:6]))
    speed=float(np.linalg.norm(active[fastest][3:6]))
    require(abs(speed-old["speed_m_s"])<1.e-12 and int(i)==old["body"] and fastest==old["tick"],
            "tail mismatch")
    impulse_by_neighbor=Counter()
    impulse=np.zeros(3)
    for t,s,a,b,_,gap,normal,*v in scene.d["J"]:
        if int(t)>300:
            require(i==a or i==b,"unexpected impulse")
            n,d=np.array(v,float).reshape(2,3)
            impulse+=(1 if a==i else -1)*(float(normal)*n+d)
            impulse_by_neighbor[b if i==a else a]+=float(normal)
    delta=float(mass)*(samples[360][3:6]-samples[300][3:6]-np.array([0,-9.81,0]))
    err=float(np.linalg.norm(delta-impulse))
    # No assumption of connectivity or a cause from a sleep count.
    require(err<1.e-8,"unexplained linear momentum")
    return dict(body=int(i),fastest_tick=fastest,peak_speed_m_s=speed,
                displacement_m=(samples[360][:3]-samples[300][:3]).tolist(),
                contact_normal_Ns=dict(impulse_by_neighbor),impulse_Ns=impulse.tolist(),balance_error_Ns=err)


def inspect(probes,base):
    old=ROOT/"reports/prp03/physics"
    prior=load(old/"a-challenge.json")
    known=load(old/"a-coverage-read.json")["rub"]["rows"]
    out={}
    for k in ("h6","h2","h3","i5","i1","h7"):
        receipt=load(probes/(k+".json"))
        r,h=collect(base,k,4,"rub",False,True,run=False)
        csv=probes/(k+".csv")
        require(sha(csv)==receipt["file"] and sha(probes/"observe")==receipt["binary"],"bad trace")
        d=read(csv)
        require([d["I"][0][0]]+[v[1] for v in d["H"]]==h and receipt["states"]==r["states"],"passive trajectory")
        scene=Scene(d)
        require(scene.ids==sorted(r["peaks"]["pair"]),"wrong pair")
        result=dict(probe=receipt,ids=scene.ids)
        out[k]=result
        if k in ("h6","h7"):
            result["tail"]=late(scene,prior[k]["fastest_tail"])
        if k=="h7":continue
        points=[(36,2),(36,3),(37,0),(37,1),(37,2),(37,3)] if k=="h6" else [(34,2),(34,3)]
        samples={}
        for t,s in points:
            label=f"{t}.{s}"
            a,b=scene.pair(t,s)
            q=near(a,b)
            row=dict(before=q,integrated=near(*scene.pair(t,s,"I")),corrected=near(*scene.pair(t,s,"C")),
                     discovery=cone(scene,t,s))
            if row["discovery"]["kept"]:
                row["free"]=fast(scene,t,s)
            if k=="h6":
                for phase in ("before","integrated","corrected"):
                    require(abs(max(0.,-row[phase]["gap_m"])-known[label][phase]["depth_m"])<1.e-12,
                            "old vs independent cell metric "+label)
                if (t,s) in ((36,2),(36,3),(37,0)):
                    row["edges"]=crossed(a,b,q)
                expected=known[label]["discovery"]
                for x,y in (("sdf_queries","queries"),("candidate_contacts","raw"),("kept","kept")):
                    require(expected[x]==row["discovery"][y],"discovery mismatch")
            samples[label]=row
        result["samples"]=samples
        require(abs(-samples[f'{r["peaks"]["sat"][1]}.3']["corrected"]["gap_m"]-r["peaks"]["sat"][0])<1.e-12,
                "wrong independent maximum")
    return out


if __name__=="__main__":
    p=ArgumentParser(description=__doc__)
    p.add_argument("baseline",type=Path)
    p.add_argument("--probes",type=Path)
    a=p.parse_args()
    r=inspect(a.probes,a.baseline) if a.probes else reference(a.baseline)
    print(json.dumps(r,indent=2,sort_keys=True,allow_nan=False))
