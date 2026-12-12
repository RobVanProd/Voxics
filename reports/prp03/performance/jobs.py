#!/usr/bin/env python3
"""Build detached job attribution from this checkout. Nothing in src/ is modified."""
import argparse
from pathlib import Path
import shutil
import subprocess as sp
import time
from datetime import datetime, timezone
import resource
from clocks import (HERE, ROOT, R9, CLOCKS, load, read, require, sha, json)

FIXED = ROOT / 'build/fixed-work'
FLAGS = '-Iinclude -Itests -DVOXICS_PRP02_FIXED_WORK=1 -O3 -DNDEBUG -std=c++20 -Wall -Wextra -Wpedantic -ffp-contract=off -pthread'.split()


def once(src, marker, new):
    require(src.count(marker)==1,'patch failed: '+marker)
    return src.replace(marker,new)


def before(src, marker, extra):
    return once(src,marker,extra+'\n        '+marker)


def instrument(folder,charged=False):
    world,velocity = folder/'world.cpp',folder/'research/fixed/velocity.hpp'
    w = '#include "job_probe.hpp"\n'+world.read_text()
    for anchor,extra in (
        ('auto constraints=discover(substep);','prp03::reset(substep);'),
        ('metrics.broadphase_ms+=elapsed(broad_start);','prp03::step->broad=prp03::since(broad_start);'),
        ('narrowphase_executor_->parallelFor(pairs.size(),','prp03::step->collide.prepare(pairs.size());'),
        ('for(std::size_t index=0;index<pairs.size();++index)\n                mergePair',
         '    prp03::step->collide.finish=prp03::now();'),
        ('std::vector<bool> awake_root(count,false);','prp03::step->merge=prp03::now()-prp03::step->collide.finish;'),
        ('metrics.narrowphase_ms+=elapsed(narrow_start);','prp03::step->narrow=prp03::since(narrow_start);'),
        ('tick_history.advance(constraints,', 'const auto advance_probe=prp03::now();'),
        ('metrics.solver_ms+=elapsed(velocity_start);',
         'prp03::step->advance=prp03::now()-advance_probe; prp03::step->velocity=prp03::since(velocity_start);'),
        ('metrics.solver_ms+=elapsed(position_island_start);','prp03::step->positions+=prp03::since(position_island_start);'),
        ('metrics.solver_ms+=elapsed(position_start);','    prp03::step->positions+=prp03::since(position_start);'),
        ('metrics.solver_ms+=elapsed(finish_start);','prp03::step->finalize=prp03::since(finish_start);'),
        ('return metrics;','prp03::emit(tick_);')):
        w=before(w,anchor,extra)
    w=once(w,'outputs[index]=queryPair(pairs[index],index);','''const auto start=prp03::now();
                outputs[index]=queryPair(pairs[index],index);
                const auto end=prp03::now();
                const auto& o=outputs[index]; const auto& s=o.stats;
                prp03::step->collide.jobs[index]={start,start,end,prp03::thread(),
                    pairs[index].a,pairs[index].b,unsigned(o.manifold.count),unsigned(s.sdf_queries),
                    unsigned(s.optimized_patches),unsigned(s.candidate_contacts),
                    unsigned(s.projection_face_tests),o.analytic_pair?'P':'F'};''')
    if charged:
        w=once(w,'const auto start=prp03::now();','const auto start=prp03::now();const auto c0=prp03::charge();')
        w=once(w,'const auto end=prp03::now();','const auto cpu=prp03::charged(c0);const auto end=prp03::now();')
        w=once(w,"o.analytic_pair?'P':'F'};","o.analytic_pair?'P':'F',cpu};")
    world.write_text(w)
    v=velocity.read_text()
    v=before(v,'auto& owner=jobs[index];','const auto begun=prp03::now();')
    mark='if(owner.prepare)contact_dispatch::propose(job,rows,bodies,inertia,cfg,h);'
    v=once(v,mark,mark+'\n        const auto proposed=prp03::now();')
    mark='cached(local,endpoint,tensor,tangents,h,cfg,memo.data()+owner.first,&owner.failure);'
    v=once(v,mark,mark+'''
        const auto finish=prp03::now();
        const auto& key=constraints[job.indices.front()].key;
        prp03::step->solve.jobs[index]={begun,proposed,finish,prp03::thread(),
            key.a,key.b,unsigned(job.indices.size()),unsigned(job.solves),unsigned(job.trials),
            unsigned(owner.prepare),unsigned(job.result),
            job.turnover?'I':job.attempted?'L':'S'};''')
    v=before(v,'if(jobs.size()>1) {','prp03::step->solve.prepare(jobs.size());')
    v=once(v,'} else task(0);','} else task(0);\n    prp03::step->solve.finish=prp03::now();')
    if charged:
        v=once(v,'const auto begun=prp03::now();','const auto begun=prp03::now();const auto c0=prp03::charge();')
        v=once(v,'const auto finish=prp03::now();','const auto cpu=prp03::charged(c0);const auto finish=prp03::now();')
        v=once(v,"job.attempted?'L':'S'};","job.attempted?'L':'S',cpu};")
    velocity.write_text(v)


def build(out,root=ROOT,atlas=False):
    out.mkdir(parents=True,exist_ok=False)
    ref=(load(HERE/'a2-receipt.json')['inputs']['G'] if atlas else
         load(HERE/'baseline-receipt.json')['inputs']['R9'])
    folder=root/'build'/('stencil-atlas' if atlas else 'fixed-work')
    flags=ref['build_flags'].split() if atlas else FLAGS
    for name,h in {**ref['source_sha256'],**ref['object_sha256']}.items():
        require(sha(root/name)==h,'wrong profiler input '+name)
    src=out/'src'
    shutil.copytree(root/'src',src)
    shutil.copy(HERE/'job_probe.hpp',src)
    instrument(src,charged=atlas)
    if atlas:flags.append('-DPRP03_THREAD_CPU=1')
    sp.run(['g++',*flags,'-c',src/'world.cpp','-o',out/'world.o'],cwd=root,check=True)
    others=[folder/(n+'.o') for n in ('brickmap','collision','manifold','plane','narrowphase_executor')]
    sp.run(['g++',*flags,'apps/gate1_bench.cpp',*others,out/'world.o','-o',out/'probe'],cwd=root,check=True)


def utc():
    return datetime.now(timezone.utc).strftime('%Y-%m-%dT%H:%M:%SZ')


def one(out,i,atlas=False):
    folder=out/str(i)
    folder.mkdir()
    cmd=[out/'probe','--output','probe','--count','216','--frames','360','--seed','1448040521',
         '--fixture','infinite-plane-v2','--substeps','4','--threads','8','--research-load-horizon']
    t0=resource.getrusage(resource.RUSAGE_CHILDREN)
    receipt=dict(start=utc(),binary=sha(cmd[0]),args=cmd[1:])
    start=time.monotonic()
    with (folder/'stdout').open('w') as f:
        code=sp.run(cmd,cwd=folder,stdout=f,stderr=sp.STDOUT).returncode
    t1=resource.getrusage(resource.RUSAGE_CHILDREN)
    receipt.update(end=utc(),wall_s=time.monotonic()-start,user_s=t1.ru_utime-t0.ru_utime,
                   sys_s=t1.ru_stime-t0.ru_stime,status=code)
    require(code in (0,1),'probe incomplete')
    a=load(folder/'probe.json')
    require(a['complete'] and not a['fault'] and a['replay_bit_identical'] and a['reset_exact']
            and a['replay_compared_ticks']==360 and code==int(not a['pass']), 'probe replay failed')
    check=read(HERE/'baseline-R9-work.csv')
    if atlas:
        from atlas_controls import expect_primary
        require(a['research_impact_front']['enabled'] and a['research_stencil_atlas']['enabled'],
                'expected A2')
        check=expect_primary()
    samples=read(folder/'probe.csv')
    require([{k:v for k,v in x.items() if k not in CLOCKS} for x in samples]==check,
            'probe changed work, state or observer')
    if atlas:
        receipt.update(policy='stencil-atlas',charged=True,clock='CLOCK_THREAD_CPUTIME_ID',
                       world=sha(out/'src/world.cpp'),velocity=sha(out/'src/research/fixed/velocity.hpp'),
                       probe_header=sha(out/'src/job_probe.hpp'))
    receipt.update(raw={x:sha(folder/x) for x in ('batches.tsv','jobs.tsv','probe.json','probe.csv')},
                   exact_work_and_state=len(samples),exact_reset_and_replay=a['replay_compared_ticks'])
    (folder/'receipt.json').write_text(json.dumps(receipt,indent=2,sort_keys=True)+'\n')
    print(i, receipt['end'], round(receipt['wall_s'],3), samples[33]['solver_ms'],flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('out',type=Path)
    p.add_argument('--build',action='store_true')
    p.add_argument('--run',type=int,nargs='+')
    p.add_argument('--atlas',action='store_true')
    p.add_argument('--root',type=Path,default=ROOT)
    args=p.parse_args()
    out=args.out.resolve()
    if args.build:
        build(out,args.root.resolve(),args.atlas)
    for i in args.run or []:
        one(out,i,args.atlas)
