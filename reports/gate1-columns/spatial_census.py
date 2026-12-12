#!/usr/bin/env python3
"""Measure optimistic pre-descent rejection coverage without changing a single query."""
import argparse
import json
from pathlib import Path
import subprocess
from pair_capture import ROOT,HERE,FLAGS,require,replace
from pair_matrix import parse
from pair_report import sha,PINS

BASE=ROOT/"build/r5l2/lookup"
TAPE=ROOT/"build/r5/export"
NAMES="total box convex center starts clip final absent padded_box padded_convex padded_clip normalized_distance padded_starts".split()


def build(d):
    d.mkdir(parents=True)
    require(sha(BASE/"collision.cpp")=="5e16f62a02196b2b5a11a2e89a59a7cc1b5317140cf2ec07d7a834e5ed5f8f27",
            "collision source")
    require(sha(BASE/"manifold.cpp")=="1a5ac1e6799faa1a1f1dd842fc5881017a9e369de321bc1717b01117542f237f",
            "manifold source")
    source=(BASE/"collision.cpp").read_text()
    anchor="        const auto& samples=source.shape->surfaceSamples();"
    source=replace(source,anchor,anchor+"""
        spatial::Monitor monitor(*target.shape,margin);
        const auto distance=[&](Vec3 p){return target.shape->evaluateField(p).distance;};
        const auto probe=[&](Vec3 p){return target.shape->evaluateScalar(p).field_value;};""")
    anchor="                emit(sample,target_point,query(target_point));"
    source=replace(source,anchor,"                const auto pre=stats.sdf_queries;\n"+anchor+"""
                monitor.test(target_point,{},{},target_point,false,stats.sdf_queries-pre,candidates.size()!=count,probe,distance);""")
    anchor="            auto seed=field.scalar(best_point,stats,scalar_query);"
    source=replace(source,anchor,"            const auto initial_count=candidates.size(),initial_work=stats.sdf_queries;\n"+anchor)
    anchor="            if(u_edge && v_edge) {"
    source=replace(source,anchor,"""            const auto observe_patch=[&]{
                monitor.test(origin,edge_u,edge_v,relative.apply(position),true,
                             stats.sdf_queries-initial_work,candidates.size()!=initial_count,probe,distance);
            };
"""+anchor)
    for key in ("key","patch.feature_id"):
        anchor="aliases.copy(candidates,reverse,position,"+key+",id,mask))continue;"
        source=replace(source,anchor,anchor[:-9]+"{observe_patch();continue;}")
    anchor="            emit({position,id,mask},target_point,query(target_point));"
    source=replace(source,anchor,anchor+"\n            observe_patch();")
    replay=(HERE/"pair_replay.cpp").read_text()
    anchor="        auto& row=rows[call.tick];"
    replay=replace(replay,anchor,anchor+"\n        spatial::tick=call.tick;")
    replay=replace(replay,"    run(batch,raw);","    run(batch,raw);\n    spatial::report();")
    path=d/"census.cpp"
    path.write_text('#include "spatial_census.hpp"\n'+source+"\n"+replay)
    objects=["build/"+k+".o" for k in ("brickmap","plane","world","narrowphase_executor")]
    subprocess.run([*FLAGS,"-DPRP_ALTERNATIVE_WORK",path,BASE/"manifold.o",*objects,"-o",d/"census"],cwd=ROOT,check=True)


def run(d):
    require(all(sha(TAPE/(k+".bin"))==v for k,v in PINS.items()),"tapes")
    with (d/"raw.out").open("x") as o,(d/"bounds.out").open("x") as e:
        subprocess.run([d/"census",TAPE,"raw"],stdout=o,stderr=e,check=True)


def report(d):
    earlier=parse(BASE/"raw.out")
    current=parse(d/"raw.out")
    records={}
    for line in (d/"bounds.out").read_text().splitlines():
        tag,t,m,extra,extra2,*values=line.split()
        t,m=int(t),int(m)
        require(tag=="S" and 1<=t<=360 and 0<=m<=1 and (t,m)not in records and len(values)==3*len(NAMES),"line")
        records[t,m]=([list(map(int,values[i:i+3]))for i in range(0,len(values),3)],int(extra),int(extra2))
    for t,(a,b) in enumerate(zip(earlier,current,strict=True),1):
        require(all(a[k]==b[k]for k in a if k not in ("sdf_ns","plane_ns")),"work identity")
        require(sum(records[t,m][0][0][1]for m in (0,1))==a["sdf_queries"],"probes")
    result={}
    for span,lo,hi in (("all",1,360),("crowded",36,65)):
        result[span]={}
        for name,modes in (("ordinary",[0]),("patch",[1]),("both",[0,1])):
            items=[records[t,m]for t in range(lo,hi+1)for m in modes]
            counts={k:[sum(row[i][j]for row,cells,c2 in items)for j in range(3)]for i,k in enumerate(NAMES)}
            total=counts["total"][1]
            require(all(counts[k][2]==0 for k in ("padded_box","padded_convex","padded_clip","normalized_distance","absent")),"unsafe")
            result[span][name]=dict(counts=counts,probe_fractions={k:v[1]/total for k,v in counts.items()},
                                    additional_clip_probes=sum(cells for row,cells,c2 in items),
                                    padded_clip_probes=sum(c2 for row,cells,c2 in items))
    require(result["all"]["patch"]["counts"]["center"][2]>0,"missing bad control")
    require(result["all"]["both"]["counts"]["final"][2]==102,"scalar normalization control")
    return dict(scope="Exact R4B tape, diagnostic oracle; work not elapsed.",order="origins, probes, emissions",
                bounds_sha256=sha(d/"bounds.out"),groups=result)


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("operation",choices=["build","run","report"])
    p.add_argument("folder",type=Path)
    a=p.parse_args()
    out=globals()[a.operation](a.folder.resolve())
    if out is not None:print(json.dumps(out,allow_nan=False))
