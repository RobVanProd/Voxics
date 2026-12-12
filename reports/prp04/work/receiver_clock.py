#!/usr/bin/env python3
"""Freeze and measure W1 pair work, in isolation, never a step or release gate."""
from receiver_checks import *
from receiver_falsify import tests
from observe import REF
from clocks import sha_bytes
import platform

SQUARE=('ABDC','BCAD','CDBA','DACB')
ORDERS=SQUARE+tuple(reversed(SQUARE))
CLOCKS=('dynamic_ns','plane_ns')
FLAVORS={'bench':'bench-raw','measured':'measured-timed','no_raw':'bench-timed'}


def records(rows,ns):
    return (''.join(' '.join([*r,str(a),str(b)])+'\n' for r,(a,b) in zip(rows,ns,strict=True))).encode()


def freeze(build,test,tape):
    start=utc()
    checked()
    tape_check(tape)
    result=dict(start=start,flags=FLAGS,objects=REF['object_sha256'],benchmark=REF['binary_sha256'],
                arms={},orders=ORDERS,platform=platform.platform(),affinity=sorted(os.sched_getaffinity(0)),
                cpu=next((r.split(':')[1].strip() for r in Path('/proc/cpuinfo').read_text().splitlines()
                          if r.startswith('model name')),None),
                compiler=sp.check_output(['g++','--version'],text=True).splitlines()[0],
                specification=sha(ROOT/'docs/research/prp04-receiver-freeze.md'),
                recipes={p.name:sha(p) for p in sorted(DIR.glob('receiver*.py')) if p.stem in
                         ('receiver','receiver_checks','receiver_clock','receiver_falsify')})
    for arm in ARMS:
        d=build/arm
        p=load(d/'proof.json')
        c=load(test/(arm+'.json'))
        require(image(d)==p['build']==c['image'] and p['tapes']==PINS,'wrong candidate')
        require(set(p['runs'])==({'bench'} if arm=='A' else set(FLAVORS) if arm=='D' else
                                {'bench','measured'}),'missing replay')
        oracle=normalize(d/'bench-raw.log')[0]
        for mode,v in p['runs'].items():
            log=d/(FLAVORS[mode]+'.log')
            a,b=normalize(log)
            require(a==oracle and sha(log)==v['log']==sha_bytes(records(a,b)) and
                    v['binary']==sha(d/('measured' if mode=='measured' else 'bench')),'bad replay')
        require(set(c['checks'])==set(tests()),'missing adversity')
        for tag,code in tests().items():
            exe=test/(tag+'-'+arm)
            r=c['checks'][tag]
            require(r['driver']==sha_bytes(code.encode()) and r['binary']==sha(exe) and
                    r['output']==digest(exe.with_suffix('.bin')),'bad adversary receipt')
            if arm!='A':
                z=result['arms']['A']['adversary']['checks'][tag]
                require(all(z[k]==r[k] for k in ('driver','coverage','output','size')),'adversary changed')
        result['arms'][arm]=dict(exact=p,adversary=c)
    result['end']=utc()
    return result


def one(d,tape,out,i,arm,frozen):
    k=f'{i}-{arm}'
    path=out/(k+'.log')
    require(sha(d/'bench')==frozen,'changed arm')
    r=dict(block=i,arm=arm,start=utc(),image=frozen)
    u=resource.getrusage(resource.RUSAGE_CHILDREN)
    t=time.monotonic()
    with path.open('x') as g:
        p=sp.Popen([d/'bench',tape,'timed'],cwd=d,stdout=g,stderr=sp.PIPE)
        _,err=p.communicate()
    wall=time.monotonic()-t
    v=resource.getrusage(resource.RUSAGE_CHILDREN)
    require(not err and not p.returncode,'failed child: '+repr(err))
    r.update(end=utc(),pid=p.pid,wall_s=wall,user_s=v.ru_utime-u.ru_utime,sys_s=v.ru_stime-u.ru_stime,
             voluntary=v.ru_nvcsw-u.ru_nvcsw,involuntary=v.ru_nivcsw-u.ru_nivcsw,log=sha(path))
    a,b=normalize(path)
    require(a==normalize(d/'bench-raw.log')[0] and sha(d/'bench')==frozen and
            sha_bytes(records(a,b))==r['log'],'changed output')
    with (out/(k+'.json')).open('x') as g:json.dump(r,g,sort_keys=True)
    print(i,arm,r['end'],sum(q for q,_ in b),flush=True)


def measure(build,tape,out,receipt):
    require(json.loads(json.dumps(ORDERS))==receipt['orders'],'schedule')
    require(sha(ROOT/'docs/research/prp04-receiver-freeze.md')==receipt['specification'] and
            all(sha(DIR/name)==value for name,value in receipt['recipes'].items()),'freeze changed')
    require(sorted(os.sched_getaffinity(0))==receipt['affinity'],'affinity changed')
    checked()
    tape_check(tape)
    out.mkdir(parents=True)
    with LOCK.open('a') as f:
        for i,order in enumerate(ORDERS):
            w=utc()
            fcntl.flock(f,fcntl.LOCK_EX)
            t=utc()
            for arm in order:one(build/arm,tape,out,i,arm,receipt['arms'][arm]['exact']['build']['image'])
            end=utc()
            fcntl.flock(f,fcntl.LOCK_UN)
            with (out/(str(i)+'.json')).open('x') as g:
                json.dump(dict(request=w,acquired=t,end=end,order=order),g,sort_keys=True)
    checked()
    tape_check(tape)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action',choices=['freeze','measure'])
    for name in ('build','tape','receipt','target'):parser.add_argument(name,type=Path)
    a=parser.parse_args()
    if a.action=='freeze':
        with LOCK.open('a') as f:
            fcntl.flock(f,fcntl.LOCK_SH)
            v=freeze(a.build.resolve(),a.target.resolve(),a.tape.resolve())
        with a.receipt.open('x') as f:json.dump(v,f,indent=2,sort_keys=True);f.write('\n')
    else:
        measure(a.build.resolve(),a.tape.resolve(),a.target.resolve(),load(a.receipt))
