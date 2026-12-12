#!/usr/bin/env python3
"""Count legal frontiers inside the five R9 impact solves on the required pile."""
import sys
import shutil
import subprocess as sp
from pathlib import Path
from jobs import before, once, ROOT, HERE, FLAGS, require, sha
from preflight_velocity import TAPE

def setup(d,tape):
    require(sha(tape)==TAPE,'wrong frozen velocity tape')
    shutil.copytree(ROOT/'src/research',d/'research')
    src=(ROOT/'src/world.cpp').read_text()
    (d/'union.inc').write_text('#include <numeric>\n'+src[src.index('struct UnionFind {'):src.index('void hashWord(')])

def profile(d,tape):
    setup(d,tape)
    path=d/'research/contact_block.hpp'
    src=path.read_text()
    for anchor,hook in (
        ('if(p!=i) {','profile::pivot(i,p,n);'),
        ('const double t=m[j][i]*scale;','profile::update(m,i,j,n);'),
        ('for(unsigned k=j+1;k<n;++k)b[j]-=','profile::back(j,n);'),
        ('double error=0; gap=0;','profile::counts(rows,nodes,size);'),
        ('const auto a=i+k;', 'if(!k)profile::project(deriv,size);'),
        ('if(!linear(jac,rhs,size))break;', 'profile::matrix(jac,size);')):
        src=before(src,anchor,hook)
    path.write_text(src)
    exe=d/'impact'
    sp.run(['g++',*FLAGS,'-I'+str(d),'-Ireports/gate1-columns','-include',HERE/'impact_profile.hpp',
            HERE/'impact_frames.cpp','build/fixed-work/brickmap.o','-o',exe],cwd=ROOT,check=True)
    with (d/'impact.csv').open('x') as f:
        sp.run([exe,tape],stdout=f,check=True)

if __name__=='__main__':
    profile(Path(sys.argv[1]).resolve(),Path(sys.argv[2]).resolve())
