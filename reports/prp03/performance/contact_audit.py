#!/usr/bin/env python3
"""Intrusive contact audit beside pristine benchmarks. Not a timing source."""
import argparse
import fcntl
import json
from pathlib import Path
import resource
import subprocess as sp
from clocks import HERE, CLOCKS, read, load, require, sha, git
from jobs import FLAGS, once, before, utc
from qualification import LOCK, POLICIES

HEAD = r'''
#include "row_tape.hpp"
namespace a1audit {
using namespace prp_rows;
struct Audit {
    std::ofstream out;
    Word pairs=0,contacts=0,rows=0,substeps=0,epoch=0;
    void begin(Word tick) {
        if(tick==0) {
            demand(epoch<2,"extra simulation");
            out.exceptions(std::ios::failbit|std::ios::badbit);
            out.open(std::to_string(epoch)+".bin",std::ios::binary);
            pairs=contacts=rows=substeps=0;
        }
        write(out,std::array<Word,1>{tick+1});
    }
    void pair(Word step,Word a,Word b,const auto& m) {
        write(out,std::array<Word,4>{step,a,b,m.count});
        for(unsigned i=0;i<m.count;++i)write(out,encode(m.contacts[i]));
        ++pairs;contacts+=m.count;
    }
    void input(Word step,const auto& v) {
        write(out,std::array<Word,2>{step,v.size()});
        ++substeps;rows+=v.size();
        for(const auto& r:v) {
            write(out,encodeKey(r.key));write(out,encode(r.contact));
            write(out,reaction(r));
            write(out,std::array<Word,5>{bits(r.restitution_target),bits(r.slop),bits(r.margin),
                                       bits(r.separation_offset),r.matched});
        }
    }
    void result(const auto& seeds,const auto& v) {
        for(const auto& r:seeds)write(out,r);
        for(const auto& r:v)write(out,reaction(r));
    }
    void end(Word tick) {
        if(tick==360) {
            out.close();
            std::ofstream f(std::to_string(epoch)+".counts");
            f<<pairs<<' '<<contacts<<' '<<rows<<' '<<substeps<<'\n';
            ++epoch;
        }
    }
};
static Audit recorder;
}
'''


def instrument(root):
    w=(root/'src/world.cpp').read_text()
    w=before(w,'const auto tick_start=Clock::now();','a1audit::recorder.begin(tick_);')
    w=before(w,'++metrics.narrowphase_pair_calls;',
             'a1audit::recorder.pair(substep,pair.a,pair.b,manifold);')
    k='auto constraints=discover(substep);'
    w=once(w,k,k+'''
        a1audit::recorder.input(substep,constraints);
        std::vector<prp_rows::Reaction> seeds(constraints.size());''')
    w=once(w,'velocityEndpoint,tangents,[](std::size_t,const Constraint&){});',
             'velocityEndpoint,tangents,[&](std::size_t i,const Constraint& r){seeds[i]=prp_rows::reaction(r);});')
    w=before(w,'tick_history.advance(constraints,','a1audit::recorder.result(seeds,constraints);')
    w=before(w,'metrics.tick_ms=elapsed(tick_start);','a1audit::recorder.end(tick_);')
    return HEAD+w


def build(root,dest,arm):
    require(not git(root,'status','--porcelain'),'dirty engine')
    dest.mkdir()
    source=dest/'world.cpp'
    source.write_text(instrument(root))
    flags=[*FLAGS,'-Isrc','-Ireports/gate1-columns']
    if arm in ('F','G'):
        flags+=['-DVOXICS_PRP03_IMPACT_FRONT=1']
    if arm=='G':
        flags+=['-DVOXICS_PRP03_STENCIL_ATLAS=1']
    obj=root/'build'/POLICIES[arm][0]
    others=[obj/(n+'.o') for n in ('brickmap','collision','manifold','plane','narrowphase_executor')]
    sp.run(['g++',*flags,'-c',source,'-o',dest/'world.o'],cwd=root,check=True)
    sp.run(['g++',*flags,'apps/gate1_bench.cpp',*others,dest/'world.o','-o',dest/'audit'],cwd=root,check=True)
    receipt=dict(tree=git(root,'rev-parse','HEAD^{tree}'),instrumented=sha(source),binary=sha(dest/'audit'),
                 objects={o.name:sha(o) for o in others},flags=flags)
    (dest/'build.json').write_text(json.dumps(receipt,sort_keys=True)+'\n')


def length(counts):
    p,c,r,h=counts
    return 8*(360+4*p+12*c+2*h+(6+12+5+5+5+5)*r)


def golden(rows):
    def total(field):
        return sum(int(r[field]) for r in rows)
    r=total('total_contact_rows')
    return [total('narrowphase_pair_calls'),r+total('discarded_sleeping_contact_rows'),r,360*4]


def same(path,want):
    # Compare bytes as well as publication hashes. Verify a one-bit mutation is detected.
    with path.open('rb') as f,want.open('rb') as g:
        first=True
        while (b:=f.read(4*1024*1024)):
            c=g.read(len(b))
            require(c==b,'ordered contact bits changed')
            if first:
                require(b!=bytes([c[0]^1])+c[1:],'bit comparator')
                first=False
        require(not first and not g.read(1),'empty or shorter contact stream')


def run(out,arm,n):
    d=out/arm/str(n)
    d.mkdir()
    cmd=[out/arm/'audit','--output','audit','--count','216','--frames','360','--seed','1448040521',
         '--fixture','infinite-plane-v2','--substeps','4','--threads',str(n),'--research-load-horizon']
    t0=resource.getrusage(resource.RUSAGE_CHILDREN)
    r=dict(arm=arm,workers=n,start=utc(),binary=sha(cmd[0]),args=cmd[1:])
    with (d/'stdout').open('w') as f:
        code=sp.run(cmd,cwd=d,stdout=f,stderr=sp.STDOUT).returncode
    t1=resource.getrusage(resource.RUSAGE_CHILDREN)
    r.update(end=utc(),user_s=t1.ru_utime-t0.ru_utime,sys_s=t1.ru_stime-t0.ru_stime,status=code)
    require(r['binary']==load(d.parent/'build.json')['binary'] and code in (0,1),'probe incomplete')
    a=load(d/'audit.json')
    require(a['complete'] and not a['fault'] and a['replay_bit_identical'] and a['reset_exact']
            and a['replay_compared_ticks']==360 and code==int(not a['pass']) and
            a['research_load_horizon'] and ('research_impact_front' in a)==(arm in ('F','G')) and
            ('research_stencil_atlas' in a)==(arm=='G'),
            'probe replay failed')
    rows=read(d/'audit.csv')
    ref=read(HERE/'baseline-R9-work.csv')
    require([r['state_hash'] for r in rows]==[r['state_hash'] for r in ref],'unexpected state')
    if n==8:
        if arm=='G':
            from atlas_controls import expect_primary
            ref=expect_primary()
        require([{k:v for k,v in x.items() if k not in CLOCKS} for x in rows]==ref,
                'probe changed work, state or observer')
    r.update(counts=golden(rows),replay=360,exact_state=360)
    require(r['counts']==golden(ref),'counts changed')
    r['bytes']=length(r['counts'])
    for k in (0,1):
        f=d/f'{k}.bin'
        require([int(x) for x in (d/f'{k}.counts').read_text().split()]==r['counts']
                and f.stat().st_size==r['bytes'],'missing rows or contacts')
        same(f,out/'R/1/0.bin')
        r['stream'+str(k)]=sha(f)
    require(r['stream0']==r['stream1'],'replay differed')
    (d/'receipt.json').write_text(json.dumps(r,sort_keys=True)+'\n')
    print(arm,n,r['end'],r['stream0'],flush=True)


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('out',type=Path)
    p.add_argument('--build',nargs=2,type=Path,metavar=('R9','FRONT'))
    p.add_argument('--run',nargs='+',choices=[a+str(n) for a in 'RF' for n in (1,2,4,8)])
    p.add_argument('--publish',type=Path)
    a=p.parse_args()
    out=a.out.resolve()
    with LOCK.open('a') as lock:
        if a.build:
            out.mkdir(parents=True)
            for arm,root in zip('RF',a.build,strict=True):
                fcntl.flock(lock,fcntl.LOCK_SH)
                build(root.resolve(),out/arm,arm)
                fcntl.flock(lock,fcntl.LOCK_UN)
        for k in a.run or []:
            fcntl.flock(lock,fcntl.LOCK_SH)
            run(out,k[0],int(k[1:]))
            fcntl.flock(lock,fcntl.LOCK_UN)
        if a.publish:
            builds={a:load(out/a/'build.json') for a in 'RF'}
            slots=[load(out/a/str(n)/'receipt.json') for n in (1,2,4,8) for a in 'RF']
            require(len({s[k] for s in slots for k in ('stream0','stream1')})==1
                    and [a+str(n) for n in (1,2,4,8) for a in 'RF']==
                        [s['arm']+str(s['workers']) for s in slots],'audit identity')
            a.publish.write_text(json.dumps(dict(builds=builds,runs=slots),sort_keys=True,indent=2)+'\n')


if __name__=='__main__':
    main()
