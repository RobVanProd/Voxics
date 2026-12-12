#!/usr/bin/env python3
"""Isolate a fail-closed observer mistake without changing the tested cascade or library."""
from pathlib import Path
import argparse
import os
import resource
import signal
import subprocess as sp
from clocks import HERE,ROOT,sha,require,json
from jobs import utc,once

OLD='!voxics::CollisionShape::stencilAtlasAvailable()'
NEW='((std::fegetround()==FE_TONEAREST)!=voxics::CollisionShape::stencilAtlasAvailable())'
GUARD='        if (!cfg.research_contact_blocks || !cfg.research_load_horizon || '
PROBE='''        if(!voxics::CollisionShape::stencilAtlasAvailable() || std::fegetround()!=FE_TONEAREST)
            std::fprintf(stderr,"observer: downward=%d atlas=%d blocks=%d horizon=%d front=%d fixed=%d\\n",
                         std::fegetround()==FE_DOWNWARD,voxics::CollisionShape::stencilAtlasAvailable(),
                         cfg.research_contact_blocks,cfg.research_load_horizon,voxics::World::impactFrontEnabled(),
                         voxics::World::fixedWorkEnabled());
'''
VALUE='observer: downward=1 atlas=0 blocks=1 horizon=1 front=1 fixed=1'


def run(base,out):
    # Keep the abort as an actual negative test; do not generate a core file.
    resource.setrlimit(resource.RLIMIT_CORE,(0,0))
    old=base/'copy/src/world.cpp'
    current=base/'test'
    bad=base/'correctness.log'
    require('gate2_support_cascade (Subprocess aborted)' in bad.read_text() and
            '1 tests failed out of 55' in bad.read_text(),'initial failure missing')
    binary='test_gate2_support_cascade'
    test=current/('CMakeFiles/'+binary+'.dir/tests/'+binary+'.cpp.o')
    libs=[current/('libvoxics'+k+'.a') for k in
          ('_lab_support_graph','_lab_live_split','_lab_fragments','_lab_connectivity','')]
    flags=['-O3','-DNDEBUG','-std=c++20','-Wall','-Wextra','-Wpedantic','-ffp-contract=off',
           '-DVOXICS_PRP02_FIXED_WORK=1','-DVOXICS_PRP03_IMPACT_FRONT=1','-DVOXICS_PRP03_STENCIL_ATLAS=1']
    result=dict(initial=dict(correctness=sha(bad),world=sha(old),test_binary=sha(current/binary),
                   failed='gate2_support_cascade (Subprocess aborted)',passed=54,total=55),
                unchanged={k.name:sha(k) for k in [test,*libs]},flags=flags,old=OLD,new=NEW,trials={})
    out.mkdir(parents=True)
    measured='#include <cfenv>\n'+once(old.read_text(),GUARD,PROBE+GUARD)
    for tag,src in [('original',measured),('rounding_aware',once(measured,GUARD+OLD,GUARD+NEW))]:
        ws=out/(tag+'.cpp')
        exe=out/tag
        counts=out/(tag+'.counts')
        ws.write_text(src)
        start=utc()
        sp.run(['c++',*flags,'-I'+str(base/'copy/include'),'-I'+str(base/'copy/src'),
                ws,test,*libs,'-o',exe],check=True,cwd=out)
        r=sp.run([exe],env=dict(os.environ,PRP02_CONTROL=str(counts)),cwd=out,capture_output=True,text=True)
        lines=r.stderr.splitlines()
        require(lines and all(s==VALUE for s in lines),'unexpected failure: '+r.stderr[:400])
        require(r.returncode==(-signal.SIGABRT if tag=='original' else 0),'wrong result: '+str(r.returncode))
        result['trials'][tag]=dict(start=start,end=utc(),source=sha(ws),binary=sha(exe),status=r.returncode,
                                  messages=lines,stdout=r.stdout[:350],counts=counts.read_text() if counts.exists() else None)
        print(tag,r.returncode,lines[:1],len(lines))
    require(result['unchanged']=={k.name:sha(k) for k in [test,*libs]},'changed control or libraries')
    (out/'receipt.json').write_text(json.dumps(result,indent=2,sort_keys=True)+'\n')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('failed',type=Path)
    p.add_argument('out',type=Path)
    a=p.parse_args()
    run(a.failed.resolve(),a.out.resolve())
