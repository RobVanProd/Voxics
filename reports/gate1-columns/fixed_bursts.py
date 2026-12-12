#!/usr/bin/env python3
"""Post-hoc burst diagnostics on R9's published caller clocks. No new timing or gate."""
import argparse
import csv
import hashlib
import io
import json
from pathlib import Path

from fixed_samples import DEADLINE_NS, PAIRS, analyze, check

INPUT=Path(__file__).resolve().parents[1]/"prp02/r9-primary.csv"
# Measure in thirds of a ns to represent both service allowances exactly.
SLICE=3*DEADLINE_NS
ALL=50_000_000


def backlog(samples,limit):
    """Conserve unused service only as recovery of past excess. Never bank it for future calls."""
    excess=[3*x-limit for x in samples]
    check(len(samples)>0 and limit>0 and min(samples)>=0,"invalid service trace")
    debt=[]
    running=0
    for x in excess:
        running=max(0,running+x)
        debt.append(running)
    # Independent all-interval enumeration: largest overcharge on any
    # suffix ending at t, with a zero-length suffix worth zero.
    prefix=[0]
    for x in excess:prefix.append(prefix[-1]+x)
    check(debt==[max(prefix[t]-prefix[i] for i in range(t+1)) for t in range(1,len(prefix))],
          "service accumulation")
    peak=max(debt)
    t=debt.index(peak)+1 if peak else 0
    begin=max(i for i in range(t+1) if prefix[t]-prefix[i]==peak)+1 if peak else 0
    resume=next((j for j in range(t+1,len(samples)+1) if debt[j-1]==0),None) if peak else 0
    return dict(at_or_above=sum(x>=0 for x in excess),ends_with_debt=sum(x>0 for x in debt),
                peak_ms=round(peak/3e6,7),peak_range=[begin,t] if peak else None,
                first_clear_after_peak=resume,end_ms=round(debt[-1]/3e6,7))


def summary(samples):
    def ms(t):return round(t/1e6,7)
    windows={}
    for length in (1,4,8,30):
        cost=[sum(samples[t:t+length]) for t in range(len(samples)-length+1)]
        start=cost.index(max(cost))+1
        windows[str(length)]=dict(span=[start,start+length-1],mean_ms=ms(max(cost)/length))
    return dict(scanned_windows=windows,crowded_mean_ms=ms(sum(samples[35:65])/30),
                slice=backlog(samples,SLICE),physics_only=backlog(samples,ALL))


def analyze_file(raw):
    check(hashlib.sha256(raw).hexdigest()=="dca757906c21e8c94fdc06899f3f502ef8d4896886e93a8077c4018bee25260a",
          "expected the archived primary CSV")
    base=analyze(raw)
    rows=list(csv.DictReader(io.StringIO(raw.decode("ascii"))))
    calls=[[int(r[f"R{i}_ns"]) for r in rows] for i in PAIRS]
    fastest=[min(t) for t in zip(*calls)]
    # Every contiguous interval in this artificial lower series must never
    # be costlier than the same interval in a real measured run.
    floor=summary(fastest)
    measured=[summary(c) for c in calls]
    check(all(all(x<=y for x,y in zip(fastest,c)) for c in calls) and
          all(floor[budget]["peak_ms"]<=run[budget]["peak_ms"] for run in measured
              for budget in ("slice","physics_only")),"envelope")
    check(floor["slice"]["at_or_above"]==base["post_hoc"]["all"]["full"]["ticks_in_all_four"],
          "wrong trace")
    # Equality misses the strict target but does not accumulate service debt.
    equal=backlog([DEADLINE_NS]*3,SLICE)
    check(equal["peak_ms"]==0 and equal["at_or_above"]==3 and not equal["ends_with_debt"],"equality")
    toy=backlog([0,6_000_000,5_000_000,3_000_000,4_000_000],SLICE)
    check(toy==dict(at_or_above=2,ends_with_debt=3,peak_ms=2.,peak_range=[2,3],
                    first_clear_after_peak=5,end_ms=0.),"idle cannot subsidize future work")
    check(backlog([17_000_000,16_000_000],ALL)["first_clear_after_peak"]==2,"fractional budget")
    return dict(scope="Post hoc arithmetic on fixed 8-worker R9 caller clocks. Slice = 4.5 ms work/tick. "
                "Physics_only = 1/60 s work/tick with all other costs zero. Debt is unfinished work "
                "in an ideal divisible service model, not displayed frame latency or a new pass criterion. "
                "Lower series chooses the fastest of four calls at each tick; not a runnable build.",
                input_sha256=hashlib.sha256(raw).hexdigest(),per_pass=measured,lower_series=floor,
                controls=["deadline equality","no advance credit","fractional schedule","all intervals"])


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--input",type=Path,default=INPUT)
    print(json.dumps(analyze_file(p.parse_args().input.read_bytes()),sort_keys=True,indent=2,allow_nan=False))
