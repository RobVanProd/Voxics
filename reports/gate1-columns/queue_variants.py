#!/usr/bin/env python3
"""Build scalar-scheduled and four-lane line-search controls on frozen R5L."""
import argparse
from pathlib import Path
from pair_capture import require
from pair_report import sha
from pair_exact import link

def queued(source,vector):
    loop=source.index("        for(const SurfacePatch& patch:",source.index("fixed_work::SampleAliases aliases("))
    descent=source.index("            bool terminated=false;",loop)
    position=source.index("            const Vec3 position=patch.origin",descent)
    end=source.index("\n        }\n    };\n    directional(a,b,false);",position)
    init=source[loop:descent]
    emit="\n".join("    "+row for row in source[position:end].splitlines())
    schedule="""        fixed_work::PatchState states[32];
        fixed_work::PatchState* queue[32];
        unsigned used=0,ready=0;
        const auto flush=[&]() {
            fixed_work::advance<PACKED>(field,queue,ready,inverse_h,stats,scalar_query,query);
            for(unsigned i=0;i<used;++i) {
                const auto& patch=*states[i].patch;
                const double best_u=states[i].best_u,best_v=states[i].best_v;
""".replace("PACKED","true" if vector else "false")
    after="""
            }
            used=0;ready=0;
        };
"""
    store="""            auto& s=states[used++];
            s.patch=&patch;
            s.origin=origin;
            s.edge_u=&rotated_axes[edge_axis(patch.edge_u)];
            s.edge_v=&rotated_axes[edge_axis(patch.edge_v)];
            s.iteration=0;
            s.best_u=best_u;
            s.best_v=best_v;
            if(s.start(best,inverse_h))queue[ready++]=&s;
            if(used==32)flush();
        }
        if(used)flush();"""
    return '#include "patch_queue.hpp"\n'+source[:loop]+schedule+emit+after+init+store+source[end+len("\n        }"):]

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("base",type=Path)
    p.add_argument("out",type=Path)
    p.add_argument("mode",choices=["queue","wave"])
    a=p.parse_args()
    require(sha(a.base/"collision.cpp")=="5e16f62a02196b2b5a11a2e89a59a7cc1b5317140cf2ec07d7a834e5ed5f8f27",
            "not R5L")
    code=queued((a.base/"collision.cpp").read_text(),a.mode=="wave")
    link(a.out.resolve(),code,a.base.resolve(),isa=["-mavx2"])
