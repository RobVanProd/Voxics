"""C4b: apply an isolated early transfer rule to a full disposable 1-tick projection.
Neither the chosen probe pair nor any body/tick label participates in the decision."""
from argparse import ArgumentParser
from pathlib import Path
import prp04_projection as sim

NEW=r"""
                    if(inspect && (mode&2U) && p4::front(a,b,margin,quantum,h,
                         config_.penetration_slop_m,raw,manifold)){
                        output.blind=true;
                        std::cout<<"B,"<<substep<<','<<a.id<<','<<b.id<<'\n';
                    }
"""

if __name__=="__main__":
    p=ArgumentParser(description=__doc__)
    p.add_argument('folder',type=Path)
    p.add_argument('base',type=Path)
    p.add_argument('actions',nargs='+')
    p.add_argument('--at',type=int,default=34)
    a=p.parse_args()
    sim.CHALLENGE=sim.CHALLENGE[:sim.CHALLENGE.index('                    if(inspect')]+NEW
    gen=sim.generate
    sim.generate=lambda:'#include "prp04_front.hpp"\n'+gen()
    out=a.folder.resolve()
    for item in a.actions:
        if item=="compile":sim.build(out)
        else:sim.run(out,a.base.resolve(),item,a.at)
