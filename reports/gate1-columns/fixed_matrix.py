#!/usr/bin/env python3
"""Reconcile the R9 fresh matrix with the archived gate; no timing substitutions."""
import argparse
import csv
import io
import json
import math
from pathlib import Path
from statistics import median

import fixed_samples as samples
from fixed_checks import audit, canonical, identical, queue, read, CAPACITY
from fixed_runs import R4B
from live_gate import (analyze, close, digest, guard, key, negative_controls,
                       require, ROOT, verify)


def ns(row,k="physics_ms"):
    v=float(row[k])*1_000_000
    require(math.isfinite(v) and v>=0 and abs(v-round(v))<1e-5,"not whole nanoseconds")
    return round(v)


def windows(rows):
    return dict(all=rows,crowded=rows[35:65],active=[r for r in rows if int(r["active"])>0])


def phases(rows):
    keys=("broadphase_ms","narrowphase_ms","solver_ms")
    columns={k.removesuffix("_ms"):sum(ns(r,k) for r in rows) for k in keys}
    columns["other"]=sum(ns(r) for r in rows)-sum(columns.values())
    require(columns["other"]>=0,"overlapping clocks")
    return {k:round(v/(len(rows)*1_000_000),7) for k,v in columns.items()}


def telemetry(job,m,a,cost,rows,obs):
    outer="step_return_ms" in rows[0]
    groups=windows(rows)
    inner={k:samples.times([ns(r) for r in part]) for k,part in groups.items()}
    outside={}
    if outer:
        delays=[ns(r,"step_return_ms")-ns(r) for r in rows]
        require(min(delays)>=0,"caller time shorter than inner time")
        for k,part in groups.items():
            outside[k]=samples.times([ns(r,"step_return_ms") for r in part])
        for k in ("median","p95","p99","max"):
            require(close(outside["all"][k+"_ms"],a["step_return_ms"][k]),"return quantile "+k)
    engine=inner["all"]["miss"]==0
    return_ok=outside["all"]["miss"]==0 if outside else None
    require(a["timing_pass"]==engine and a["pass"]==(engine and obs["strict_physics"]),"gate mismatch")
    return dict(id=job.name,inner=inner,caller=outside,
        peak_tick=max(range(1,361),key=lambda i:ns(rows[i-1])),
        passed_measured_clocks=engine and return_ok is not False,
        strict_gate=a["pass"] and return_ok is not False,exit=cost["status"],
        manifest_sha256=cost["files"][".manifest.json"],bundle_sha256=digest(cost["files"]),
        peak_engine=a["peak_engine_memory_bytes"],peak_rss=a["peak_process_rss_bytes"],
        oracle_ms=a["independent_oracle_total_ms"],reset_ms=a["reset_ms"],
        wall_s=round(m["wall_s"],6),child_user_s=round(cost["user_s"],6),
        child_system_s=round(cost["sys_s"],6),start_utc=m["start_utc"],end_utc=m["end_utc"])


def samples_csv(primary):
    out=io.StringIO()
    writer=csv.DictWriter(out,fieldnames=samples.FIELDS,lineterminator="\n")
    writer.writeheader()
    for t in range(360):
        row=primary["B",0][t]
        record=dict(tick=t+1,active_after=row["active"],pairs=row["narrowphase_pair_calls"],
                    solver_rows=row["total_contact_rows"],state_hash=row["state_hash"])
        for i in samples.PAIRS:
            for b in "BF":
                record[f"{b}{i}_ns"]=ns(primary[b,i][t])
            for clock,k in (("R","step_return_ms"),("N","narrowphase_ms"),("S","solver_ms")):
                record[f"{clock}{i}_ns"]=ns(primary["F",i][t],k)
        writer.writerow(record)
    return out.getvalue().encode("ascii")


def contrast(primary):
    phases_ms={}
    for window in ("all","crowded","active"):
        phases_ms[window]={}
        for build in "BF":
            parts=[phases(windows(primary[build,i])[window]) for i in samples.PAIRS]
            phases_ms[window][build]={k:round(median(p[k] for p in parts),7) for k in parts[0]}
    return phases_ms


def challenges(first,m,a,job,rows):
    negative_controls(rows)
    require(guard(rows),"positive")
    require(not guard(rows[:18]+[rows[19],rows[18]]+rows[20:]),"swapped ticks")
    changed=rows.copy()
    changed[89]=dict(changed[89],state_hash=str(int(rows[89]["state_hash"])^1))
    require(digest(canonical(changed))!=first,"canonical state mutation")
    swapped=dict(m,binary_unchanged_during_run=False)
    from fixed_runs import manifest_check
    for bad in (swapped,dict(m,execution_policy="ordinary"),dict(m,observer_sha256={}),
                dict(m,command=m["command"][:-1]),dict(m,worktree_status="modified")):
        try:manifest_check(job,bad,a)
        except SystemExit:continue
        raise ValueError("incorrect metadata passed")
    return ["live_gate.negative_controls","swapped_ticks","state_bit","changed_binary","wrong_policy",
            "missing_observer","horizon_flag_removed","dirty_checkout","deadline_equality"]


def summarize(folder,out):
    definition,jobs=queue(folder,"matrix")
    old=read(R4B)["modes"]
    stock_ref=verify.references()
    references={"stock":ROOT/"reports/cycle6-attempt2-t1.csv",
                "block":folder/"prp02-r9-pair-h-1-0-b.csv"}
    data,versions,trajectory,probes,caps,activity,peak_files={},{},{},{},{},{},{}
    primary={}
    primary_one={}
    last=""
    for job in jobs:
        prefix=folder/job.name
        m,a,cost,rows,work,peaks,signature=audit(folder,job,definition)
        mode="block" if job.horizon else "stock"
        require(m["start_utc"]>=last,"serial order "+job.name)
        last=m["end_utc"]
        identical(versions,job.build,signature,"signature")
        obs,_,_,records=analyze(prefix,references[mode],mode,job.n,horizon=True)
        require(rows==records,"CSV readers differ")
        expected=old[mode]["physics"].copy()
        full_obs=obs.pop("observations_sha256")
        old_obs=expected.pop("observations_sha256")
        require(obs==expected,"physical result differs from published "+mode+" "+job.name)
        if job.build!="F":
            require(full_obs==old_obs,"work drift in old policy")
        if not job.horizon:
            require({int(r["tick"]):key(r) for r in rows}==stock_ref,"stock replay")
        kind=mode+"-"+("fixed" if job.build=="F" else "ordinary")
        identical(probes,kind,dict(non_timing_sha256=full_obs,counts=work),"physical/work counters")
        identical(peak_files,mode,peaks,"static reproductions")
        identical(trajectory,mode,dict(**obs,canonical_sha256=digest(canonical(rows))),"canonical observations")
        if job.build=="F":
            cap=a["research_fixed_work"]
            caps[mode+str(job.n)]={k:cap[k] for k in CAPACITY}
        data[job.name]=telemetry(job,m,a,cost,rows,obs)
        if job.series=="pair":
            if job.n==8:
                primary[job.build,job.index]=rows
                if job.index==0 and job.build=="F":
                    negatives=challenges(trajectory[mode]["canonical_sha256"],m,a,job,rows)
            elif job.n==1:primary_one[job.build]=sum(map(ns,rows))
        activity[mode]=sum(int(r["active"])>0 for r in rows)
    require(versions["F"]["source_tree_inputs"]==versions["O"]["source_tree_inputs"] and
            all(len({digest(x[k]) for x in versions.values()})==1 for k in ("affinity","cpu","compiler")),
            "input, platform or affinity drift")
    require(probes["block-fixed"]["counts"]["sdf_queries"]==56030176 and
            probes["block-ordinary"]["counts"]["sdf_queries"]==78655499,"handoff query agreement")
    raw=samples_csv(primary)
    eight=samples.analyze(raw)
    one=primary_one["F"] / primary_one["B"]
    if out:
        if out.exists():
            require(out.read_bytes()==raw,"existing matched CSV differs; not replacing")
        else:
            with out.open("xb") as f:f.write(raw)
    clocks=list(data.values())
    group={k:dict(count=len(clocks),total=round(sum(q[k] for q in clocks),6))
           for k in ("wall_s","child_user_s","child_system_s")}
    return dict(scope="Fresh serial R9 vs the pre-native R7H revision, R4B physics and stock. "
              "B not O is the timing baseline. Ratios grade a benefit, not the strict 4.5 ms maximum. "
              "Caller available in R9 horizon only. RSS/engine in bytes. Control clocks are observations only.",
              definition=definition,versions=versions,strict_passes=sum(q["strict_gate"] for q in clocks),
              timing_passes=sum(q["passed_measured_clocks"] for q in clocks),eight=eight,
              mean_ratio_one=round(one,9),passes_benefit=eight["primary_eight"] and one<=1.,
              worst_fixed_pair8_ms=max(max(ns(r,"step_return_ms") for r in primary["F",i])
                                        for i in samples.PAIRS)/1e6,
              median_of_run_phase_means_ms=contrast(primary),active_post_tick_counts=activity,
              fixed_capacity=caps,trajectory=trajectory,peaks=peak_files,work=probes,
              negatives=negatives,cost=group,runs=clocks)


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("directory",type=Path)
    p.add_argument("--samples",type=Path,help="save primary clocks or verify an existing sample")
    a=p.parse_args()
    print(json.dumps(summarize(a.directory,a.samples),sort_keys=True,separators=(",",":"),allow_nan=False))
