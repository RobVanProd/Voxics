#!/usr/bin/env python3
"""W2 retrospective temporal eligibility, unchanged A2 query implementation."""
from observe import *
from receiver_score import WINDOWS,median,normalize,records,sha_bytes

RUNS=4
SCRIPT=DIR/'receiver_history.hpp'


def driver():
    s=(COLS/'pair_replay.cpp').read_text()
    s=once(s,'#include "pair_tape.hpp"','#include "pair_tape.hpp"\n#include "receiver_history.hpp"')
    s=once(s,'void run(Batch& batch,bool raw) {','void run(Batch& batch,bool raw,const std::string& dir) {\n'
           '    std::vector<Word> spans; spans.reserve(batch.records.size());')
    s=once(s,'        const auto work_result=work(stats);','        demand(dt>=0,"negative clock");spans.push_back(dt);\n'
           '        const auto work_result=work(stats);')
    s=once(s,'for(unsigned t=1;t<=360;++t)rows[t].emit(t);',
           'for(unsigned t=1;t<=360;++t)rows[t].emit(t);\n    history_screen::write(batch.records,spans,dir);')
    return once(s,'run(batch,raw);','run(batch,raw,argv[1]);')


def build(d):
    d.mkdir(parents=True)
    (d/'history.cpp').write_text(driver())
    sp.run(['g++',*FLAGS,'-DPRP_ALTERNATIVE_WORK','-I'+str(COLS),'-I'+str(DIR),d/'history.cpp',
            A2/'collision.o',*OBJ,'-o',d/'history'],cwd=ROOT,check=True)


def sample(d,tape,name,raw):
    p=d/(str(name)+'.log')
    start=utc();t=time.monotonic();u=resource.getrusage(resource.RUSAGE_CHILDREN)
    with p.open('x') as f:
        s=sp.run([d/'history',tape,'raw' if raw else 'timed'],cwd=d,stdout=f,stderr=sp.PIPE,check=True)
    v=resource.getrusage(resource.RUSAGE_CHILDREN)
    r=dict(start=start,end=utc(),binary=sha(d/'history'),wall=time.monotonic()-t,
           cpu=(v.ru_stime-u.ru_stime)+(v.ru_utime-u.ru_utime),max_rss_kib=v.ru_maxrss,log=sha(p))
    require(not s.stderr,'unexpected diagnostics')
    work,ns=normalize(p)
    text=p.read_text().splitlines()
    data=list(csv.DictReader(text[360:]))
    require(len(data)==len(work)==360 and len(text)==721,'length')
    rows=[{k:int(v) for k,v in x.items()} for x in data]
    with (DIR/'receiver-work.csv').open() as f:
        a=[z[1:] for z in csv.reader(f) if z[0]=='A']
    require([z[1:] for z in work]==a,'not A2 work')
    for t,(x,y,z) in enumerate(zip(rows,work,ns,strict=True),1):
        require(t==x['tick'] and x['all']==int(y[2]) and x['all_ns']==z[0] and x['raw']==int(y[4])
                and x['kept']<=int(y[6]),'span mismatch')
        for ext in ('','_ns'):
            counts=[x[key+ext] for key in ('exact','same_keys','ordered','permutation','last','four','all')]
            require(counts==sorted(counts) and x['four_and_raw_names'+ext]<=x['four'+ext],'set nesting')
    r['clocksha']=sha_bytes(records(work,ns))
    r['dynamic_ns']=sum(s for s,_ in ns)
    print(name,r['end'],r['dynamic_ns'],flush=True)
    return r,rows


def summarize(rows):
    out={}
    for scope,w in WINDOWS.items():
        sample=rows[0][w]
        counts={k:sum(z[k] for z in sample) for k in sample[0] if not k.endswith('_ns') and k!='tick'}
        for k in ('pairs','raw_history','kept_history'):counts[k]=max(z[k] for z in sample)
        means={};tallies={}
        for name in sample[0]:
            if not name.endswith('_ns'):continue
            key=name[:-3]
            tallies[key]=[sum(z[name] for z in r[w]) for r in rows]
        for key,runs in tallies.items():
            means[key]=median(100*x/y for x,y in zip(runs,tallies['all'],strict=True))
        out[scope]=dict(counts=counts,ns=tallies,median_share=means)
    return out


def archive(d,receipts,rows):
    require(len(receipts)==len(rows)==RUNS,'run count')
    raw=load(d/'raw.json')
    for r,period in zip(receipts,rows,strict=True):
        require(r['binary']==raw['receipt']['binary'],'different observer')
        require([{k:v for k,v in z.items() if not k.endswith('_ns')} for z in period]==raw['counts'],
                'temporal classification changed')
    p=d/'history.csv'
    with p.open('x') as f:
        w=csv.DictWriter(f,fieldnames=['run',*rows[0][0]],lineterminator='\n')
        w.writeheader()
        for i,period in enumerate(rows):
            w.writerows(dict(run=i,**z) for z in period)
    data=dict(receipts=receipts,reference=raw['receipt'],flags=FLAGS,collision=sha(A2/'collision.o'),cpp=sha(d/'history.cpp'),
              header=sha(SCRIPT),tapes=PINS,counts=sha(p),scores=summarize(rows),affinity=sorted(os.sched_getaffinity(0)))
    with (d/'history.json').open('x') as f:json.dump(data,f,sort_keys=True,indent=2);f.write('\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('mode',choices=['build','run','verify'])
    p.add_argument('output',type=Path)
    p.add_argument('--tape',type=Path)
    a=p.parse_args();d=a.output.resolve()
    if a.mode=='verify':
        h=load(d/'history.json')
        require(h['header']==sha(SCRIPT) and h['cpp']==sha_bytes(driver().encode()) and
                h['counts']==sha(d/'history.csv'),'profile changed')
        table=[{k:int(v) for k,v in x.items()} for x in read(d/'history.csv')]
        rows=[[{k:v for k,v in x.items() if k!='run'} for x in table if x['run']==j] for j in range(RUNS)]
        require(len(table)==360*RUNS and all(len(z)==360 for z in rows) and
                h['scores']==summarize(rows),'summary changed')
        print('W2 labels and clock shares verified')
    else:
        t=a.tape.resolve()
        with LOCK.open('a') as f:
            fcntl.flock(f,fcntl.LOCK_SH)
            checked();tape_check(t)
            if a.mode=='build':
                build(d)
                raw,rows=sample(d,t,'raw',True)
                info=dict(receipt=raw,counts=[{k:v for k,v in x.items() if not k.endswith('_ns')} for x in rows])
                with (d/'raw.json').open('x') as g:json.dump(info,g)
            else:
                require(sha(d/'history')==load(d/'raw.json')['receipt']['binary'] and
                        (d/'history.cpp').read_text()==driver(),'observer changed')
                fcntl.flock(f,fcntl.LOCK_UN)
                rr=[];data=[]
                for j in range(RUNS):
                    fcntl.flock(f,fcntl.LOCK_EX)
                    receipt,rows=sample(d,t,j,False)
                    fcntl.flock(f,fcntl.LOCK_UN)
                    rr.append(receipt);data.append(rows)
                archive(d,rr,data)
