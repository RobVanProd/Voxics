"""R9 read-only checks shared by the paired matrix and separate holdouts."""
import csv
import json
import math
from pathlib import Path

from fixed_runs import EXT, manifest_check, runs, POLICY, R7H, sha
from live_gate import digest, guard, require

# These are counts of the actual implementation work, not physical incidents.
# For example, a reused field query need not perform a new projection.
WORK=("sdf_queries","scalar_field_probes","full_field_probes","projection_probes",
      "projection_face_tests","projection_pruned_planes","projection_pruned_rows")
SCHEDULER=("narrowphase_threads","block_parallel_batches")
CAPACITY=("fixed_history_peak_bytes","fixed_velocity_peak_bytes")


def read(p):
    return json.loads(p.read_text())


def canonical(rows):
    """All per-tick physical observations. Drop timing, storage and explicit work only."""
    return [{k:v for k,v in r.items() if k not in WORK+SCHEDULER
             and not k.endswith(("_bytes","_ms"))} for r in rows]


def queue(folder,section):
    definition=read(folder/"queue.json")
    jobs=list(runs(section))
    require(definition["section"]==section and
            definition["order"]==[j.name for j in jobs] and
            definition["source"]["O"]==definition["source"]["F"] and
            definition["source"]["B"]==R7H and
            len(set(definition["binaries"].values()))==3 and
            definition["driver_sha256"]==sha(Path(__file__).with_name("fixed_runs.py")),
            "mix of revisions or queue changed")
    return definition,jobs


def audit(folder,job,definition):
    name=job.name
    def path(ext):return folder/(name+ext)
    cost=read(path(".cost.json"))
    m=read(path(".manifest.json"))
    a=read(path(".json"))
    require(set(cost["files"])==set(EXT) and all(cost["files"][k]==sha(path(k)) for k in EXT) and
            m["binary_sha256"]==cost["binary"]==definition["binaries"][job.build] and
            m["source_commit"]==cost["git"]==definition["source"][job.build] and
            m["exit_code"]==cost["status"],"raw artifact mismatch "+name)
    require(all(isinstance(x,(int,float)) and x>=0 and math.isfinite(x)
                for x in (cost["user_s"],cost["sys_s"],m["wall_s"])) and
            m["end_utc"]>=m["start_utc"],"clock/cost "+name)
    manifest_check(job,m,a)
    if job.build!="B":
        base="build/fixed-work/" if job.build=="F" else "build/"
        require(m["output_sha256"]=={"reports/"+name+e:cost["files"][e] for e in EXT[:-1]}
                and set(m["object_sha256"])=={base+k+".o" for k in
                    ("brickmap","collision","manifold","plane","world","narrowphase_executor")},
                "R9 observer evidence "+name)
    with path(".csv").open() as f:rows=list(csv.DictReader(f))
    require(guard(rows) and a["containment_pass"] and
            all(int(r["narrowphase_threads"])==job.n and
                math.isclose(float(r["simulation_s"]),int(r["tick"])/60,abs_tol=1e-12) and
                int(r["narrowphase_pair_calls"])==int(r["narrowphase_sdf_pair_calls"])+
                    int(r["narrowphase_plane_pair_calls"]) and
                int(r["sdf_queries"])==int(r["scalar_field_probes"])+int(r["full_field_probes"])
                for r in rows), "per-tick guard or work "+name)
    work={k:sum(int(r[k]) for r in rows) for k in WORK+("narrowphase_pair_calls",)}
    require(all(work[k]==a["performance_work"][k] for k in WORK[1:3]+WORK[5:]+("narrowphase_pair_calls",)),
            "query counts "+name)
    require(("step_return_ms" in rows[0])==("step_return_ms" in a)==(job.build!="B" and job.horizon) and
            all((k in rows[0])==(job.build=="F") for k in CAPACITY),"wrong timing/storage schema")
    if job.build=="F":
        for k in CAPACITY:
            require(a["research_fixed_work"][k]==max(int(r[k]) for r in rows) and
                    (a["research_fixed_work"][k]>0)==(job.horizon or k==CAPACITY[0]),
                    "capacity "+k)
        require(all(sum(int(r[k]) for k in CAPACITY)<=int(r["memory_bytes"]) for r in rows),
                "reported capacity not covered")
    peaks={}
    for kind,col in [("sat","oracle_max_overlap_m"),("floor","floor_intrusion_m")]:
        ext="-peak-"+kind+".json"
        geom=read(path(ext))
        row=rows[geom["tick"]-1]
        shift=max(float(r[col]) for r in rows)
        ids=sorted(int(row[k]) for k in ("oracle_body_a","oracle_body_b")) if kind=="sat" else \
            [0,int(row["floor_intrusion_body"])]
        require(geom["captured"] and not geom["fresh_collision_queries_performed"] and
                1<=geom["tick"]<=360 and geom["state_hash"]==row["state_hash"] and
                [b["id"] for b in geom["bodies"]]==ids and
                float(row[col])==shift==geom["depth_m"], "peak "+kind+" "+name)
        peaks[kind]=cost["files"][ext]
    signature=dict(source_tree_inputs=digest(m["source_sha256"]),
                   objects=digest(m["object_sha256"]) if "object_sha256" in m else None,
                   compiler=a["compiler"],cpu=a["cpu"],affinity=m["cpu_affinity"],
                   recipe=m["build_flags"],policy=POLICY[job.build])
    return m,a,cost,rows,work,peaks,signature


def identical(d,k,value,label):
    if k not in d:d[k]=value
    require(d[k]==value,"changed "+label+" "+str(k))
