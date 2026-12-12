#!/usr/bin/env python3
"""Separate diagnostic: split the W3 residual across the exact two paid stages."""
from program_score import *

INJECT='''
#include <chrono>
#include <array>
#include <iostream>
namespace residual {
using Ns=unsigned long long;
inline Ns now(){return std::chrono::duration_cast<std::chrono::nanoseconds>(
    std::chrono::steady_clock::now().time_since_epoch()).count();}
struct Part {Ns calls=0,projections=0,reduction=0;};
inline std::array<Part,361> rows;
inline unsigned tick=0;
inline void report(){
    std::cout<<"tick,calls,dispatch,reduce\\n";
    for(unsigned i=1;i<=360;++i){
        auto s=rows[i];
        std::cout<<i<<','<<s.calls<<','<<s.projections<<','<<s.reduction<<'\\n';
    }
}
}
'''


def variants(src):
    c=(src/'X.cpp').read_text()
    runner=(src/'work.cpp').read_text()
    c=once(c,'    directional(a,b,false);','    const auto pa=residual::now();\n    directional(a,b,false);')
    k='reduceContacts(candidates,a.transform,stats,std::min(priority_margin,margin),history);'
    c=once(c,'    return '+k,'''    const auto pb=residual::now();
    auto result='''+k+'''
    const auto pc=residual::now();
    auto& row=residual::rows.at(residual::tick);
    ++row.calls;row.projections+=pb-pa;row.reduction+=pc-pb;
    return result;''')
    k='        const auto start=std::chrono::steady_clock::now();'
    runner=once(runner,k,'        residual::tick=call.tick;\n'+k)
    runner=once(runner,'    work_oracle::finish();','    work_oracle::finish();\n    residual::report();')
    return INJECT+c,INJECT+runner


def compile_observer(src,d):
    checked()
    d.mkdir(parents=True)
    check(src)
    c,runner=variants(src)
    (d/'diagnostic.cpp').write_text(c)
    (d/'pair.cpp').write_text(runner)
    args=[*FLAGS,'-DRECORD=0','-DW1_TRACE=0','-DPRP_ALTERNATIVE_WORK','-Isrc','-Isrc/research/fixed',
          '-I'+str(src),'-I'+str(DIR),'-I'+str(COLS)]
    sp.run(['g++',*args,d/'diagnostic.cpp',d/'pair.cpp',*OBJ,'-o',d/'diagnostic'],cwd=ROOT,check=True)
    h=dict(flags=args[:len(FLAGS)+3],driver=sha(d/'pair.cpp'),kernel=sha(d/'diagnostic.cpp'),exe=sha(d/'diagnostic'),
           schedule=digest(src/'primary.bin'),script=sha(Path(__file__)),proof=sha(DIR/'program-ready.json'))
    require(h['schedule']==load(DIR/'program-ready.json')['proof']['program']['sha'],'wrong tape')
    with (d/'profile-setup.json').open('x') as f:json.dump(h,f,sort_keys=True);f.write('\n')


def summarize(data):
    result={}
    for scope,window in WINDOWS.items():
        periods=[]
        for nr in range(2):
            xs=[x for x in data if int(x['sample'])==nr][window]
            y={key:sum(int(x[key]) for x in xs) for key in ('calls','dispatch','reduce','total')}
            y.update(other=y['total']-y['dispatch']-y['reduce'])
            require(y['other']>=0,'overlap')
            y['shares']={k:y[k]/y['total'] for k in ('dispatch','reduce','other')}
            periods.append(y)
        result[scope]=periods
    return result


def profile(src,d,tape):
    setup=load(d/'profile-setup.json')
    h=load(DIR/'program-ready.json')
    data=[];logs=[]
    with LOCK.open('a') as g:
        fcntl.flock(g,fcntl.LOCK_SH)
        checked();tape_check(tape)
        require(setup['exe']==sha(d/'diagnostic') and setup['script']==sha(Path(__file__)) and
                setup['schedule']==digest(src/'primary.bin'),'changed observer')
        fcntl.flock(g,fcntl.LOCK_UN)
        for i in range(2):
            p=d/f'profile-{i}.log'
            fcntl.flock(g,fcntl.LOCK_EX)
            r=fire(d,d/'diagnostic',[tape,'timed',src/'primary.bin'],p)
            fcntl.flock(g,fcntl.LOCK_UN)
            w,ns=normalize(p)
            require(w==normalize(src/'X-raw.log')[0] and r['capture']==h['proof']['runs']['X-timed']['capture'],
                    'instrumentation changed execution')
            rows=list(csv.DictReader(p.read_text().splitlines()[360:]))
            for j,(x,z,q) in enumerate(zip(rows,ns,w,strict=True),1):
                require(j==int(x['tick']) and int(x['calls'])<=int(q[2]) and z[0]>=int(x['dispatch'])+int(x['reduce']),
                        'instrumentation mismatch')
                data.append(dict(sample=i,**x,total=z[0],plane=z[1]))
            logs.append(r)
            print(i,r['end'],flush=True)
    with (d/'program-profile.csv').open('x') as f:
        w=csv.DictWriter(f,fieldnames=data[0].keys(),lineterminator='\n')
        w.writeheader();w.writerows(data)
    info=dict(setup=setup,logs=logs,sha=sha(d/'program-profile.csv'),summary=summarize(data))
    with (d/'program-profile.json').open('x') as f:json.dump(info,f,sort_keys=True,indent=2);f.write('\n')


def verify(d):
    info=load(d/'program-profile.json')
    data=read(d/'program-profile.csv')
    require(sha(d/'program-profile.csv')==info['sha'] and len(data)==720 and
            summarize(data)==info['summary'] and info['setup']['script']==sha(Path(__file__)),'profile changed')
    counters=[['F',*r[1:]] for r in csv.reader((DIR/'program-work.csv').read_text().splitlines()[1:])]
    for i,r in enumerate(info['logs']):
        rows=data[i*360:i*360+360]
        u=records(counters,[(x['total'],x['plane']) for x in rows])
        fields=['tick','calls','dispatch','reduce']
        v=','.join(fields)+'\n'+''.join(','.join(x[k] for k in fields)+'\n' for x in rows)
        require(sha_bytes(u+v.encode())==r['log'],'changed diagnostic output')
    print('Exact W3 diagnostic outputs verified')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('mode',choices=['build','run','verify'])
    p.add_argument('directory',type=Path)
    p.add_argument('--src',type=Path);p.add_argument('--tape',type=Path)
    a=p.parse_args();d=a.directory.resolve()
    if a.mode=='build':
        with LOCK.open('a') as g:
            fcntl.flock(g,fcntl.LOCK_SH)
            compile_observer(a.src.resolve(),d)
    elif a.mode=='run':profile(a.src.resolve(),d,a.tape.resolve())
    else:verify(d)
