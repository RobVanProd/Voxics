#!/usr/bin/env python3
"""Audit the published matched 8-worker tick clocks; no engine or old workspace required."""
import argparse
import csv
from hashlib import sha256
from io import StringIO
import json
import math
from pathlib import Path
import statistics as stats

DEADLINE_NS=4_500_000
PAIRS=range(4)
ORDER=("BF","FB","FB","BF")
CLOCKS=tuple(f"{b}{i}_ns" for i,order in enumerate(ORDER) for b in order)+tuple(f"{b}{i}_ns" for b in "RNS" for i in PAIRS)
FIELDS=("tick","active_after","pairs","solver_rows","state_hash")+CLOCKS


def check(ok,reason):
    if not ok:raise ValueError(reason)


def times(ns):
    check(ns and min(ns)>=0,"bad times")
    s=sorted(ns)
    ms=lambda x:round(x/1_000_000,7)
    return dict(ticks=len(s),miss=sum(x>=DEADLINE_NS for x in ns),mean_ms=ms(stats.mean(s)),
                median_ms=ms(stats.median(s)),p95_ms=ms(s[math.ceil(.95*len(s))-1]),
                p99_ms=ms(s[math.ceil(.99*len(s))-1]),max_ms=ms(s[-1]))


def pressure(rows):
    """Post hoc, fixed-delay arithmetic, retaining each measured caller clock."""
    def scenes(batch):
        losses={}
        for label in ("full","no_discovery","no_solver","no_discovery_or_solver","discovery_4x","both_4x"):
            flags=[]
            for row in batch:
                record=[]
                for i in PAIRS:
                    ret,narrow,solver=(row[f"{k}{i}_ns"] for k in "RNS")
                    check(min(narrow,solver)>=0 and narrow+solver<=row[f"F{i}_ns"],"phase clock")
                    removed=dict(full=0,no_discovery=narrow,no_solver=solver,
                                 no_discovery_or_solver=narrow+solver,discovery_4x=narrow,
                                 both_4x=narrow+solver)[label]
                    # Keep integer arithmetic at the strict boundary.
                    factor=3 if label.endswith("4x") else 4
                    record.append(4*ret-factor*removed>=4*DEADLINE_NS)
                flags.append(record)
            losses[label]=dict(by_pass=[sum(q) for q in zip(*flags)],
                               ticks_in_all_four=sum(all(q) for q in flags))
        return losses
    without=[r["tick"] for r in rows if all(r[f"R{i}_ns"]-r[f"N{i}_ns"]>=DEADLINE_NS for i in PAIRS)]
    tick34=dict(pairs=rows[33]["pairs"],rows=rows[33]["solver_rows"],
                solver_ms=[rows[33][f"S{i}_ns"]/1e6 for i in PAIRS])
    return dict(always_late_without_narrowphase=without,original_peak_tick=tick34,
                scope="F caller clocks only, all other elapsed time held fixed. Discovery means "
                "narrowphase_ms. Solver means solver_ms, including position work and finish. "
                "These are arithmetic diagnostics, not independent costs or hardware predictions.",
                all=scenes(rows),crowded=scenes(rows[35:65]))


def analyze(raw):
    reader=csv.DictReader(StringIO(raw.decode("ascii")))
    check(tuple(reader.fieldnames)==FIELDS,"schema")
    rows=[{k:int(v) for k,v in r.items()} for r in reader]
    check(len(rows)==360 and all(row["tick"]==t for t,row in enumerate(rows,1)),"tick coverage")
    check(sum(r["pairs"] for r in rows)==63861 and sum(r["solver_rows"] for r in rows)==231400 and
          all(0<=r["active_after"]<=216 and (r["active_after"]==0)==(r["tick"]>=140) for r in rows),
          "work/active coverage")
    sequence=sha256(json.dumps([str(r["state_hash"]) for r in rows],separators=(",",":")).encode()).hexdigest()
    check(sequence=="5b0e188473a979aa124ff6d5927cb369924b80616fa363d73022052735ea22a9",
          "not the published R4B trajectory")
    check(all(r[f"R{i}_ns"]>=r[f"F{i}_ns"] for r in rows for i in PAIRS),"clock containment")
    result={}
    windows=dict(all=rows,crowded=rows[35:65],active=[r for r in rows if r["active_after"]])
    for name,batch in windows.items():
        values={k:[r[k] for r in batch] for k in CLOCKS}
        each={k:times(v) for k,v in values.items()}
        ratios=[sum(values[f"F{i}_ns"])/sum(values[f"B{i}_ns"]) for i in PAIRS]
        check(all(x>0 for x in ratios),"invalid timing ratio")
        metrics=("mean_ms","median_ms","p95_ms","p99_ms","max_ms","miss")
        by_build={b:{k:stats.median(each[f"{b}{i}_ns"][k] for i in PAIRS) for k in metrics} for b in "BFR"}
        result[name]=dict(ticks=len(batch),ratios=[round(x,9) for x in ratios],
                          median_ratio=round(stats.median(ratios),9),wins=sum(x<1 for x in ratios),
                          passes_contrast=stats.median(ratios)<=.80 and sum(x<1 for x in ratios)>=3,
                          median_of_runs=by_build)
    check(times([DEADLINE_NS-1,DEADLINE_NS,DEADLINE_NS+1])["miss"]==2,"deadline boundary")
    return dict(scope="4 fresh matched 8-worker pairs. B = R7H; F = R9 fixed; R = same F caller stopwatch. "
                "Ratio of summed (equivalently mean) F / B inner tick times. Active counts bodies after a tick. "
                "8-worker comparison alone does not grade the 1-worker veto or strict Gate 1.",
                sha256=sha256(raw).hexdigest(),state_sha256=sequence,order=ORDER,windows=result,
                post_hoc=pressure(rows),
                primary_eight=all(result[x]["passes_contrast"] for x in ("all","crowded")),
                all_fixed_under_4_5=all(r[f"R{i}_ns"]<DEADLINE_NS for i in PAIRS for r in rows))


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("csv",type=Path)
    a=p.parse_args()
    print(json.dumps(analyze(a.csv.read_bytes()),indent=2,sort_keys=True,allow_nan=False))
