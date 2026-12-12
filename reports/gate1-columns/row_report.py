#!/usr/bin/env python3
"""Reconcile captured rows, component decomposition and substep seed metrics against live R4B."""
import argparse
import json
from pathlib import Path
import statistics

from live_reduced import TAGS
from pair_report import canonical,check_trace,sha
from verify import require

FIELDS=("tick sub rows components largest disk dynamics seed_ns solver_ns".split()+TAGS[:13])


def read(path,reference):
    rows=[]
    for line in path.read_text().splitlines():
        row=dict(zip(FIELDS,map(int,line.split()),strict=True))
        t,s=divmod(len(rows),4)
        require(row["tick"]==t+1 and row["sub"]==s and min(row.values())>=0,"bad timing row")
        require(row["largest"]<=row["rows"] and row["components"]<=row["rows"] and
                row["disk"]<=row["rows"] and row["dynamics"]<=row["rows"],"bad footprint")
        rows.append(row)
        if s==3:
            src=reference[t]
            require(sum(x["rows"] for x in rows[-4:])==int(src["total_contact_rows"]),"warm row count")
            for k in TAGS[:13]:
                require(row[k]==int(src["block_"+k]),"seed count "+k)
    require(len(rows)==1440,"incomplete")
    return rows


def stable(a,b):
    require(all(p[k]==q[k] for p,q in zip(a,b,strict=True) for k in FIELDS if not k.endswith("_ns")),
            "row workload changed")


def footprint(rows):
    out={}
    for label,filtered in [("all",rows),("crowded",[r for r in rows if 36<=r["tick"]<=65])]:
        active=[r for r in filtered if r["rows"]]
        total=sum(r["rows"] for r in active)
        out[label]=dict(substeps=len(filtered),active_substeps=len(active),rows=total,
                         dynamic_rows=sum(r["dynamics"] for r in active),disk_rows=sum(r["disk"] for r in active),
                         largest_component=max(r["largest"] for r in active),
                         median_component_count=statistics.median(r["components"] for r in active),
                         peak_component_count=max(r["components"] for r in active),
                         single_component_substeps=sum(r["components"]==1 for r in active),
                         lower_bound_row_fraction_8_workers=round(sum(max(r["largest"],(r["rows"]+7)//8)
                                                                    for r in active)/total,6))
    return out


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("root",type=Path)
    p.add_argument("matrix",type=Path)
    args=p.parse_args()
    root=args.root
    trace=check_trace(root/"export/1.trace",args.matrix,1)
    reference=canonical(args.matrix,1)[0]
    seq=read(root/"ref/verify1.out",reference)
    stable(seq,read(root/"ref/verify8.out",reference))
    print(json.dumps(dict(trace=trace,tape_sha256=sha(root/"export/velocity.bin"),footprint=footprint(seq),
                        cumulative_seed_counts={k:sum(r[k] for r in seq[3::4]) for k in TAGS[:13]}),
                     sort_keys=True,indent=2))
