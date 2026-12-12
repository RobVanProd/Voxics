#!/usr/bin/env python3
"""Final A2 objects only: inspect policy, adversarial comparisons and every dynamic contact before live use."""
import argparse
from pathlib import Path
import json
import shutil
import subprocess as sp
import sys
from clocks import ROOT,HERE,sha,load,read,require
from jobs import utc
from lattice import PINS,digest
from lattice_clock import normalize
sys.path.insert(0,str(ROOT/'scripts'))
from work_policy import select


def check(out,tape):
    out.mkdir(parents=True)
    r=dict(start=utc(),tapes=PINS)
    require(all(digest(tape/(k+'.bin'))==v for k,v in PINS.items()),'changed tape')
    args=['--front','--atlas']
    p=sp.run([sys.executable,'tests/test_observer_policy.py',*args],cwd=ROOT,capture_output=True,text=True,check=True)
    r['policies']=p.stdout.splitlines()
    _,build=select(ROOT,'gate1_bench',False,False,True)
    r['build']=build
    flags=[*build['build_flags'].split(),'-Isrc','-Isrc/research/fixed','-Ireports/gate1-columns','-fstack-usage']
    obj=list(build['object_sha256'])
    # Use live headers, not detached copies in reports/.
    challenge=out/'challenge.cpp'
    shutil.copy2(HERE/'atlas_challenge.cpp',challenge)
    sp.run(['g++',*flags,challenge,*obj,'-o',out/'challenge'],cwd=ROOT,check=True)
    q=sp.run([out/'challenge'],capture_output=True,text=True,check=True)
    require(not q.stderr and q.stdout.strip()==load(HERE/'atlas-challenge.json')['result'],'adversarial difference')
    r['adversarial']=q.stdout.strip()
    prog='reports/gate1-columns/pair_replay.cpp'
    sp.run(['g++',*flags,'-DPRP_ALTERNATIVE_WORK',prog,*obj,'-o',out/'replay'],cwd=ROOT,check=True)
    with (out/'raw.log').open('x') as log:
        sp.run([out/'replay',tape,'raw'],cwd=out,check=True,stdout=log)
    words=normalize(out/'raw.log')[0]
    base=read(HERE/'baseline-R9-work.csv')
    expected=[r for r in read(HERE/'atlas-work.csv') if r['arm']=='S']
    for w,b,e in zip(words,base,expected,strict=True):
        require(w[1]==b['tick']==e['tick'] and w[8:11]==[e[k] for k in ('probes','scalar','full')],'work mismatch')
    r.update(end=utc(),replay=sha(out/'replay'),pairs=sha(ROOT/prog),
             challenge=sha(out/'challenge'),challenge_source=sha(challenge),
             probes=sum(int(x[8]) for x in words),logical_digest=__import__('hashlib').sha256(
                 json.dumps(words,separators=(',',':')).encode()).hexdigest())
    print(r['logical_digest'],r['probes'])
    (out/'ready.json').write_text(json.dumps(r,indent=2,sort_keys=True)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('out',type=Path)
    p.add_argument('tape',type=Path)
    a=p.parse_args()
    check(a.out.resolve(),a.tape.resolve())
