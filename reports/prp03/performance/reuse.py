#!/usr/bin/env python3
"""Detached R9 collision temporal reuse feasibility; run from the repository root."""
import csv
import hashlib
import json
from pathlib import Path
import subprocess as sp
import sys
from jobs import once, before, FLAGS, FIXED, ROOT, HERE, require, read
from clocks import WINDOWS
from pair_report import PINS

def digest(path):
    with path.open('rb') as f:
        return hashlib.file_digest(f,'sha256').hexdigest()

def replay(d,tape):
    require(all(digest(tape/(k+'.bin'))==h for k,h in PINS.items()), 'tape provenance')
    d.mkdir(parents=True)
    cols=ROOT/'reports/gate1-columns'
    c=(ROOT/'src/collision.cpp').read_text()
    c=before(c,'const Transform target_in_source{source.transform.inverse(target.transform.position),',
             'reuse::orient(reverse,relative);')
    c=once(c,'auto seed=field.scalar(best_point,stats,scalar_query);','''auto seed=field.scalar(best_point,stats,scalar_query);
            reuse::Patch measured{};
            measured.add(0,best_point,seed);
            unsigned attempts=0;''')
    c=before(c,'if(q.value<seed.value) {','        measured.add(corner+1,point,q);')
    c=before(c,'++stats.optimized_patches;','    measured.grad=best.field_gradient;')
    c=before(c,'if(q.value<=best.field_value+','            ++attempts;')
    c=before(c,'if(!terminated) ++stats.patch_search_limit_hits;',
             '    reuse::observe(patch.feature_id,measured,grid.h_,edge_u,edge_v,attempts);')
    (d/'queries.cpp').write_text(c)
    r=(cols/'pair_replay.cpp').read_text()
    r=before(r,'auto& row=rows[call.tick];','reuse::begin(call);')
    r=once(r,'run(batch,raw);','run(batch,raw); reuse::emit();')
    (d/'pairs.cpp').write_text(r)
    exe=d/'reuse'
    objects=[FIXED/(k+'.o') for k in ('brickmap','manifold','plane','world','narrowphase_executor')]
    sp.run(['g++',*FLAGS,'-Isrc','-I'+str(cols),'-include',HERE/'reuse.hpp','-DPRP_ALTERNATIVE_WORK',
            d/'queries.cpp',d/'pairs.cpp',*objects,'-o',exe],check=True,cwd=ROOT)
    with (d/'proof.log').open('x') as f:
        sp.run([exe,tape,'raw'],cwd=d,stdout=f,check=True)
    with (d/'proof.log').open() as f:
        report=[row.split() for row in f if row.startswith('F ')]
    work=read(HERE/'baseline-R9-work.csv')
    values=read(d/'reuse.csv')
    require(len(report)==len(work)==len(values)==360, 'ticks')
    for base, measured, check in zip(work,values,report):
        require(base['tick']==measured['tick']==check[1] and
                base['narrowphase_sdf_pair_calls']==measured['pairs']==check[2] and
                base['optimized_patches']==measured['patches'] and
                base['sdf_queries']==check[8], 'counter mismatch')
    require(sum(int(row[4]) for row in report)==6157251,'witness coverage')
    print(json.dumps({k:{field:sum(int(r[field]) for r in values[w])
                         for field in values[0] if field!='tick'} for k,w in WINDOWS.items()},indent=2))

if __name__=='__main__':
    replay(Path(sys.argv[1]).resolve(),Path(sys.argv[2]).resolve())
