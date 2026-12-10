"""Verify exact frozen outputs, within-case repeats, and observed node work."""
import csv
import math
import statistics
import sys
from collections import defaultdict

cases = {(g, n) for g in ("small", "large") for n in range(3)}
columns = ("pre_hash", "end_hash", "token_cells", "fields", "field_bricks", "shape_bytes", "stock_substeps")

def read(path, policies, payload):
    samples = defaultdict(dict)
    with open(path) as src:
        for row in csv.DictReader(src):
            key = row["geometry"], int(row["releases"])
            assert key in cases and row["policy"] in policies, row
            stamp = key, row["policy"]
            rep = int(row["round"])
            expected = tuple(row[x] for x in columns)
            assert payload.setdefault(key, expected) == expected, ("native drift", row)
            assert rep not in samples[stamp]
            samples[stamp][rep] = int(row["elapsed_ns"])
    return samples

def work(path):
    counts = defaultdict(dict)
    with open(path) as src:
        for line in src:
            if line.startswith("fixture "):
                _, geometry, count = line.split()
                key = geometry, int(count.split("=")[1])
            if not line.startswith("path="):
                continue
            mode, *fields = [word.split("=")[1] for word in line.split()]
            assert key in cases and mode in ("fields", "nodes") and mode not in counts[key]
            counts[key][mode] = tuple(map(int, fields))
    assert set(counts) == cases
    return counts

def stats(values):
    values = sorted(values)
    return statistics.median(values)/1e6, values[math.ceil(.95*len(values))-1]/1e6

def main():
    if len(sys.argv) not in (3, 4):
        raise SystemExit("usage: summarize.py PAIRED.csv ACTUAL-WORK.log [FROZEN-PRECODE.csv]")
    payload = {}
    data = read(sys.argv[1], ("fields", "nodes"), payload)
    counts = work(sys.argv[2])
    baseline = read(sys.argv[3], ("legacy", "parallel"), payload) if len(sys.argv)==4 else None
    print("geometry,releases,paired,prior_median_ms,nodes_median_ms,prior_p95_ms,nodes_p95_ms,"
          "median_paired_reduction_pct,same_exact_distances,new_node_dispatches,new_chunks,observed_workers")
    for key in sorted(cases):
        a,b = data[key,"fields"], data[key,"nodes"]
        assert len(a)>=12 and set(a)==set(b), ("invalid timing pairs",key)
        if baseline is not None:
            assert len(baseline[key,"legacy"])>=12 and len(baseline[key,"parallel"])>=12
        av,ap = stats(a.values())
        bv,bp = stats(b.values())
        gain = statistics.median(100*(a[i]-b[i])/a[i] for i in a)
        prior, dps, chunks, workers = counts[key]["fields"]
        current, dispatches, jobs, actors = counts[key]["nodes"]
        assert prior == current and dps == chunks == workers == 0
        if key[1]==1:
            assert dispatches==2 and 0<jobs<=128 and 2<=actors<=4
        else:
            assert dispatches==jobs==actors==0
        if key==("large",1):
            assert gain>=20., f"large single release missed frozen gain criterion: {gain:.3f}%"
        print(f"{key[0]},{key[1]},{len(a)},{av:.6f},{bv:.6f},{ap:.6f},{bp:.6f},{gain:.3f},"
              f"{prior},{dispatches},{jobs},{actors}")

if __name__ == "__main__":
    main()
