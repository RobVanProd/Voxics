#!/usr/bin/env python3
"""Build a non-causal W3 price test. Prepare only; no World or live qualification."""
from receiver import *
from receiver_checks import image
from receiver_falsify import tests
from observe import digest,tape_check,PINS
from clocks import sha_bytes
import os,resource,time

HEADER=DIR/'program.hpp'
CBASE='        const auto scalar_query=[&]'
ALIAS='        fixed_work::SampleAliases aliases(source.shape->dimensions_);'
TAIL='''    };
    directional(a,b,false);
    directional(b,a,true);'''
BEGIN='    if(!a.shape||!b.shape) throw std::invalid_argument("null collision shape");'


def record():
    s=once(CODE,BEGIN,'    auto& plan=work_oracle::next();\n'+BEGIN)
    s=once(s,'            if(q.distance>margin) return;', '''            if(q.distance>margin) return;
            plan.direct[reverse].push_back(sample);''')
    for label in ['key','patch.feature_id']:
        k='aliases.copy(candidates,reverse,position,'+label+',id,mask))return;'
        s=once(s,k,k[:-7]+'''{
                    const auto entry=aliases.index['''+label+'''&(fixed_work::SampleAliases::slots-1)];
                    plan.note(candidates,(entry&fixed_work::SampleAliases::limit)-1);return;
                }''')
    return '#include "program.hpp"\n'+s


def replay():
    # W1-B's exact geometry proof in otherwise normal A2. Imported as an
    # optimistic assumption only. Do not use any precomputed field results.
    s,h=source('B')
    s=once(s,BEGIN,'    const auto& plan=work_oracle::next();\n'+BEGIN)
    s=s[:s.index('        const Transform target_in_source')]+s[s.index('        const auto query=[&]',s.index(BEGIN)):]
    s=s[:s.index(CBASE,s.index(BEGIN))]+s[s.index('        const auto emit=[&]',s.index(BEGIN)):]
    s=s[:s.index(ALIAS)]+s[s.index('        const auto& grid_for_samples='):]
    s=once(s,'dispatch_sample(*sampled.source[j],p,sampled.get(j));','emit(*sampled.source[j],p,sampled.get(j));')
    s=once(s,'dispatch_sample(*sampled.source[j],p,query(p));','emit(*sampled.source[j],p,query(p));')
    s=s[:s.index('        for(const SurfaceSampleGroup& group:',s.index(BEGIN))]+'''        for(const auto& sample:plan.direct[reverse]) {
            const Vec3 p=relative.apply(sample.local_position);
            if(can_sample) {
                sampled.add(sample,p);
                if(sampled.size==8)flush_samples();
            } else emit(sample,p,query(p));
        }
        flush_samples();
'''+s[s.index(TAIL):]
    s=once(s,'    stats.candidate_contacts+=candidates.size();\n    if(candidates_out)*candidates_out=candidates;',
           '''    stats.candidate_contacts+=candidates.size()+plan.copies.size();
    stats.duplicate_contacts+=plan.copies.size();
    if(candidates_out)plan.expand(candidates,*candidates_out);''')
    s=once(s,'    candidates.reserve(64);',
           '    candidates.reserve(plan.direct[0].size()+plan.direct[1].size());')
    return '#include "program.hpp"\n'+s,h


def prepare(s):
    k='int main(int argc,char** argv)try {'
    s=once(s,k,k+'''\n    if(argc<2)return 9;
    work_oracle::start(argv[--argc]);''')
    s=once(s,'    return 0;\n} catch','    work_oracle::finish();\n    return 0;\n} catch')
    return '#include "program.hpp"\n'+s


def build(d):
    checked()
    d.mkdir(parents=True)
    paths={}
    for mode in ('capture','X'):
        flag=['-DRECORD='+('1' if mode=='capture' else '0'),'-DW1_TRACE=0']
        src,h=(record(),CACHE) if mode=='capture' else replay()
        p=d/(mode+'.cpp')
        p.write_text(src)
        if mode=='X':(d/'compiled.hpp').write_text(h)
        inc=['-Isrc','-Isrc/research/fixed','-I'+str(DIR),'-I'+str(COLS),'-DPRP_ALTERNATIVE_WORK']
        out=d/(mode+'.o')
        sp.run(['g++',*FLAGS,*inc,*flag,'-c',p,'-o',out],cwd=ROOT,check=True)
        driver=d/'work.cpp';driver.write_text(prepare((COLS/'pair_replay.cpp').read_text()))
        sp.run(['g++',*FLAGS,*inc,*flag,driver,out,*OBJ,'-o',d/mode],cwd=ROOT,check=True)
        paths[mode]=dict(recipe=sha(p),obj=sha(out),image=sha(d/mode))
        print(mode,utc(),flush=True)
    paths.update(header=sha(HEADER),reference=sha(A2/'collision.o'),driver=sha(driver),
                 generated_header=sha(d/'compiled.hpp'),flags=FLAGS)
    with (d/'build.json').open('x') as f:json.dump(paths,f,sort_keys=True,indent=2);f.write('\n')


def check(d):
    p=load(d/'build.json')
    require(sha(HEADER)==p['header'] and sha(d/'work.cpp')==p['driver'] and
            sha(d/'compiled.hpp')==p['generated_header'] and p['flags']==FLAGS and
            sha(A2/'collision.o')==p['reference'],'changed headers or controls')
    for mode,source_text in [('capture',record()),('X',replay()[0])]:
        require(p[mode]['image']==sha(d/mode) and sha(d/(mode+'.o'))==p[mode]['obj'] and
                p[mode]['recipe']==sha(d/(mode+'.cpp'))==sha_bytes(source_text.encode()),'changed recipe')
    return p


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('destination',type=Path)
    a=parser.parse_args()
    with LOCK.open('a') as f:
        fcntl.flock(f,fcntl.LOCK_SH)
        build(a.destination.resolve())
