"""Check pinned pair coverage and exact native results, and print median/tail stats."""
import csv
import math
import statistics
import sys
from collections import defaultdict

geometry = ("small", "large")
releases = (0, 1, 2)
payload_columns = ("pre_hash", "end_hash", "token_cells", "fields", "field_bricks", "shape_bytes", "stock_substeps")

def load(path, pair, payload):
    data = defaultdict(dict)
    with open(path) as src:
        for row in csv.DictReader(src):
            key = row["geometry"], int(row["releases"])
            mode = row.get("policy", "precode")
            assert mode in pair and key in {(g, n) for g in geometry for n in releases}, row
            values = tuple(row[k] for k in payload_columns)
            assert payload.setdefault(key, values) == values, ("native payload drift", row)
            stamp = key, mode
            repeat = int(row["round"])
            assert repeat not in data[stamp]
            data[stamp][repeat] = int(row["elapsed_ns"])
    return data

def stats(values):
    values = sorted(values)
    return statistics.median(values)/1e6, values[math.ceil(0.95*len(values))-1]/1e6

def main():
    if len(sys.argv) not in (3, 4):
        raise SystemExit("usage: summarize.py PAIRED.csv DISPATCH-ONLY.csv [PRECODE.csv]")
    payload = {}
    data = load(sys.argv[1], ("legacy", "parallel"), payload)
    shadow = load(sys.argv[2], ("prep-serial", "parallel"), payload)
    if len(sys.argv) == 4:
        precode = load(sys.argv[3], ("precode",), payload)
    else:
        precode = None
    print("scope,geometry,releases,pairs,serial_median_ms,parallel_median_ms,"
          "serial_p95_ms,parallel_p95_ms,median_paired_gain_pct,field_jobs,field_bricks,retained_new_shape_bytes")
    for scope, run, serial in (("native", data, "legacy"), ("dispatch-only", shadow, "prep-serial")):
        for g in geometry:
            for n in releases:
                key = g, n
                a, b = run[key, serial], run[key, "parallel"]
                assert len(a) >= 12 and set(a) == set(b), ("unmatched pairs", key)
                if precode is not None:
                    assert len(precode[key, "precode"]) >= 12
                am, ap = stats(a.values())
                bm, bp = stats(b.values())
                paired = statistics.median(100*(a[i]-b[i])/a[i] for i in a)
                fields, bricks, bytes_, substeps = map(int, payload[key][3:])
                assert fields == n*2 and substeps == 4
                print(f"{scope},{g},{n},{len(a)},{am:.6f},{bm:.6f},{ap:.6f},{bp:.6f},"
                      f"{paired:.3f},{fields},{bricks},{bytes_}")
                if scope == "native" and n == 2 and paired < 15.0:
                    raise SystemExit(f"{g} double release missed the frozen gain threshold")
    print("All stored hashes, payload shapes and stock-step counts hold.", file=sys.stderr)

if __name__ == "__main__":
    main()
