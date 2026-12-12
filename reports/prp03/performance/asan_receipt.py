#!/usr/bin/env python3
"""Correctness, not a benchmark. Compare full sanitizer replay to the measured release."""
import argparse,json,re
from pathlib import Path
from clocks import load,read,sha,require
from physical_checks import SAME,nonclock,digest


def check(build,log,prefix,out):
    p=build/'checked'
    get=lambda n:(p/n).read_text().strip()
    a=load(p/'checked.json')
    b=load(prefix.with_suffix('.json'))
    policy=get('policy')
    expected='stencil-atlas' if 'research_stencil_atlas' in b else 'impact-front'
    require(policy==expected and get('exit')=='1' and not get('checked.err')
            and get('exe.sha').split()[0]==sha(build/'gate1_bench'),'sanitizer result')
    require(not a['pass'] and not a['fault'] and not a['timing_pass'] and a['complete']
            and a['replay_compared_ticks']==360 and a['replay_bit_identical'] and a['reset_exact']
            and all(a[k]==b[k] for k in SAME),'result mismatch')
    x=nonclock(read(p/'checked.csv'))
    y=nonclock(read(prefix.with_suffix('.csv')))
    require(x==y and len(x)==360,'trajectory changed')
    receipts={k.name:sha(k) for k in p.iterdir() if k.is_file()}
    for suffix in ('-peak-floor.json','-peak-sat.json'):
        require(receipts['checked'+suffix]==sha(prefix.with_name(prefix.name+suffix)),'peak mismatch')
    c=(build/'CMakeCache.txt').read_text().splitlines()
    flags=[r for r in c if r.startswith(('VOXICS_SANITIZERS:','VOXICS_PRP02_FIXED_WORK:','VOXICS_PRP03_IMPACT_FRONT:','CMAKE_CXX_FLAGS_RELEASE:','CMAKE_EXE_LINKER_FLAGS:'))]
    if expected=='stencil-atlas':
        flags.extend(r for r in c if r.startswith('VOXICS_PRP03_STENCIL_ATLAS:'))
    require(len(flags)==(6 if expected=='stencil-atlas' else 5) and all(r.endswith('=ON') for r in flags if r.startswith('VOXICS')),'wrong flags')
    tests=re.findall(r'Test +#\d+: +(\w+) \.+ +Passed',log.read_text())
    require(len(set(tests))==len(tests)==12 and '100% tests passed' in log.read_text(),'tests incomplete')
    report=dict(policy=policy,cmake=flags,test_names=sorted(tests),full_start=get('start'),full_end=get('end'),
              test_log_sha256=sha(log),binary=sha(build/'gate1_bench'),files=receipts,exit=int(get('exit')),
              compared=len(x),exact_release=prefix.name,nonclock_sha256=digest(x),
              leak_sanitizer=False,validation_only=True,reset=a['reset_exact'],replay=a['replay_compared_ticks'])
    out.write_text(json.dumps(report,sort_keys=True,indent=2)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for k in ('build','log','prefix','out'):p.add_argument(k,type=Path)
    a=p.parse_args()
    check(a.build,a.log,a.prefix,a.out)
