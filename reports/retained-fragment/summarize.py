"""Audit exact native outputs, measured component cost and frozen acceptance."""
import csv
import math
import statistics as st
import sys
from collections import defaultdict

sides = (4, 12, 24)
native = ("pre_hash", "cut_hash", "step_hash", "retained_map_hash", "detached_map_hash",
          "retained_field_bricks", "detached_field_bricks")
def rows(path, pair, evidence):
    result=defaultdict(dict)
    with open(path) as csvfile:
        for row in csv.DictReader(csvfile):
            side=int(row["side"])
            mode=row["policy"]
            assert side in sides and mode in pair, row
            physical=tuple(row[key] for key in native)
            assert evidence.setdefault(side,physical)==physical, ("physics outcome or field extent drift", row)
            take=int(row["round"])
            assert take not in result[side,mode]
            result[side,mode][take]={k:int(v) for k,v in row.items() if k!="policy"}
    return result

def med(values):
    return st.median(values)/1e6

def p95(values):
    values=sorted(values)
    return values[math.ceil(.95*len(values))-1]/1e6

def non_field(row):
    return row["cut_ns"]-row["retained_field"]-row["child_field"]

def gain(a,b,key):
    return st.median(100*(key(a[i])-key(b[i]))/key(a[i]) for i in a)

def main():
    if len(sys.argv) not in (3,5):
        raise SystemExit("usage: summarize.py PAIRED-PLAIN.csv PAIRED-PHASE.csv [PRECODE-PLAIN.csv PRECODE-PHASE.csv]")
    evidence={}
    timed=rows(sys.argv[1],("legacy","guard"),evidence)
    phases=rows(sys.argv[2],("legacy","guard"),evidence)
    frozen=[rows(path,("legacy",),evidence) for path in sys.argv[3:]]
    print("side,retained_cells,pairs,plain_prior_median_ms,plain_guard_median_ms,plain_prior_p95_ms,"
          "plain_guard_p95_ms,plain_paired_gain_pct,nonfield_prior_ms,nonfield_guard_ms,nonfield_paired_gain_pct,"
          "discarded_crop_prior_ms,new_crop_validation_ms,prior_preconnect_ms,prior_postconnect_ms,prior_map_copy_ms,"
          "prior_world_copy_ms,prior_retained_field_ms,prior_child_field_ms,old_crop_writes,new_crop_writes,"
          "old_crop_surface_tests,new_crop_surface_tests,old_crop_moments,new_guard_cells,old_crop_map_bytes")
    for n in sides:
        if frozen:
            fp,fh=frozen
            assert len(fp[n,"legacy"])>=12 and len(fh[n,"legacy"])>=12
            if n==24:
                assert med(x["anchor_crop"] for x in fh[n,"legacy"].values())>=.5
        raw_a,raw_b=timed[n,"legacy"],timed[n,"guard"]
        phase_a,phase_b=phases[n,"legacy"],phases[n,"guard"]
        assert set(raw_a)==set(raw_b)==set(phase_a)==set(phase_b) and len(raw_a)>=12
        sample=phase_a[0]
        for i,a in phase_a.items():
            b=phase_b[i]
            for k in ("anchor_cells","initial_bricks","initial_bonds","post_bricks","post_bonds",
                      "loose_cells","loose_writes","retained_map_bytes"):
                assert a[k]==b[k], ("work changed",k,a,b)
            assert a["anchor_cells"]==a["anchor_writes"]==a["anchor_moments"]==n**3
            assert a["anchor_surface"]>0 and a["anchor_bytes"]>0
            assert b["anchor_writes"]==b["anchor_surface"]==b["anchor_moments"]==b["anchor_bytes"]==0
            assert b["guard_cells"]==n**3 and b["loose_writes"]==12
        raw_a_times=[x["cut_ns"] for x in raw_a.values()]
        raw_b_times=[x["cut_ns"] for x in raw_b.values()]
        improvement=gain(phase_a,phase_b,non_field)
        if n==24:
            assert improvement>=20 and med(x["anchor_crop"] for x in phase_a.values())>=.5
        old=lambda key:med(x[key] for x in phase_a.values())
        new=lambda key:med(x[key] for x in phase_b.values())
        stats=[med(raw_a_times),med(raw_b_times),p95(raw_a_times),p95(raw_b_times),
               gain(raw_a,raw_b,lambda x:x["cut_ns"]),med(map(non_field,phase_a.values())),
               med(map(non_field,phase_b.values())),improvement,old("anchor_crop"),new("anchor_guard"),
               *[old(k) for k in ("preconnect","postconnect","map_copy","stage_copy","retained_field","child_field")]]
        integers=[sample["anchor_writes"],0,sample["anchor_surface"],0,sample["anchor_moments"],n**3,sample["anchor_bytes"]]
        print(",".join(map(str,(n,n**3,len(raw_a))))+","+",".join(f"{x:.6f}" for x in stats)+","+",".join(map(str,integers)))

if __name__=="__main__":
    main()
