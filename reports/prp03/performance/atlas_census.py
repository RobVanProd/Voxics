#!/usr/bin/env python3
"""Passive atlas coverage and SIMD fill audit. Original arithmetic; no altered World step."""
from pathlib import Path
import argparse
import subprocess as sp
from lattice import HERE,ROOT,COLS,BINARY_O,OBJ,PINS,digest
from jobs import FLAGS,once,before,utc
from clocks import WINDOWS,read,require,sha,json
from lattice_clock import normalize


def audit(d,tape):
    d.mkdir(parents=True,exist_ok=False)
    require(all(digest(tape/(k+'.bin'))==v for k,v in PINS.items()),'changed tape')
    c=(ROOT/'src/collision.cpp').read_text()
    c=before(c,'for(const SurfacePatch& patch:source.shape->surfacePatches()) {','atlas_census::begin();')
    c=before(c,'double best_u=0.5,best_v=0.5;','    atlas_census::start(origin,edge_u,edge_v,grid.field_spacing_);')
    test='q.value<=best.field_value+1e-4*(du*delta_u+dv*delta_v)'
    c=before(c,'if('+test+') {','            atlas_census::trial(q.base,q.value,'+test+',q.f);')
    c=before(c,'if(!terminated) ++stats.patch_search_limit_hits;','    atlas_census::finish();')
    k='    };\n    directional(a,b,false);'
    c=once(c,k,'        atlas_census::end();\n'+k)
    r=(COLS/'pair_replay.cpp').read_text()
    r=before(r,'auto& row=rows[call.tick];','voxics::atlas_census::t=voxics::atlas_census::totals+call.tick;')
    r=once(r,'run(batch,raw);','run(batch,raw);voxics::atlas_census::dump();')
    (d/'probe.cpp').write_text(c)
    (d/'observe.cpp').write_text(r)
    header=HERE/'atlas_census.hpp'
    args=[*FLAGS,'-DVOXICS_PRP03_IMPACT_FRONT=1','-Isrc','-Ireports/gate1-columns','-DPRP_ALTERNATIVE_WORK']
    objs=[OBJ/(key+'.o') for key in BINARY_O]
    exe=d/'probe'
    sp.run(['g++',*args,'-include',header,d/'probe.cpp',d/'observe.cpp',*objs,'-o',exe],check=True,cwd=ROOT)
    start=utc()
    with (d/'raw.log').open('x') as f:
        sp.run([exe,tape,'raw'],cwd=d,stdout=f,check=True)
    rec=dict(start=start,end=utc(),binary=sha(exe),flags=args,tapes=PINS,source={p.name:sha(p) for p in
                 [header,d/'probe.cpp',d/'observe.cpp',*objs]},csv=sha(d/'atlas.csv'))
    rows=read(d/'atlas.csv')
    ref=read(HERE/'baseline-R9-work.csv')
    measured,_=normalize(d/'raw.log')
    require(measured==normalize(ROOT/'build/ladder/base/raw.log')[0], 'R9 detached work mismatch')
    require(all(r['tick']==t['tick']==m[1] and r['patches']==t['optimized_patches']==m[11] and
                t['sdf_queries']==m[8] for r,t,m in zip(rows,ref,measured,strict=True)),'incomplete coverage')
    for tag,w in WINDOWS.items():
        rec[tag]={k:sum(int(row[k]) for row in rows[w]) for k in rows[0] if k!='tick'}
    x=rec['full']
    require((x['patches'],x['probes'],x['probes']-x['rejected'])==
            (3741438,14443260,10465007),'R5S mismatch')
    (d/'atlas.json').write_text(json.dumps(rec,sort_keys=True,indent=2)+'\n')
    print(x)
    print(rec['crowded'])


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('build',type=Path)
    p.add_argument('tape',type=Path)
    a=p.parse_args()
    audit(a.build.resolve(),a.tape.resolve())
