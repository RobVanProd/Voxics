"""C5: one-tick projections of two cold-arrival screens compared to C4.
0 = A. 1 = C4 (sharp + rocking). 2 = C4 + minimal triangle. 3 = C4 + all spanning first patches.
No branch on label, body, axis or tick in the disposable calculation."""
from argparse import ArgumentParser
from pathlib import Path
import prp04_projection as sim

NEW=r"""
                    if(mode && ((inspect && p4::front(a,b,margin,quantum,h,
                         config_.penetration_slop_m,raw,manifold)) ||
                         (mode>=2 && !plane && !history_view && (mode==3 || manifold.count==3) &&
                          p4::firstPatch(a,b,margin,quantum,h,manifold)))){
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
    sim.CHALLENGE=sim.CHALLENGE[:sim.CHALLENGE.index('                    if(inspect')].replace('(mode&1U)','mode')+NEW
    gen=sim.generate
    sim.generate=lambda:'#include "prp04_front.hpp"\n#include "prp04_patch.hpp"\n'+gen()
    out=a.folder.resolve()
    for item in a.actions:
        if item=="compile":sim.build(out)
        else:sim.run(out,a.base.resolve(),item,a.at)
