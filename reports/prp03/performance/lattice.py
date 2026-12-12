#!/usr/bin/env python3
"""Detached, exact decision sharing on R9 geometry tape. No World steps here."""
import argparse
import json
from pathlib import Path
import subprocess as sp
from clocks import HERE,ROOT,read,load,WINDOWS,require,sha
from jobs import FLAGS,once,before,utc
from reuse import digest,PINS

COLS=ROOT/'reports/gate1-columns'
BINARY_O=('brickmap','manifold','plane','world','narrowphase_executor')
OBJ=ROOT/'build/impact-front'
COUNTERS=r'''
namespace screen {
struct Count {unsigned patch=0, decision=0, stopped=0, all=0, corners=0, hit[6]={};};
inline Count counters[361],*now;
inline void dump(){
    auto out=std::fopen("screen.csv","wx");
    if(!out)throw std::runtime_error("cannot write census");
    std::fprintf(out,"tick,patches,decisions,stopped,all,corners,n0,n1,n2,n3,n4,n5\n");
    for(unsigned i=1;i<=360;++i) {
        const auto& c=counters[i];
        std::fprintf(out,"%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n",i,c.patch,c.decision,c.stopped,
                     c.all,c.corners,c.hit[0],c.hit[1],c.hit[2],c.hit[3],c.hit[4],c.hit[5]);
    }
    if(std::fclose(out))throw std::runtime_error("census flush");
}
}
'''
ORACLE=r'''
            {
                const auto k=patch.feature_id;
                const auto p=aliases.stride[edge_axis(patch.edge_u)],q=aliases.stride[edge_axis(patch.edge_v)];
                const auto& a=table.data;
                auto& c=*screen::now;
                ++c.patch;
                if(table.active) {
                    const auto n=(a[k-p-q]!=0)+(a[k-p+q]!=0)+(a[k+p-q]!=0)+(a[k+p+q]!=0);
                    ++c.hit[n+(a[k]!=0)];
                    c.corners+=n==4;c.all+=n==4&&a[k]!=0;
                } else ++c.hit[0];
                c.decision+=choice.index<5;c.stopped+=choice.stop;
                const unsigned actual=best_u==.5 ? 0U:1U+(best_u==1)+(best_v==1)*2;
                if(choice.index<5 && choice.index!=actual)throw std::runtime_error("wrong seed");
                if(choice.stop) {
                    const auto du=dot(best.field_gradient,edge_u),dv=dot(best.field_gradient,edge_v);
                    if((best_u==1?du:-du)>=0 || (best_v==1?dv:-dv)>=0)
                        throw std::runtime_error("wrong slope sign");
                }
            }
'''
START='''            double best_u=0.5,best_v=0.5;
            if(choice.index>0 && choice.index<=4) {
                best_u=double((choice.index-1)&1);best_v=double((choice.index-1)>>1);
            }
            if(!choice.stop) {
'''
FIND='''            const auto iu=edge_axis(patch.edge_u),iv=edge_axis(patch.edge_v);
            const auto choice=table.find(patch.feature_id,aliases.stride[iu],aliases.stride[iv],iu,iv);
'''


def sources(mode):
    h=(HERE/'lattice.hpp').read_text()
    if mode in ('zero','lower','rank','witness','rankproof'):
        h='#define PRP_LOWER '+('1' if mode=='zero' else '2')+'\n'+h
    if mode in ('rank','rankproof'):h='#define PRP_RANK_ONLY 1\n'+h
    c=(ROOT/'src/collision.cpp').read_text()
    r=(COLS/'pair_replay.cpp').read_text()
    if mode=='base':
        return h,c,r
    before_samples='        fixed_work::SampleAliases aliases(source.shape->dimensions_);'
    rotor=c[c.index('        const double source_h=source.shape->voxelSize()'):c.index('        const auto edge_axis=')]
    c=once(c,rotor,'')
    c=once(c,before_samples,rotor+before_samples+'''
        lattice::Table table(source_h,target.shape->voxelSize(),source.shape->dimensions_,
                             target.shape->dimensions_,relative,boundedFieldArithmetic() &&
                             source.shape->nearest_binary64_field_ && target.shape->nearest_binary64_field_,margin,
                             source.shape->surfaceGroups().size()==1 &&
                             source.shape->surfaceGroups().front().bounds.overlaps(region));''')
    c=once(c,'emit(sample,target_point,query(target_point));','''const auto raw=query(target_point);
                table.add(sample.feature_id,target_point,raw,rotated_axes);
                emit(sample,target_point,raw);''')
    start='            double best_u=0.5,best_v=0.5;'
    if mode in ('screen','witness','rankproof'):
        h+='#include <cstdio>\n#include <stdexcept>\n'+COUNTERS
        c=once(c,start,FIND+start)
        c=before(c,'++stats.optimized_patches;',ORACLE)
        r=before(r,'auto& row=rows[call.tick];','screen::now=screen::counters+call.tick;')
        r=once(r,'run(batch,raw);','run(batch,raw);screen::dump();')
    else:
        c=once(c,start,FIND+START)
        c=once(c,'            ++stats.optimized_patches;','')
        k='            if(!terminated) ++stats.patch_search_limit_hits;'
        c=once(c,k,k+'\n            }\n            ++stats.optimized_patches;')
        marker='            for(unsigned corner=0;corner<4;++corner) {'
        require(c.count(marker)==2,'corner loops')
        i=c.rindex(marker)
        c=c[:i]+'            if(choice.index==5)'+c[i:]
    return h,c,r


def replay(d,tape,mode,run=True):
    d.mkdir(parents=True)
    h,c,r=sources(mode)
    files=('lattice.hpp','queries.cpp','pairs.cpp')
    for k,text in zip(files,(h,c,r),strict=True):
        (d/k).write_text(text)
    objs=[OBJ/(key+'.o') for key in BINARY_O]
    exe=d/'bench'
    flags=[*FLAGS,'-DVOXICS_PRP03_IMPACT_FRONT=1','-Isrc','-Ireports/gate1-columns',
           '-DPRP_ALTERNATIVE_WORK']
    sp.run(['g++',*flags,'-include',d/'lattice.hpp',d/'queries.cpp',d/'pairs.cpp',*objs,'-o',exe],
           cwd=ROOT,check=True)
    receipt=dict(mode=mode,flags=flags,inputs={k:sha(d/k) for k in files},binary=sha(exe),start=utc(),
                 objects={o.name:sha(o) for o in objs})
    (d/'build.json').write_text(json.dumps(receipt,indent=2,sort_keys=True)+'\n')
    if not run:return
    require(all(digest(tape/(k+'.bin'))==v for k,v in PINS.items()),'tape identity')
    with (d/'raw.log').open('x') as f:
        sp.run([exe,tape,'raw'],cwd=d,stdout=f,check=True)
    receipt.update(end=utc(),tapes=PINS)
    check=read(HERE/'baseline-R9-work.csv')
    rows=[r.split() for r in (d/'raw.log').read_text().splitlines() if r.startswith('F ')]
    require(len(rows)==360 and sum(int(r[4]) for r in rows)==6157251,'complete rows')
    require(all(a['tick']==r[1] and a['narrowphase_sdf_pair_calls']==r[2]
                and a['narrowphase_plane_pair_calls']==r[3] and a['optimized_patches']==r[11]
                and a['sdf_queries']==r[8] if mode in ('base','screen','witness','rankproof') else
                a['tick']==r[1] and a['optimized_patches']==r[11] and int(a['sdf_queries'])>=int(r[8])
                for a,r in zip(check,rows,strict=True)),'coverage')
    summary={}
    for tag,w in WINDOWS.items():
        q=sum(int(k['sdf_queries']) for k in check[w])
        s=summary[tag]=dict(probes=q,avoided=q-sum(int(r[8]) for r in rows[w]))
        if mode in ('screen','witness','rankproof'):
            counts=read(d/'screen.csv')
            require(all(a['tick']==r['tick'] and a['optimized_patches']==r['patches']
                        for a,r in zip(check,counts,strict=True)),'screen coverage')
            s.update({k:sum(int(r[k]) for r in counts[w]) for k in counts[0] if k!='tick'})
            s['potential']=4*s['decisions']+2*s['stopped']
    receipt['summary']=summary
    (d/'reason.json').write_text(json.dumps(receipt,indent=2,sort_keys=True)+'\n')
    print(mode,summary,flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('folder',type=Path)
    p.add_argument('tape',type=Path)
    p.add_argument('modes',nargs='+')
    p.add_argument('--build-only',action='store_true')
    a=p.parse_args()
    for k in a.modes:
        replay(a.folder.resolve()/k,a.tape.resolve(),k,not a.build_only)
