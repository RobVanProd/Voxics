#!/usr/bin/env python3
"""R9 fixed-work falsification: active physics, additional seeds, separate observations and corners."""
import argparse
from hashlib import sha256
import json
from pathlib import Path

import fixed_corner
from fixed_checks import audit, canonical, digest, identical, queue, read
from fixed_runs import R4B, R6F, ROOT, SEEDS
from live_gate import CONTROL, key, parse, peak, physical, require, TAGS, verify
import no_sleep


def peak_pair(folder,job):
    return fixed_corner.pair(*(read(folder/(job.name+"-peak-"+kind+".json")) for kind in ("sat","floor")))


def observe(matrix,proof):
    definition,jobs=queue(matrix,"matrix")
    old=read(R4B)["observer"]
    common={}
    reports={}
    for policy,b in (("ordinary","O"),("fixed","F")):
        job=next(j for j in jobs if j.build==b and j.n==4 and j.horizon)
        _,a,_,rows,_,_,_=audit(matrix,job,definition)
        folder=proof/("reduced-"+policy)
        raw=(folder/"full-4.trace").read_bytes()
        trial,events,body=parse(raw)
        require(trial.initial==int(a["initial_state_hash"]) and len(trial.ids)==216 and
                {int(r["tick"]):key(r) for r in rows}==trial.steps and
                all(events[int(r["tick"])][k]==int(r["block_"+k]) for r in rows for k in TAGS),
                "full observer mismatch "+policy)
        if b=="O":
            require(sha256(raw).hexdigest()==old["full_SHA256"],"ordinary observer differs from archived R4B")
        identical(common,"physical_sha256",sha256(body.encode()).hexdigest(),"full physical capture")
        identical(common,"semantic_dispatch",digest([{k:d[k] for k in TAGS[:-2]}
                                                      for d in events.values()]),"semantic dispatch")
        ids={}
        for name in verify.PROJECTIONS:
            control,_,_=parse((folder/(name+"-1.trace")).read_bytes())
            cropped=trial.projection(control.ids,len(control.steps))
            require(cropped==control.projection(control.ids,len(control.steps)) and
                    digest(cropped)==old["controls"][name]["SHA256"],"changed projected motion "+name)
            ids[name]=digest(cropped)
        identical(common,"projections",ids,"controls")
        reports[b]=sha256(raw).hexdigest()
    return dict(**common,full=reports,bodies=216,ticks=360)


def no_sleep_check(folder,declared):
    oracle=read(ROOT/"reports/prp02/r4b-nosleep.json")["modes"]["block"]
    definition,jobs=queue(folder,"awake")
    require(definition["binaries"]==declared["binaries"],"no-sleep executables differ")
    common={}
    versions={}
    for job in jobs:
        _,a,cost,rows,work,peaks,source=audit(folder,job,definition)
        trial=no_sleep.summarize(folder/job.name,"block",horizon=True)
        clean={k:v for k,v in trial.items() if not k.endswith("_sha256")}
        require(json.loads(json.dumps(clean))=={k:v for k,v in oracle.items() if not k.endswith("_sha256")},
                "no-sleep vs archived R4B")
        require(a["fixture_eligible"] is False and not a["pass"] and
                all(int(r["sleeping"])==0 for r in rows),"invalid no-sleep run")
        identical(common,"initial",a["initial_state_hash"],"initial")
        identical(common,"physical",digest(canonical(rows)),"no-sleep physical observations")
        identical(common,"peaks",peaks,"no-sleep geometries")
        identical(common,"results",clean,"no-sleep")
        versions[job.build]=dict(query_count=work["sdf_queries"],inputs=source["source_tree_inputs"],
                          bundle=digest(cost["files"]),child_user_s=cost["user_s"],wall_s=_wall(folder,job))
    return dict(**common,details=versions)


def _wall(folder,job):
    return round(read(folder/(job.name+".manifest.json"))["wall_s"],6)


def transfer_checks(folder,declared):
    oracle=read(R6F)
    require(oracle["seeds"]==SEEDS and oracle["repeat_index"]==1,"seed set")
    definition,jobs=queue(folder,"transfer")
    require(definition["binaries"]==declared["binaries"],"transfer executables differ")
    outcome,by_run,counts,corners={},{},{},{}
    rejected=0
    for job in jobs:
        mode="horizon" if job.horizon else "stock"
        ident=f"{job.index}-{mode}"
        expected=oracle["runs"][str(job.n)][str(job.index)][mode]
        m,a,cost,rows,work,peaks,_=audit(folder,job,definition)
        require(all(a[k]==v for k,v in CONTROL.items() if k not in ("seed","dynamic_voxels")) and
                abs(a["fixed_dt_s"]-1/60)<1e-12 and a["fixture_eligible"] and
                a["contact_coherence"]["warm_hits"]==sum(int(r["warm_hits"]) for r in rows) and
                a["contact_coherence"]["solver_rows"]==sum(int(r["total_contact_rows"]) for r in rows),
                "modified constants or contact counters")
        result=physical(rows)
        require(result["guard"] and result["interaction"],"unsafe transfer")
        checks=all(result.values())
        hashes=[int(a["initial_state_hash"]),*(int(r["state_hash"]) for r in rows)]
        def trajectory(words):return sha256(b"".join(w.to_bytes(8,"little") for w in words)).hexdigest()
        for t in (0,34,300,360):
            wrong=hashes.copy()
            wrong[t]^=1<<(t%64)
            require(trajectory(wrong)!=expected["trajectory"],"one-bit fault accepted")
            rejected+=1
        t=peak(rows,"oracle_max_overlap_m")[1]
        record=dict(trajectory=trajectory(hashes),guard=True,physical=checks,sleep=result["sleep"],
                    penetration=all(result[k] for k in ("sat","floor","anchor")),
                    sleep300=int(rows[299]["sleeping"]),sleep360=int(rows[-1]["sleeping"]),
                    first_sleep_tick=next((i for i,r in enumerate(rows,1) if int(r["sleeping"])==216),0),
                    peak_tick=t,peak_pair=[int(rows[t-1]["oracle_body_"+k]) for k in "ab"],
                    warm=sum(int(r["warm_hits"]) for r in rows),rows=sum(int(r["total_contact_rows"]) for r in rows),
                    overruns=sum(int(r["discovery_envelope_exceedances"]) for r in rows))
        for col,field,scale in (("sat_mm","oracle_max_overlap_m",1000),("floor_mm","floor_intrusion_m",1000),
                                ("solver_mm","max_penetration_m",1000),("motion_voxels","max_actual_motion_ratio",1)):
            record[col]=round(scale*peak(rows,field)[0],8)
        if job.horizon:
            record["jobs"]={k:sum(int(r["block_"+k]) for r in rows) for k in expected["jobs"]}
            require(all(a["research_contact_blocks"][k]==v for k,v in record["jobs"].items()),
                    "contact blocks")
        require(all(expected[k]==v for k,v in record.items()) and
                record["sleep"]==a["sleeping_pass"] and record["penetration"]==a["penetration_pass"],
                "transfer differs from archived R6F "+job.name)
        if ident not in corners:
            corners[ident]=peak_pair(folder,job)
        identical(outcome,ident,dict(**record,snapshots=peaks,canonical=digest(canonical(rows))),
                  "transfer outcome")
        identical(counts,ident+"-"+job.build,digest(work),"transfer workload")
        by_run[job.name]=dict(bundle=digest(cost["files"]),work=work["sdf_queries"],
                              child_user_s=round(cost["user_s"],6),wall_s=round(m["wall_s"],6))
    result_counts={m:{k:sum(outcome[f"{i}-{m}"][k] for i in range(8)) for k in ("physical","sleep","penetration")}
                   for m in ("stock","horizon")}
    require(all(oracle["counts"][m][k]==n for m,d in result_counts.items() for k,n in d.items()),
            "aggregate transfer scores")
    return dict(seeds=SEEDS,repeated=1,counts=result_counts,cases=outcome,corners=corners,receipts=by_run,
                rejected_hash_mutations=rejected)


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("matrix",type=Path)
    p.add_argument("proof",type=Path)
    p.add_argument("awake",type=Path)
    p.add_argument("transfer",type=Path)
    args=p.parse_args()
    definition,jobs=queue(args.matrix,"matrix")
    original={}
    for job in jobs:
        if job.build=="F" and job.n==4:
            audit(args.matrix,job,definition)
            original["horizon" if job.horizon else "stock"]=peak_pair(args.matrix,job)
    require(len(original)==2,"original snapshots")
    print(json.dumps(dict(scope="Physical holdouts on frozen R9, not performance. Peak corroboration covers "
                    "only saved pairs/times, with corner projections independent from the runtime SAT implementation.",
                    observer=observe(args.matrix,args.proof),awake=no_sleep_check(args.awake,definition),
                    corner_controls=fixed_corner.challenge(),original=original,
                    transfer=transfer_checks(args.transfer,definition)),sort_keys=True,
                    allow_nan=False,separators=(",",":")))


if __name__=="__main__":main()
