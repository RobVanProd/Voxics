#!/usr/bin/env python3
"""Generate a detached impact seed comparison from frozen R9, not an engine build."""
import sys
import subprocess as sp
from pathlib import Path
from jobs import before, once, ROOT, HERE, FLAGS, require, sha
from impact import setup

def transform(src):
    src=before(src,'double sigma=1.;','''const impact_front::Plan<max_points> plan(rows,nodes,q,mu);
    std::array<Mat3,max_points> derivatives;''')
    src=once(src,'Vec3 input;\n                for(unsigned k=0;k<3;++k) {','''Vec3 input;
                if(plan.active)input=plan.argument(q,y,offset,i);
                else for(unsigned k=0;k<3;++k) {''')
    src=before(src,'const auto a=i+k;', '            if(plan.active && k==0)derivatives[i/3]=deriv;')
    src=once(src,'error=std::max(error,std::abs(rhs[a]));','''error=std::max(error,std::abs(rhs[a]));
                    if(plan.active)continue;''')
    src=once(src,'if(!linear(jac,rhs,size))break;', '''if(plan.active) {
                if(!plan.solve(jac,rhs,q,derivatives.data(),sigma,size))break;
            } else if(!linear(jac,rhs,size))break;''')
    return src

def build(d,tape):
    setup(d,tape)
    src=(d/'research/contact_block.hpp').read_text()
    func=src[src.index('inline Result seed('):]
    altered=once(transform(func),'inline Result seed(','inline Result trial(')
    (d/'trial.inc').write_text('#include "research/fixed/impact_front.hpp"\nnamespace voxics::contact_block {\n'+altered)
    dispatch=d/'research/contact_dispatch.hpp'
    src=dispatch.read_text()
    src=once(src,'job.result=cb::seed(state,patch,cfg.friction,job.proposals,work);',
        'capture(state,patch,cfg.friction);\n        job.result=cb::seed(state,patch,cfg.friction,job.proposals,work);')
    dispatch.write_text(src)
    sp.run(['g++',*FLAGS,'-I'+str(d),'-Ireports/gate1-columns','-I'+str(HERE),HERE/'front_bench.cpp',
            'build/fixed-work/brickmap.o','-o',d/'bench'],cwd=ROOT,check=True)

if __name__=='__main__':
    build(Path(sys.argv[1]).resolve(),Path(sys.argv[2]).resolve())
