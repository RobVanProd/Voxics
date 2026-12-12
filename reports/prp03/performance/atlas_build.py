#!/usr/bin/env python3
"""Generate a detached A1 ABI-consistent alternate geometry library. No frontend calls."""
from pathlib import Path
import argparse
import json
import shutil
import subprocess as sp
from clocks import ROOT,HERE,sha,read,require
from jobs import once,before,utc
from lattice import COLS,PINS,digest,BINARY_O
from lattice_clock import normalize

START='        for(const SurfacePatch& patch:source.shape->surfacePatches()) {'
END='    };\n    directional(a,b,false);'
OBSERVER='''
    const auto& a=voxics::atlas::survey;
    std::cerr<<"atlas "<<a.patches<<' '<<a.movers<<' '<<a.starts<<' '<<a.trials<<' '<<a.fallbacks<<' '
             <<a.limits<<' '<<a.groups<<' '<<a.rounds<<' '<<a.unsafe<<' '<<a.missing<<'\\n';
'''
RECORD='''
        const auto consume=[&](const SurfacePatch& patch,Vec3 origin,Vec3 edge_u,Vec3 edge_v,
                               double best_u,double best_v) {
            ++stats.optimized_patches;
            if(best_u<0) {
                best_u=.5;best_v=.5;
'''
BATCH='''
        };
        const bool dense=field.eligible && grid.bank_.size()==4096 &&
                         source_h>=0x1p-16 && source_h<=0x1p16 && atlas::supported();
        atlas::Request work;
        const auto flush=[&] {
            if(!work.count)return;
            atlas::solve(work,grid.bank_,grid.h_,grid.field_spacing_,inverse_h,stats);
            for(unsigned slot=0;slot<work.count;++slot)
                consume(*work.source[slot],work.at(0,slot),work.at(3,slot),work.at(6,slot),work.u[slot],work.v[slot]);
            work.count=0;
        };
'''
APPLY='''
            if(dense) {
                work.push(patch,origin,edge_u,edge_v);
                if(work.count==atlas::capacity)flush();
            } else consume(patch,origin,edge_u,edge_v,-1,0);
        }
        flush();
'''


def geometry(src):
    c=src
    c=once(c,'    patches_.clear();','    patches_.clear();\n    bank_.clear();')
    c=once(c,'    rebuildProjectionCache();','''    rebuildProjectionCache();
    atlas::rebuild(bank_,dimensions_,table_dimensions_,sdf_bricks_,sdf_table_,
                  h_>=0x1p-16 && h_<=0x1p16 && nearest_binary64_field_ && atlas::supported());''')
    c=once(c,'        +projectionCacheBytes();',
           '        +projectionCacheBytes()+bank_.capacity()*sizeof(std::uint64_t);')
    b=c.index(START)
    seeds=c.index('            double best_u=0.5,best_v=0.5;',b)
    end=c.index(END,b)
    emitted=c.index('            const Vec3 position=patch.origin',seeds)
    start=c.index('            Vec3 best_point=origin+',seeds)
    orig=once(c[start:emitted],'            ++stats.optimized_patches;\n','')
    expr='\n'.join(('    '+line if line else line) for line in orig.splitlines())
    output=c[emitted:end].rstrip()
    require(output.endswith('        }') and output.count('continue;')==2,'changed alias flow')
    output=output[:-9].rstrip().replace('continue;','return;')
    kernel=RECORD+expr+'\n            }\n'+output+BATCH+c[b:seeds]+APPLY
    return '#include "atlas.hpp"\n'+c[:b]+kernel+c[end:]


def sources(dest):
    dest.mkdir(parents=True)
    for name in ['include','src','tests','apps']:
        shutil.copytree(ROOT/name,dest/name)
    s=dest/'include/voxics/collision.hpp'
    s.write_text(once(s.read_text(),'    std::vector<SurfacePatch> patches_;',
                     '    std::vector<SurfacePatch> patches_;\n    std::vector<std::uint64_t> bank_;'))
    c=dest/'src/collision.cpp'
    c.write_text(geometry(c.read_text()))
    shutil.copy(HERE/'atlas.hpp',dest/'src/atlas.hpp')
    shutil.copy(ROOT/'Makefile',dest/'Makefile')
    base=dest/'reports/gate1-columns'
    base.mkdir(parents=True)
    for f in ['pair_replay.cpp','pair_falsify.cpp','pair_tape.hpp']:
        shutil.copy(COLS/f,base/f)


def assemble(dest,count,prepare):
    if prepare:
        sources(dest)
        objs=['build/impact-front/'+key+'.o' for key in BINARY_O]
        sp.run(['make','-j2',*objs],cwd=dest,check=True)
    folder=dest/('counter' if count else 'fast')
    folder.mkdir()
    args=['-Iinclude','-Itests','-Isrc','-Ireports/gate1-columns','-DVOXICS_PRP02_FIXED_WORK=1',
          '-DVOXICS_PRP03_IMPACT_FRONT=1','-std=c++20','-O3','-DNDEBUG','-Wall','-Wextra',
          '-Wpedantic','-ffp-contract=off','-pthread','-DPRP_ALTERNATIVE_WORK']
    if count:args.append('-DPRP_ATLAS_COUNT')
    objs=[dest/'build/impact-front'/(key+'.o') for key in BINARY_O]
    r=(dest/'reports/gate1-columns/pair_replay.cpp').read_text()
    if count:
        r='#include "atlas.hpp"\n'+once(r,'    run(batch,raw);','    run(batch,raw);'+OBSERVER)
    (folder/'pairs.cpp').write_text(r)
    sp.run(['g++',*args,'-c','src/collision.cpp','-o',folder/'collision.o'],cwd=dest,check=True)
    sp.run(['g++',*args,folder/'pairs.cpp',folder/'collision.o',*objs,'-o',folder/'bench'],cwd=dest,check=True)
    inputs={str(f.relative_to(dest)):sha(f) for f in [dest/'include/voxics/collision.hpp',
                        dest/'src/collision.cpp',dest/'src/atlas.hpp',folder/'pairs.cpp']}
    if (dest/'src/atlas_samples.hpp').exists():inputs['src/atlas_samples.hpp']=sha(dest/'src/atlas_samples.hpp')
    receipt=dict(mode=folder.name,flags=args,inputs=inputs,binary=sha(folder/'bench'),
                 objects={o.name:sha(o) for o in [*objs,folder/'collision.o']})
    (folder/'build.json').write_text(json.dumps(receipt,indent=2,sort_keys=True)+'\n')
    return folder,receipt


def replay(d,receipt,tape,original):
    require(all(digest(tape/(k+'.bin'))==v for k,v in PINS.items()),'tape identity')
    receipt.update(start=utc(),tapes=PINS)
    with (d/'raw.log').open('x') as log:
        info=sp.run([d/'bench',tape,'raw'],cwd=d,stdout=log,stderr=sp.PIPE,text=True)
    print(info.stderr.strip(),flush=True)
    info.check_returncode()
    actual=normalize(d/'raw.log')[0]
    ref=normalize(original/'raw.log')[0]
    require(all(a[:8]==r[:8] and a[11:]==r[11:] and int(a[8])==int(a[9])+int(a[10])
                for a,r in zip(actual,ref,strict=True)),'counter mismatch')
    receipt.update(end=utc(),probe=info.stderr.strip(),digest=sha(d/'raw.log'))
    (d/'reason.json').write_text(json.dumps(receipt,indent=2,sort_keys=True)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('out',type=Path)
    p.add_argument('--tape',type=Path)
    p.add_argument('--original',type=Path,default=ROOT/'build/ladder/base')
    p.add_argument('--count',action='store_true')
    p.add_argument('--resume',action='store_true')
    a=p.parse_args()
    d,r=assemble(a.out.resolve(),a.count,not a.resume)
    if a.tape:replay(d,r,a.tape.resolve(),a.original)
