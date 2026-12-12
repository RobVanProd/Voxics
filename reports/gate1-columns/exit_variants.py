#!/usr/bin/env python3
"""Detached experiment: prove early exits from a tile and its neighboring field nodes."""
import argparse
from pathlib import Path
from pair_capture import require,replace
from pair_exact import link
from pair_report import sha

def variant(text,verify):
    tile=r"""    unsigned attempted=0;
    SdfQuery certified;
    const auto cached=[&](unsigned i,int plane,int j,int k) {
        const auto& planes=projection_planes_[i];
        const auto pi=std::lower_bound(planes.begin(),planes.end(),plane,
            [](const ProjectionPlane& e,int a){return e.plane<a;});
        if(pi==planes.end() || pi->plane!=plane)return false;
        const auto& tiles=projection_tiles_[i];
        const auto begin=tiles.begin()+static_cast<std::ptrdiff_t>(pi->first);
        const auto end=begin+static_cast<std::ptrdiff_t>(pi->count);
        const auto it=std::lower_bound(begin,end,std::pair{j,k},[](const ProjectionTile& e,auto key){
            return e.j<key.first || (e.j==key.first && e.k<key.second);
        });
        return it!=end && it->j==j && it->k==k && it->kind==ProjectionTileKind::Boundary;
    };
    if(nearest_binary64_field_ && boundedFieldArithmetic() &&
       fixed_work::exitCell<VERIFY>(p,raw,certified,field_spacing_,dimensions_,table_dimensions_,
                                   sdf_bricks_,sdf_table_,cached,attempted)) {
        certified.projection_face_tests+=attempted;
        return certified;
    }
    SdfQuery result=traceFirstExit(p,raw);
    result.projection_face_tests+=attempted;"""
    return '#include "exit_cell.hpp"\n'+replace(text,"    SdfQuery result=traceFirstExit(p,raw);",
                                             tile.replace("VERIFY","true" if verify else "false"))


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("base",type=Path)
    p.add_argument("folder",type=Path)
    p.add_argument("mode",choices=("direct","lookup"))
    a=p.parse_args()
    require(sha(a.base/"manifold.cpp")=="1a5ac1e6799faa1a1f1dd842fc5881017a9e369de321bc1717b01117542f237f",
            "not R5I reduction")
    text=(a.base/"collision.cpp").read_text()
    require("const auto isolated" in text and "const auto axial" in text,"missing R5H controls")
    flags=["-mavx2"] if '#include "patch_packet.hpp"' in text else []
    link(a.folder.resolve(),variant(text,a.mode=="lookup"),a.base.resolve(),isa=flags)
