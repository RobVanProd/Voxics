#!/usr/bin/env python3
"""Detached A2 collision work profile. No World, no altered candidate."""
from pathlib import Path
import argparse,csv,fcntl,hashlib,io,json,os,resource,subprocess as sp,sys,time
DIR=Path(__file__).resolve().parent
ROOT=DIR.parents[2]
sys.path.insert(0,str(ROOT/'reports/prp03/performance'))
from clocks import require,load,read,sha,HERE
from jobs import utc,once
from reuse import PINS,digest
from qualification import LOCK
REF=load(HERE/'a2-receipt.json')['inputs']['G']
COLS=ROOT/'reports/gate1-columns'
FLAGS=REF['build_flags'].split()
A2=ROOT/'build/stencil-atlas'
OBJ=[A2/(name+'.o') for name in ['brickmap','manifold','plane','world','narrowphase_executor']]


def checked():
    for k,v in {**REF['source_sha256'],**REF['object_sha256']}.items():
        require(sha(ROOT/k)==v,'reference changed: '+k)
    require(sha(A2/'gate1_bench')==REF['binary_sha256'],'A2 mismatch')


def tape_check(tape):
    require(all(digest(tape/(k+'.bin'))==h for k,h in PINS.items()),'tape changed')


def observe(d):
    c=(ROOT/'src/collision.cpp').read_text()
    def put(key,body):
        nonlocal c
        c=once(c,key,body+'\n'+key)
    def mark(key,name):
        put(key,'            const cutcost::Mark '+name+'(candidates.size(),stats);')
    def done(key,name,part,items='1'):
        put(key,'            '+name+'.done(cutcost::'+part+',candidates.size(),stats,'+items+');')
    mark('        const Transform relative{target.transform.inverse(source.transform.position),','dir_clock')
    put('            candidates.push_back(contact);','            cutcost::neg+=contact.separation<0;')
    mark('        const auto dispatch_sample=[&]','sample_clock')
    mark('            const auto active=atlas::sample','sclock')
    done('            sampled.size=0;','sclock','SampleBatch','sampled.size')
    done('        // Local projected descent','sample_clock','Samples')
    mark('        // Local projected descent','patch_clock')
    mark('            atlas::solve(work,','pclock')
    put('            for(unsigned slot=0;slot<work.count;++slot)','''            const auto solved=cutcost::now();
            const cutcost::Mark fin(candidates.size(),stats);''')
    put('            work.count=0;','''            const auto finished=cutcost::now();
            pclock.stamp(cutcost::PatchBatch,finished,candidates.size(),stats,work.count);
            pclock.stamp(cutcost::Search,solved,candidates.size(),stats,work.count);
            fin.stamp(cutcost::Finish,finished,candidates.size(),stats,work.count);''')
    k='        flush();\n#else\n        }\n#endif'
    c=once(c,k,k+'''
        patch_clock.done(cutcost::Patches,candidates.size(),stats);
        dir_clock.done(cutcost::Direction,candidates.size(),stats);''')
    k='    return reduceContacts(candidates,a.transform,stats,std::min(priority_margin,margin),history);'
    c=once(c,k,'''    const cutcost::Mark reduce_clock(0,stats);
    const auto reduced=reduceContacts(candidates,a.transform,stats,std::min(priority_margin,margin),history);
    reduce_clock.done(cutcost::Finalize,candidates.size(),stats,candidates.size());
    return reduced;''')
    r=(COLS/'pair_replay.cpp').read_text()
    k='        const auto start=std::chrono::steady_clock::now();'
    r=once(r,k,'''        cutcost::tick=int(call.tick);
        const cutcost::Mark start_clock(0,stats);
'''+k)
    k='        const auto stop=std::chrono::steady_clock::now();'
    r=once(r,k,k+'''
        if(call.a)start_clock.done(cutcost::Pair,stats.candidate_contacts,stats);''')
    r=once(r,'    run(batch,raw);','    run(batch,raw);cutcost::write();')
    (d/'observer.cpp').write_text(c)
    (d/'driver.cpp').write_text(r)
    sp.run(['g++',*FLAGS,'-Isrc','-I'+str(COLS),'-include',DIR/'observer.hpp','-DPRP_ALTERNATIVE_WORK',
            d/'observer.cpp',d/'driver.cpp',*OBJ,'-o',d/'observer'],cwd=ROOT,check=True)


def run(d,tape,raw,i):
    exe=d/'observer'
    log=d/(str(i)+'.log')
    cmd=[exe,tape,'raw' if raw else 'timed']
    get=lambda:resource.getrusage(resource.RUSAGE_CHILDREN)
    start=utc();u=get();t=time.monotonic()
    with log.open('x') as f:
        sp.run(cmd,cwd=d,stdout=f,check=True)
    rec=dict(mode=cmd[-1],start=start,end=utc(),wall=time.monotonic()-t,user=get().ru_utime-u.ru_utime,
             sys=get().ru_stime-u.ru_stime,rss_kib=get().ru_maxrss,binary=sha(exe),log=sha(log),
             cpu=sorted(os.sched_getaffinity(0)))
    lines=log.read_text().splitlines()
    require(len(lines)==360*10+1,'unexpected tick or phase count')
    base=read(HERE/'a2-G-work.csv')
    counts=[]
    for line,y in zip(lines[:360],base,strict=True):
        x=line.split()
        require(x[0]=='F' and [x[k] for k in (1,2,3,8,9,10,11)]==[y[k] for k in
                ('tick','narrowphase_sdf_pair_calls','narrowphase_plane_pair_calls','sdf_queries',
                 'scalar_field_probes','full_field_probes','optimized_patches')],'changed A2 work')
        counts.append([int(x[k]) for k in (1,2,4,6,8)])
    require(sum(r[2] for r in counts)==6157251,'raw witness count')
    segments=list(csv.DictReader(lines[360:]))
    for j,(tick,n,raw_n,reduced,q) in enumerate(counts):
        v={r['part']:{k:int(x) for k,x in r.items() if k!='part'} for r in segments[9*j:9*j+9]}
        p=v['pair']
        require(len(v)==9 and p['tick']==tick and p['calls']==n and p['emits']==raw_n,'coverage')
        # The plane runs are not touched. Their queries are included in the
        # top-level counters but not in these dynamic-only measurements.
        for key in ('emits','rejects','queries','positive','negative'):
            require(p[key]==v['dir'][key]==v['samples'][key]+v['patches'][key]
                    ==v['sample_packet'][key]+v['patch_packet'][key],'lost dispatch '+key)
        require(p['ns']>=v['dir']['ns']+v['reduce']['ns'] and
                v['dir']['ns']>=v['samples']['ns']+v['patches']['ns'] and
                v['samples']['ns']>=v['sample_packet']['ns'] and
                v['patches']['ns']>=v['patch_packet']['ns'],'overlap')
    rec['rows_verified']=len(counts)
    print(i,rec['end'],rec['wall'],flush=True)
    return rec,segments


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('folder',type=Path);p.add_argument('tape',type=Path)
    p.add_argument('--build',action='store_true');p.add_argument('--run',action='store_true')
    a=p.parse_args();d=a.folder.resolve();t=a.tape.resolve()
    with LOCK.open('a') as lock:
        fcntl.flock(lock,fcntl.LOCK_SH)
        checked();tape_check(t)
        if a.build:
            d.mkdir(parents=True);observe(d)
            rec,_=run(d,t,True,'raw')
            (d/'proof.json').write_text(json.dumps(rec,sort_keys=True,indent=2)+'\n')
        fcntl.flock(lock,fcntl.LOCK_UN)
        if a.run:
            rr=[];packed=[]
            fcntl.flock(lock,fcntl.LOCK_EX)
            print('acquired',utc(),flush=True)
            for i in range(4):
                receipt,segments=run(d,t,False,i)
                rr.append(receipt);packed.extend(dict(run=i,**s) for s in segments)
            print('released',utc(),flush=True)
            fcntl.flock(lock,fcntl.LOCK_UN)
            proof=load(d/'proof.json')
            require(all(r['binary']==proof['binary'] for r in rr),'mixed profiles')
            csvpath=d/'profile.csv'
            with csvpath.open('x') as stream:
                w=csv.DictWriter(stream,fieldnames=packed[0],lineterminator='\n')
                w.writeheader();w.writerows(packed)
            data=dict(receipts=rr,oracle=proof,probes={f.name:sha(f) for f in
                 (DIR/'observer.hpp',d/'observer.cpp',d/'driver.cpp')},flags=FLAGS,profile=sha(csvpath),
                 tape=PINS,reference=REF['binary_sha256'])
            (d/'profile.json').write_text(json.dumps(data,sort_keys=True,indent=2)+'\n')


if __name__=='__main__':
    main()
