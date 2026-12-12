#!/usr/bin/env python3
"""Isolated start-corner projection guard; no integration or modified World."""
import argparse
from pathlib import Path
from pair_capture import require,replace
from pair_exact import link
from pair_report import sha

def variant(collision,axial):
    start=collision.index("            auto best=field.slope(best_point,seed,stats,query);")
    end=collision.index("            const Vec3 position=patch.origin",start)
    trial=replace(collision[start:end],"            ++stats.optimized_patches;\n","")
    proposal="""            ++stats.optimized_patches;
            if(!fixed_work::clampedCorner<AXIAL>(seed.base,best_u,best_v,edge_u,edge_v,source_h)) {
""".replace("AXIAL","true" if axial else "false")
    trial="\n".join("    "+line for line in trial.splitlines())
    return '#include "slope_guard.hpp"\n'+collision[:start]+proposal+trial+"\n            }\n"+collision[end:]

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("base",type=Path)
    p.add_argument("folder",type=Path)
    p.add_argument("mode",choices=("axial","box"))
    a=p.parse_args()
    require(sha(a.base/"collision.cpp") in {
        "5e16f62a02196b2b5a11a2e89a59a7cc1b5317140cf2ec07d7a834e5ed5f8f27",
        "34bc978013ac98911c12f1ec7419af68c3e1482bfdcef295fbc74777ecdcc851",
        "5ab7c4b3336f11f6364478eeb018c8e385806682e1dbc153279dce6986e8e559",
        "5b3040d28fbaa6afd41a9e07a508581b90ef2b8163ace0093cc316d2fd5fa110"},"not R5N")
    link(a.folder.resolve(),variant((a.base/"collision.cpp").read_text(),a.mode=="axial"),a.base.resolve())
