"""C4a causal localization only: force a seed trial on the selected pair's
component at each of the three *earlier* discovery times. The label and
the offset are deliberately non-causal, not an engine decision rule."""
from argparse import ArgumentParser
from pathlib import Path
import prp04_projection as sim

LEAD=r"""
                    if(!plane && mode && a.id==lo && b.id==hi && substep+1==mode &&
                       manifold.count){
                        output.blind=true;
                        std::cout<<"B,"<<substep<<','<<a.id<<','<<b.id<<'\n';
                    }
"""

if __name__=="__main__":
    p=ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    p.add_argument("base",type=Path)
    p.add_argument("actions",nargs="+")
    a=p.parse_args()
    sim.CHALLENGE=LEAD
    out=a.folder.resolve()
    for item in a.actions:
        if item=="compile":sim.build(out)
        else:sim.run(out,a.base.resolve(),item,34)
