#!/usr/bin/env python3
"""Price a deliberately non-causal current-contact schedule against A2, detached."""
from program_check import *
from observe import REF
from receiver_score import stats,median
import csv
import platform

ORDER=('AX','XA','XA','AX','XA','AX','AX','XA')
SPEC=ROOT/'docs/research/prp04-oracle-screen.md'
RECIPES=['program.hpp','program.py','program_check.py','program_validate.py','program_clock.py']


def inputs(d,baseline):
    checked()
    proof=load(d/'proof.json')
    require(proof['build']==check(d) and proof['tape']==PINS and
            proof['program']['sha']==digest(d/'primary.bin'),'schedule or image changed')
    require(image(baseline)==load(DIR/'receiver-ready.json')['arms']['A']['exact']['build'],
            'wrong A2 binary')
    return proof


def preflight(d,base,fix,test,dst):
    proof=inputs(d,base)
    require(proof['runs']['X-raw']['capture']==proof['runs']['X-timed']['capture'],'probe changed schedule')
    for tag,run in proof['runs'].items():
        path=d/(tag+'.log')
        require(sha(path)==run['log'] and run['code']==0 and run['exe']==proof['build'][tag.split('-')[0]]['image'],
                'preview image mismatch')
    require(normalize(d/'X-raw.log')[0]==normalize(d/'X-timed.log')[0],'changed charges')
    ref=normalize_from_reference()
    require(normalize(d/'capture-raw.log')[0]==normalize(base/'bench-raw.log')[0]==ref,'A2 work mismatch')
    challenge=load(fix/'fixtures.json')
    require(challenge['build']==proof['build'] and set(challenge['tests'])==set(tests()),'adversary inventory')
    for key,cases in challenge['tests'].items():
        require(set(cases)=={'A','capture','X'},'missing variant')
        for arm,r in cases.items():
            z=fix/(key+'-'+arm)
            require(r['code']==0 and sha(z)==r['exe'] and sha(z.with_suffix('.log'))==r['log']==cases['A']['log']
                    and digest(z.with_suffix('.bin'))==r['binary_output']==cases['A']['binary_output']
                    and sha(z.with_suffix('.cpp'))==r['source'],'adv issue')
        require(digest(fix/(key+'.program'))==cases['X']['program']==cases['capture']['program'],'wrong plan')
    v=load(test)
    require(v['schedule']==proof['program']['sha'] and v['windows']['full']['raw']==6157251 and
            v['script']==sha(DIR/'program_validate.py'),'schedule reconstruction mismatch')
    result=dict(spec=sha(SPEC),utc=utc(),proof=proof,adversaries=challenge,independent=v,orders=ORDER,
                recipes={k:sha(DIR/k) for k in RECIPES},base=image(base),inputs=REF['object_sha256'],
                affinity=sorted(os.sched_getaffinity(0)),platform=platform.platform(),
                cpu=next(x.split(':')[1].strip() for x in Path('/proc/cpuinfo').read_text().splitlines()
                         if x.startswith('model name')),compiler=sp.check_output(['g++','--version'],text=True).splitlines()[0])
    with dst.open('x') as f:json.dump(result,f,sort_keys=True,indent=2);f.write('\n')


def single(out,key,exe,tape,d,stamp,expected):
    machine=out/(key+'.log');err=out/(key+'.err')
    args=[exe,tape,'timed']+([d/'primary.bin'] if key[-1]=='X' else [])
    require(sha(exe)==stamp,'changed image')
    s=utc();t=time.monotonic()
    with machine.open('x') as f,err.open('x') as g:
        p=sp.Popen(args,cwd=exe.parent,stdout=f,stderr=g)
        pid,status,r=os.wait4(p.pid,0)
        p.returncode=os.waitstatus_to_exitcode(status)
    rec=dict(start=s,end=utc(),pid=pid,code=p.returncode,wall=time.monotonic()-t,cpu=r.ru_utime+r.ru_stime,
             peak_kib=r.ru_maxrss,voluntary=r.ru_nvcsw,involuntary=r.ru_nivcsw,image=stamp,
             counts=counts(err.read_text()) if err.stat().st_size else None,log=sha(machine))
    require(p.returncode==0 and pid==p.pid and sha(exe)==stamp,'failed process')
    w,ns=normalize(machine)
    require(w==expected and sha_bytes(records(w,ns))==rec['log'],'changed accounting')
    with (out/(key+'.json')).open('x') as f:json.dump(rec,f,sort_keys=True);f.write('\n')
    print(key,rec['end'],sum(row[0] for row in ns),flush=True)
    return rec


def measure(d,base,tape,cut,out):
    r=load(cut)
    require(r['spec']==sha(SPEC) and r['orders']==list(ORDER) and r['affinity']==sorted(os.sched_getaffinity(0))
            and r['recipes']=={k:sha(DIR/k) for k in RECIPES},'frozen policy changed')
    out.mkdir(parents=True)
    with LOCK.open('a') as f:
        fcntl.flock(f,fcntl.LOCK_SH)
        tape_check(tape)
        require(r['proof']==inputs(d,base) and r['base']==image(base),'frozen proof mismatch')
        w={'A':normalize_from_reference(),'X':normalize(d/'X-raw.log')[0]}
        check_table(w['X'],w['A'])
        frozen={'A':r['base']['image'],'X':r['proof']['build']['X']['image']}
        exe={'A':base/'bench','X':d/'X'}
        fcntl.flock(f,fcntl.LOCK_UN)
        blocks=[]
        for i,order in enumerate(ORDER):
            a=dict(order=order,request=utc())
            fcntl.flock(f,fcntl.LOCK_EX)
            a['begin']=utc()
            for k in order:
                z=single(out,str(i)+k,exe[k],tape,d,frozen[k],w[k])
                require(z['counts']==(r['proof']['runs']['X-timed']['capture'] if k=='X' else None),
                        'incorrect schedule size')
            a['end']=utc()
            fcntl.flock(f,fcntl.LOCK_UN)
            blocks.append(a)
        with (out/'locks.json').open('x') as g:json.dump(blocks,g,sort_keys=True);g.write('\n')
        fcntl.flock(f,fcntl.LOCK_SH)
        tape_check(tape)
        require(r['proof']==inputs(d,base),'changed inputs')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    sub=p.add_subparsers(dest='mode',required=True)
    for mode,fields in [('freeze',('fixtures','check','receipt')),('measure',('tape','receipt','output'))]:
        q=sub.add_parser(mode)
        for name in ('build','base',*fields):q.add_argument(name,type=Path)
    a=p.parse_args()
    if a.mode=='freeze':
        with LOCK.open('a') as lock:
            fcntl.flock(lock,fcntl.LOCK_SH)
            preflight(a.build.resolve(),a.base.resolve(),a.fixtures.resolve(),a.check.resolve(),a.receipt.resolve())
    else:
        measure(a.build.resolve(),a.base.resolve(),a.tape.resolve(),a.receipt.resolve(),a.output.resolve())
