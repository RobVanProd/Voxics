#!/usr/bin/env python3
"""Validate W3 source-only schedules and exact output. Never invoke World."""
from program import *
from receiver_clock import records
from clocks import read,WINDOWS


def counts(stderr):
    words=stderr.split()
    require(len(words)==6 and words[0]=='program','invalid counts: '+stderr[:250])
    return dict(zip(['calls','samples','patches','aliases','capacity_bytes'],map(int,words[1:]),strict=True))


def fire(folder,image,args,log):
    begin=utc();u=resource.getrusage(resource.RUSAGE_CHILDREN);clock=time.monotonic()
    with log.open('x') as f:
        p=sp.run([image,*args],cwd=folder,stdout=f,stderr=sp.PIPE,text=True)
    v=resource.getrusage(resource.RUSAGE_CHILDREN)
    require(p.returncode==0,'child '+str(p.returncode)+': '+p.stderr[:500])
    return dict(begin=begin,end=utc(),code=p.returncode,exe=sha(image),log=sha(log),
                cpu=v.ru_utime-u.ru_utime+v.ru_stime-u.ru_stime,wall=time.monotonic()-clock,
                rss_kib=v.ru_maxrss,capture=counts(p.stderr) if p.stderr else None)


def prove(d,tape):
    result=dict(build=check(d),tape=PINS,runs={})
    reference=[row for row in read(DIR/'receiver-work.csv') if row['form']=='A']
    require(len(reference)==360,'wrong reference')
    base=normalize_from_reference()
    path=d/'primary.bin'
    require(not path.exists(),'not a fresh schedule')
    charged=None
    with LOCK.open('a') as lock:
        fcntl.flock(lock,fcntl.LOCK_SH)
        checked();tape_check(tape)
        for arm,kind in [('capture','raw'),('X','raw'),('X','timed')]:
            fcntl.flock(lock,fcntl.LOCK_SH)
            key=arm+'-'+kind;log=d/(key+'.log')
            r=fire(d,d/arm,[tape,kind,path],log)
            print(key,r['end'],r['capture'],flush=True)
            table,clocks=normalize(log)
            require(r['log']==sha_bytes(records(table,clocks)) and r['capture']['calls']==52337,'clock rows')
            check_table(table,base)
            if arm=='capture':
                require(table==base,'capture changed work')
                result['program']=dict(sha=digest(path),bytes=path.stat().st_size)
            else:
                require(digest(path)==result['program']['sha'] and
                        all(v==result['runs']['capture-raw']['capture'][k] for k,v in
                            r['capture'].items() if k!='capacity_bytes'),'schedule changed')
                require(charged is None or charged==table,'raw copying changed charging')
                charged=table
            result['runs'][key]=r
            fcntl.flock(lock,fcntl.LOCK_UN)
    result['charged']={w:{k:sum(int(row[j])for row in charged[s]) for k,j in
                       [('queries',8),('scalar',9),('full',10),('searches',11),('projection',12)]}
                      for w,s in WINDOWS.items()}
    with (d/'proof.json').open('x') as f:json.dump(result,f,sort_keys=True,indent=2);f.write('\n')


def normalize_from_reference():
    import csv
    with (DIR/'receiver-work.csv').open() as f:return [['F',*r[1:]]for r in csv.reader(f) if r[0]=='A']


def check_table(t,base):
    for x,y in zip(t,base,strict=True):
        require(x[:8]==y[:8] and int(x[8])==int(x[9])+int(x[10]),'coverage / probes at '+x[1])


def fixtures(d,out):
    checked()
    out.mkdir(parents=True)
    info=dict(build=check(d),start=utc(),tests={})
    inc=['-Isrc','-Isrc/research/fixed','-I'+str(DIR),'-I'+str(COLS)]
    with LOCK.open('a') as lock:
        for tag,src in tests().items():
            plan=out/(tag+'.program')
            # Unlike actual physical and history counters, these two work
            # fields necessarily change if the search is supplied for free.
            src=once(src,'word(s.patch_search_limit_hits);word(s.optimized_patches);','word(0);word(0);')
            r={}
            for arm in ('A','capture','X'):
                fcntl.flock(lock,fcntl.LOCK_SH)
                label=tag+'-'+arm
                p=out/(label+'.cpp');exe=out/label
                p.write_text(src if arm=='A' else prepare(src))
                obj=A2/'collision.o' if arm=='A' else d/(arm+'.o')
                sp.run(['g++',*FLAGS,*inc,'-DRECORD='+('1'if arm=='capture' else '0'),p,obj,*OBJ,'-o',exe],
                       cwd=ROOT,check=True)
                raw=out/(label+'.bin')
                log=out/(label+'.log')
                result=fire(out,exe,[raw] if arm=='A' else [raw,plan],log)
                result.update(source=sha(p),binary_output=digest(raw),bytes=raw.stat().st_size)
                if arm!='A':
                    require(result['log']==r['A']['log'] and result['binary_output']==r['A']['binary_output'],
                            'adversary changed: '+label+' '+result['binary_output'])
                    result['program']=digest(plan)
                    if arm=='X':require(result['program']==r['capture']['program'],'changed input')
                r[arm]=result
                print(label,result['end'],result['capture'],flush=True)
                fcntl.flock(lock,fcntl.LOCK_UN)
            info['tests'][tag]=r
    info['end']=utc()
    with (out/'fixtures.json').open('x') as f:json.dump(info,f,sort_keys=True,indent=2);f.write('\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('action',choices=['proof','fixtures'])
    p.add_argument('build',type=Path);p.add_argument('input',type=Path)
    a=p.parse_args()
    (prove if a.action=='proof' else fixtures)(a.build.resolve(),a.input.resolve())
